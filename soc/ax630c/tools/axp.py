#!/usr/bin/env python3
"""axp: pack and check an AXDL bundle (.axp) for the NanoKVM Pro.

An .axp is a flat ZIP: one XML manifest and the files it names. The host tool
hands FDL1 to the boot ROM's USB download mode and FDL2 to FDL1; FDL2 takes the
partition table and writes the partitions. The manifest follows the bundles of
Sipeed's SDK for this board (build/tools/gen_axp_xml.py, tools/mkaxp).
Usage:
  axp.py pack <out.axp> --fdl1 F --fdl2 F --eip F NAME:KIB[:FILE] ...
        (the partitions in eMMC order; KIB "-" is the rest of the eMMC, last only;
         a partition without FILE is in the table and is not written)
  axp.py check <file.axp>
Every command exits 1 with a message on a malformed input.
"""
import argparse, os, re, shutil, struct, sys, zipfile
import xml.etree.ElementTree as ET

from axpack import FormatError, need, split_fdl

REST = '0xffffffff'                  # the size of the partition that takes the rest
ROM_BASE, FDL2_BASE = 0x3000000, 0x5C000000
FLAGS = {'INIT': 2, 'EIP': 3, 'FDL1': 3, 'FDL2': 3, 'ERASEFLASH': 0, 'CODE': 1}
NAME = re.compile(r'[a-z][a-z0-9_]{0,30}$')    # FDL2 reads 31 UTF-16 units of a name
MANIFEST = 'nanokvm-pro.xml'

def image(parent, name, kind, flag, select, base=0, block=None, file=None, text=None):
    img = ET.SubElement(parent, 'Img', flag=str(flag), name=name, select=str(select))
    ET.SubElement(img, 'ID').text = name
    ET.SubElement(img, 'Type').text = kind
    blk = ET.SubElement(img, 'Block', {} if block is None else {'id': block})
    ET.SubElement(blk, 'Base').text = '0x%X' % base
    ET.SubElement(blk, 'Size').text = '0x0'
    ET.SubElement(img, 'File').text = file
    ET.SubElement(img, 'Auth', algo='0')
    ET.SubElement(img, 'Description').text = text or 'Download %s image file' % name.lower()

def manifest(parts, members):
    """parts: (name, KiB or None, member or None). The order is the SDK's: the handshake,
    the three files for the ROM and FDL1, the optional erase of env, every partition with
    a file and, last, the first stage: an interrupted run leaves the ROM nothing to boot."""
    cfg = ET.Element('Config')
    prj = ET.SubElement(cfg, 'Project', alias='AX620E', name='AX630C', version='1.0')
    ET.SubElement(prj, 'FDLLevel').text = '2'
    table = ET.SubElement(prj, 'Partitions', strategy='1', unit='2')
    for name, kib, _ in parts:
        ET.SubElement(table, 'Partition', gap='0', id=name, size=REST if kib is None else str(kib))
    imgs = ET.SubElement(prj, 'ImgList')
    image(imgs, 'INIT', 'INIT', 2, 1, text='Handshake with romcode')
    image(imgs, 'EIP', 'EIP', 3, 1, ROM_BASE, file=members['eip'])
    image(imgs, 'FDL1', 'FDL1', 3, 1, ROM_BASE, file=members['fdl1'])
    image(imgs, 'FDL2', 'FDL2', 3, 1, FDL2_BASE, file=members['fdl2'])
    if any(name == 'env' for name, _, _ in parts):
        image(imgs, 'ERASEENV', 'ERASEFLASH', 0, 0, block='env', text='Erase env partition')
    for name, _, member in sorted(parts, key=lambda p: p[0] == 'spl'):
        if member:
            image(imgs, name.upper(), 'CODE', 1, 1, block=name, file=member)
    ET.indent(cfg, '\t')
    return ET.tostring(cfg, encoding='unicode') + '\n'

def pack(out, agents, specs):
    parts, sources = [], {'eip': agents['eip'], 'fdl1': agents['fdl1'], 'fdl2': agents['fdl2']}
    members = {'eip': 'eip.bin', 'fdl1': 'fdl1.img', 'fdl2': 'fdl2.img'}
    by_path = {}
    for spec in specs:
        need(':' in spec, 'expected NAME:KIB[:FILE], got %r' % spec)
        name, kib, path = (spec.split(':', 2) + [''])[:3]
        need(NAME.match(name), 'partition name %r' % name)
        need(kib == '-' or kib.isdigit() and int(kib) > 0, '%s: size %r' % (name, kib))
        member = None
        if path:
            path = os.path.realpath(path)
            need(os.path.isfile(path) and os.path.getsize(path) > 0, '%s: no file %s' % (name, path))
            need(kib == '-' or os.path.getsize(path) <= int(kib) * 1024,
                 '%s: %d bytes, the partition holds %s KiB' % (name, os.path.getsize(path), kib))
            # both slots carry the same file once
            member = by_path.setdefault(path, name + '.img')
            sources[member] = path
        parts.append((name, None if kib == '-' else int(kib), member))
    xml = manifest(parts, members)
    for key in ('eip', 'fdl1', 'fdl2'):
        sources[members[key]] = sources.pop(key)
    # Fixed times and modes: the same inputs give the same bundle.
    with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED, allowZip64=True, compresslevel=6) as z:
        def entry(name, size):
            info = zipfile.ZipInfo(name, (1980, 1, 1, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            info.create_system = 3
            info.external_attr = 0o100644 << 16
            info.file_size = size
            return info
        data = xml.encode()
        with z.open(entry(MANIFEST, len(data)), 'w') as f:
            f.write(data)
        for member, path in sources.items():
            with open(path, 'rb') as src, z.open(entry(member, os.path.getsize(path)), 'w') as f:
                shutil.copyfileobj(src, f, 1 << 20)

def number(text, what):
    need(text is not None and re.fullmatch(r'0[xX][0-9a-fA-F]+|[0-9]+', text.strip()), '%s: %r' % (what, text))
    return int(text.strip(), 16 if text.strip().lower().startswith('0x') else 10)

def check(path):
    need(zipfile.is_zipfile(path), 'not a ZIP archive')
    with zipfile.ZipFile(path) as z:
        infos = {i.filename: i for i in z.infolist()}
        need(len(infos) == len(z.infolist()), 'a member name repeats')
        need(all('/' not in n and '\\' not in n for n in infos), 'a member lies in a directory')
        bad = z.testzip()
        need(bad is None, 'member %s fails its CRC' % bad)
        xmls = [n for n in infos if n.lower().endswith('.xml')]
        need(len(xmls) == 1, '%d manifests' % len(xmls))
        try:
            cfg = ET.fromstring(z.read(xmls[0]))
        except ET.ParseError as e:
            raise FormatError('manifest: %s' % e)
        need(cfg.tag == 'Config', 'manifest root %s' % cfg.tag)
        prj = cfg.find('Project')
        need(prj is not None and prj.get('alias') == 'AX620E', 'no AX620E project')
        need(prj.findtext('FDLLevel', '').strip() == '2', 'not a two-agent bundle')
        table = prj.find('Partitions')
        need(table is not None and table.get('strategy') == '1' and table.get('unit') == '2',
             'no partition table in KiB')
        sizes = {}
        rows = table.findall('Partition')
        need(rows, 'empty partition table')
        for k, row in enumerate(rows):
            name, size = row.get('id', ''), row.get('size', '')
            need(NAME.match(name), 'partition name %r' % name)
            need(name not in sizes, 'partition %s repeats' % name)
            need(row.get('gap') == '0', 'partition %s: gap %r' % (name, row.get('gap')))
            if size.lower() == REST:
                need(k == len(rows) - 1, 'partition %s takes the rest and is not the last' % name)
                sizes[name] = None
            else:
                need(size.isdigit() and int(size) > 0, 'partition %s: size %r' % (name, size))
                sizes[name] = int(size) * 1024
        imgs = prj.findall('ImgList/Img')
        seen, used, written, order = set(), set(), [], []
        for img in imgs:
            name, kind = img.get('name', ''), (img.findtext('Type') or '').strip()
            need(name and name not in seen, 'image name %r missing or repeated' % name)
            seen.add(name)
            need((img.findtext('ID') or '').strip() == name, '%s: ID differs from the name' % name)
            need(kind in FLAGS, '%s: type %r' % (name, kind))
            blk = img.find('Block')
            need(blk is not None and img.find('File') is not None and img.find('Auth') is not None
                 and img.find('Description') is not None, '%s: an element is missing' % name)
            need(img.find('Auth').get('algo') == '0', '%s: a file digest is not written here' % name)
            base = number(blk.findtext('Base'), '%s: base' % name)
            number(blk.findtext('Size'), '%s: size' % name)
            flag = number(img.get('flag'), '%s: flag' % name)
            need(flag == FLAGS[kind], '%s: unexpected flag %d' % (name, flag))
            # The only optional action in a Pro bundle is erasing env, off by default.
            selected = '0' if kind == 'ERASEFLASH' else '1'
            need(img.get('select') == selected, '%s: expected select=%s' % (name, selected))
            file = (img.findtext('File') or '').strip()
            need(bool(file) == bool(flag & 1), '%s: flag %d and file %r disagree' % (name, flag, file))
            if file:
                need(file in infos and file != xmls[0], '%s: no member %s' % (name, file))
                need(infos[file].file_size > 0, '%s: member %s is empty' % (name, file))
                used.add(file)
            order.append(kind)
            if kind in ('INIT', 'EIP', 'FDL1', 'FDL2'):
                need(name == kind and blk.get('id') is None, '%s: not the %s entry' % (name, kind))
                want = {'INIT': 0, 'FDL2': FDL2_BASE}.get(kind, ROM_BASE)
                need(base == want, '%s: base %#x, expected %#x' % (name, base, want))
                if kind.startswith('FDL'):
                    try:
                        split_fdl(z.read(file), kind.lower())
                    except FormatError as e:
                        raise FormatError('%s: %s' % (name, e))
            else:
                part = blk.get('id')
                need(part in sizes, '%s: no partition %r' % (name, part))
                if kind == 'ERASEFLASH':
                    need(name == 'ERASEENV' and part == 'env', '%s: unexpected erase target %r' % (name, part))
                else:
                    need(part not in written, 'partition %s is written twice' % part)
                    written.append(part)
                    need(sizes[part] is None or infos[file].file_size <= sizes[part],
                         '%s: %d bytes, partition %s holds %d'
                         % (name, infos[file].file_size, part, sizes[part] or 0))
        for kind in ('INIT', 'EIP', 'FDL1', 'FDL2'):
            need(order.count(kind) == 1, '%d %s entries' % (order.count(kind), kind))
        need(order[0] == 'INIT', 'the handshake is not first')
        need(order.index('FDL1') < order.index('FDL2'), 'FDL2 before FDL1')
        need(order.index('EIP') < order.index('FDL1'), 'EIP after FDL1')
        need(not {'CODE', 'ERASEFLASH'} & set(order[:order.index('FDL2')]),
             'a partition entry before FDL2')
        need(written, 'no partition is written')
        need('spl' not in sizes or written[-1] == 'spl', 'the first stage is not written last')
        need('env' not in written, 'env is written: FDL2 keeps its own environment there')
        stray = set(infos) - used - {xmls[0]}
        need(not stray, 'unused member %s' % ', '.join(sorted(stray)))
        fdl1 = z.read(prj.findtext("ImgList/Img[@name='FDL1']/File").strip())
        eip = infos[prj.findtext("ImgList/Img[@name='EIP']/File").strip()].file_size
        need(struct.unpack_from('<I', fdl1, 16)[0] == eip,
             'FDL1 names a security engine firmware of another size')
        return len(sizes), written, sum(i.file_size for i in infos.values())

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('cmd', choices=['pack', 'check'])
    ap.add_argument('file')
    ap.add_argument('parts', nargs='*')
    ap.add_argument('--fdl1'); ap.add_argument('--fdl2'); ap.add_argument('--eip')
    a = ap.parse_intermixed_args()
    try:
        if a.cmd == 'pack':
            need(a.fdl1 and a.fdl2 and a.eip and a.parts,
                 'pack needs --fdl1, --fdl2, --eip and the partitions')
            pack(a.file, {'fdl1': a.fdl1, 'fdl2': a.fdl2, 'eip': a.eip}, a.parts)
        else:
            need(not a.parts, 'check takes one file')
        try:
            count, written, size = check(a.file)
        except FormatError:
            if a.cmd == 'pack':     # the packer's own output must pass the checks
                os.remove(a.file)
            raise
        print('AXDL bundle OK: %d partitions in the table, %d written (%s), %d bytes unpacked'
              % (count, len(written), ' '.join(written), size))
    except (FormatError, OSError, zipfile.BadZipFile) as e:
        print('%s: %s' % (a.file, e), file=sys.stderr)
        sys.exit(1)

if __name__ == '__main__':
    main()
