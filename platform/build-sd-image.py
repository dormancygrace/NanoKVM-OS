#!/usr/bin/env python3
"""Assemble a fresh NanoKVM SD image from a signed-package Alpine root bundle."""
import argparse, hashlib, json, os, shutil, struct, subprocess, zipfile
from pathlib import Path

# All new partitions start on 4 MiB boundaries; sizes stay compatible with
# the legacy 64 MiB boot and 768 MiB root. Existing cards are never moved.
# nanokvm-firstboot-storage knows every layout made here.
SECTOR_SIZE = 512
BOOT_SECTORS = 131072   # 64 MiB
ROOT_SECTORS = 1572864  # 768 MiB

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--rootfs-archive',type=Path,required=True)
p.add_argument('--board',required=True,help='the device tree of the first boot.sd')
p.add_argument('--start',type=int,default=8192,help='the first sector of the boot partition (default: 4 MiB)')
p.add_argument('--boot-file',type=Path,action='append',default=[],help='a file the boot loader of the chip reads from the boot partition, or the boot loader itself')
p.add_argument('--raw',action='append',default=[],metavar='FILE@SECTOR',help='a boot loader the chip reads from a sector of the card')
p.add_argument('--name',default='',help='of the device, in the name of the image')
p.add_argument('--f2fs-tools',type=Path,required=True)
p.add_argument('--output',type=Path,required=True)
release_file=Path(__file__).resolve().parents[1]/'firmware/alpine/release.env'
release_values=dict(line.split('=',1) for line in release_file.read_text().splitlines() if line and not line.startswith('#'))
p.add_argument('--version',default=release_values['NANOKVM_VERSION'], help='NanoKVM OS release version')
p.add_argument('--profile',choices=('release','debug'),default='release')
a=p.parse_args()
BOOT_START = a.start
ROOT_START = BOOT_START + BOOT_SECTORS
DATA_START = ROOT_START + ROOT_SECTORS
raw=[]
for value in a.raw:
    file,_,sector=value.rpartition('@')
    raw.append((int(sector),Path(file)))
# Each piece ends before the next begins.
for (start,file),end in zip(sorted(raw),[start for start,_ in sorted(raw)][1:]+[BOOT_START]):
    if start<1 or start*SECTOR_SIZE+file.stat().st_size>end*SECTOR_SIZE:p.error(f'{file.name} at sector {start} does not end before sector {end}')
if not a.version or any(c not in 'abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-' for c in a.version):
    p.error('Invalid version')
image_name_version=a.version + ('-debug' if a.profile == 'debug' else '')
out=a.output.resolve();out.mkdir(parents=True,exist_ok=False)
root=out/'root';root.mkdir()
def run(*args):
    result=subprocess.run([str(x) for x in args],capture_output=True,text=True)
    with (out/'assembly.log').open('a') as log:log.write(' '.join(map(str,args))+'\n'+result.stdout+result.stderr)
    if result.returncode:raise RuntimeError(result.stdout+result.stderr)
def tool(name):
    # From PATH (platform/build.sh puts those of the build first), else /usr/sbin.
    return shutil.which(name) or '/usr/sbin/'+name
def sha(path):
    with path.open('rb') as stream:return hashlib.file_digest(stream,'sha256').hexdigest()
run('tar','--numeric-owner','-xzf',a.rootfs_archive,'-C',root)
bootset=root/'usr/lib/nanokvm/boot'
# The kernel package carries a FIT template and device trees (see platform/boot/compose-fit).
assert (bootset/f'{a.board}.dtb').is_file() and (bootset/'compose-fit').is_file()
release=(bootset/'kernel.release').read_text().strip()
bundled_version=(root/'kvmapp/version').read_text().strip()
if bundled_version.removeprefix('v') != a.version.removeprefix('v'):
    p.error('Application version does not match the rootfs bundle')
assert (root/'lib/modules'/release).is_dir()
assert (root/'etc/nkos/ssh_stop').is_file()
# mDNS off on a new root comes with the rootfs archive (platform/build.sh).
assert (root/'etc/nkos/mdns_disabled').is_file()
assert not (root/'etc/runlevels/default/nanokvm-mdns').is_symlink()
udev_trigger = root/'etc/conf.d/udev-trigger'
assert udev_trigger.is_file() and ': "${rc_coldplug:=${RC_COLDPLUG:-NO}}"' in udev_trigger.read_text(), 'udev coldplug not limited'
assert not list((root/'root').glob('.ssh/*'))
assert not list((root/'etc/ssh').glob('ssh_host_*'))
for name in ['server.key','server.crt','pwd','wifi.pass','wifi.ssid','wifi.saved','.jwt_secret']:
    assert not (root/'etc/nkos'/name).exists(), 'Personal configuration in clean image: '+name
for name in ['boot','data','dev','proc','sys','run','tmp']:
    (root/name).mkdir(exist_ok=True)
(root/'etc/nanokvm-firstboot-storage').touch()
fstab=root/'etc/fstab';lines=[]
for line in fstab.read_text().splitlines():
    fields=line.split()
    # nanokvm-storage mounts both after checking a dirty volume; localmount
    # would mount /boot first.
    if len(fields)>3 and fields[1] in ('/boot','/data') and 'noauto' not in fields[3].split(','):
        fields[3]='noauto,'+fields[3];line=' '.join(fields)
    lines.append(line)
fstab.write_text('\n'.join(lines)+'\n')
# The builder VM's resolver is not a runtime network setting.
(root/'etc/resolv.conf').unlink(missing_ok=True)
(root/'etc/resolv.conf').write_text('')
# Keep the metadata keys understood by existing clients. Both versions now
# derive from the OS release; the debug profile is only a build qualifier.
# Origin metadata belongs to the SD image, never to an upgradable APK.
# start_page: a device installed from this image opens the overview after the
# sign-in; one installed from an earlier image keeps the remote screen.
image_metadata={'image_version':image_name_version,'bundled_application_version':a.version,'start_page':'overview'}
# On the boot partition, and on the root for a reinstallation by the rescue
# system, which replaces only the root (docs/RESCUE.md).
origin=root/'usr/share/nanokvm/image';origin.mkdir(parents=True,exist_ok=True)
(origin/'image.json').write_text(json.dumps(image_metadata,indent=2)+'\n')
(origin/'ver').write_text('NanoKVM OS '+image_name_version+'\n')
rootimage=out/'rootfs.f2fs'
with rootimage.open('xb') as stream:stream.truncate(768*1024*1024)
run(a.f2fs_tools/'mkfs.f2fs','-f','-t','0','-l','rootfs',rootimage)
run(a.f2fs_tools/'sload.f2fs','-f',root,'-P','-t','/',rootimage)
run(a.f2fs_tools/'fsck.f2fs','-f',rootimage)
bootimage=out/'boot-partition.img'
with bootimage.open('xb') as stream:stream.truncate(64*1024*1024)
run(tool('mkfs.fat'),'--invariant','-F','16','-S','512','-s','4','-R','4','-h',str(BOOT_START),'-n','boot',bootimage)
files=out/'boot-files';files.mkdir()
run('sh',bootset/'compose-fit',bootset,a.board,files/'boot.sd')
for file in a.boot_file:shutil.copy2(file,files/file.name)
(files/'hostname.prefix').write_text('kvm')
for file in origin.iterdir():shutil.copy2(file,files/file.name)
# The fresh-install USB flags come with the rootfs (etc/nkos/usb).
assert (root/'etc/nkos/usb/.layout-v1').is_file()
assert (root/'etc/nkos/usb/usb.dev').is_file() and (root/'etc/nkos/usb/usb.disk0').is_file()
for name in ['wifi.sta','gt9xx']:(files/name).touch()
for file in sorted(files.iterdir()):run(tool('mcopy'),'-i',bootimage,file,'::/'+file.name)
run(tool('fsck.fat'),'-n',bootimage)
mbr=bytearray(512);mbr[510:]=b'\x55\xaa'
for index,kind,start,sectors in [(0,0x0c,BOOT_START,BOOT_SECTORS),(1,0x83,ROOT_START,ROOT_SECTORS)]:
    offset=446+16*index
    struct.pack_into('<B3sB3sII',mbr,offset,0,b'\xfe\xff\xff',kind,b'\xfe\xff\xff',start,sectors)
image=out/('SD-NanoKVM-OS-'+(a.name and a.name+'-')+image_name_version+'.img')
with image.open('xb') as dst:
    dst.write(mbr)
    for start, source in [*raw,(BOOT_START,bootimage),(ROOT_START,rootimage)]:
        dst.seek(start * SECTOR_SIZE)
        with source.open('rb') as src:shutil.copyfileobj(src,dst,4*1024*1024)
assert image.stat().st_size==DATA_START * SECTOR_SIZE
archive=out/(image.name+'.zip')
with zipfile.ZipFile(archive,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=9) as z:z.write(image,image.name)
manifest={'version':a.version,**image_metadata,'kernel':release,'rootfs_archive_sha256':sha(a.rootfs_archive),**{file.name.partition('.')[0]+'_sha256':sha(file) for file in [*a.boot_file,*(file for _,file in raw)]},'image_bytes':image.stat().st_size,'zip_bytes':archive.stat().st_size,'partitions':[{'number':1,'start':BOOT_START,'sectors':BOOT_SECTORS,'filesystem':'FAT16'},{'number':2,'start':ROOT_START,'sectors':ROOT_SECTORS,'filesystem':'F2FS'},{'number':3,'start':DATA_START,'sectors':'remaining SD capacity; created on first boot','filesystem':'exFAT'}]}
(out/'build-manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
(out/'SHA256SUMS').write_text(''.join(sha(x)+'  '+x.name+'\n' for x in [image,archive,out/'build-manifest.json']))
print(json.dumps(manifest,indent=2))
