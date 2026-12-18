#!/usr/bin/env python3
"""Build the NanoKVM board service, kvm_system, from this repository alone.

Requires the C906 LLVM SDK and NANOKVM_SYSTEM_OUTPUT. Does not install
or start the service.
"""
import sys
from pathlib import Path

# The shared build helpers are in the repository's scripts/.
sys.path.insert(0, str(Path(__file__).resolve().parents[3] / 'scripts'))
from nanokvm_llvm import Toolchain, target_flags  # noqa: E402
import hashlib, json, os, shutil, subprocess, tempfile
os.environ['PATH']='/usr/local/bin:/usr/bin:/bin:/usr/sbin:/sbin'
repo=Path(__file__).resolve().parents[3]
output=Path(os.environ['NANOKVM_SYSTEM_OUTPUT']).resolve()
sdk = Toolchain()
# The debug data records the compiler's working directory; -ffile-prefix-map
# turns the repository into ./nanokvm-os, so the output does not depend on it.
os.chdir(repo)
main=repo/'soc/sg2002/support/kvm_system/main'
sources=sorted(main.rglob('*.c'))+sorted(main.rglob('*.cpp'))
sources += [repo/'soc/sg2002/support/additional/kvm/src/vi_state_shared.cpp']
flags=['-g','-Wall','-Wextra','-ffunction-sections','-fdata-sections',
       *target_flags(),
       '-DNANOKVM_OS','-Werror=return-type','-Werror=uninitialized','-Werror=sometimes-uninitialized']
output.mkdir(parents=True,exist_ok=True)
sdk.record(output/'cpu-profile.json', flags)
with tempfile.TemporaryDirectory(prefix='system-',dir=output) as directory:
    tmp=Path(directory)
    includes=[main/'include',repo/'soc/sg2002/support/additional/kvm/include']
    includes += sorted(p for p in (main/'lib').iterdir() if p.is_dir())
    # Keep workstation paths out of assertion strings and debug data.
    path_flags = [f'-ffile-prefix-map={src}={name}' for src, name in [
        (repo, './nanokvm-os'),
        (sdk.sdk, './toolchain'),
        (tmp, './build/system')]]
    inc=['-I'+str(p) for p in includes]
    objects=[]
    for i,source in enumerate(sources):
        obj=tmp/(str(i)+'.o')
        cpp=source.suffix=='.cpp'
        subprocess.run([*sdk.compile(cpp),
            '-std='+('gnu++17' if cpp else 'gnu11'),*flags,*path_flags,*inc,'-MD','-MF',str(tmp/(str(i)+'.d')),
            '-c',str(source),'-o',str(obj)],check=True)
        objects.append(str(obj))
    subprocess.run([*sdk.link(),*objects,'-Wl,--gc-sections','-Wl,-z,defs',
        '-Wl,-Map,'+str(tmp/'system.map'),'-pthread','-o',str(tmp/'kvm_system')],check=True)
    dependencies='\n'.join(p.read_text() for p in tmp.glob('*.d'))
    if 'opencv' in dependencies.lower(): raise SystemExit('Unexpected OpenCV dependency')
    subprocess.run([sdk.tool('objcopy'),'--only-keep-debug','kvm_system','kvm_system.debug'],cwd=tmp,check=True)
    subprocess.run([sdk.tool('strip'),'--strip-unneeded','kvm_system'],cwd=tmp,check=True)
    subprocess.run([sdk.tool('objcopy'),'--add-gnu-debuglink=kvm_system.debug','kvm_system'],cwd=tmp,check=True)
    shutil.copy2(tmp/'kvm_system',output/'kvm_system')
    shutil.copy2(tmp/'kvm_system.debug',output/'kvm_system.debug')
    shutil.copy2(tmp/'system.map',output/'system.map')
    (output/'dependencies.d').write_text(dependencies)
manifest={'source_sha256':{str(p):hashlib.sha256(p.read_bytes()).hexdigest() for p in sources},
          'kvm_system_sha256':hashlib.sha256((output/'kvm_system').read_bytes()).hexdigest()}
(output/'licenses').mkdir(exist_ok=True)
shutil.copy2(main/'lib/libqr/LICENSE',output/'licenses/libqr-LICENSE')
(output/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
print('Board service built from the repository sources only.')
