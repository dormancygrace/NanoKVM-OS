#!/usr/bin/env python3
"""Build the complete NanoKVM capture library without MaixCDK or OpenCV.

Requires NANOKVM_LLVM_SDK, NANOKVM_MPI_SOURCE, NANOKVM_MMF_OUTPUT,
and NANOKVM_CAPTURE_OUTPUT. Does not initialize or install hardware services.
"""
import sys
from pathlib import Path

# The shared build helpers are in the repository's scripts/.
sys.path.insert(0, str(Path(__file__).resolve().parents[3] / 'scripts'))
from nanokvm_llvm import Toolchain, target_flags as cpu_flags  # noqa: E402
import hashlib
import json
import os
import shutil
import subprocess
import tempfile
os.environ['PATH'] = '/usr/local/bin:/usr/bin:/bin:/usr/sbin:/sbin'
repo = Path(__file__).resolve().parents[3]
base = repo / 'soc/sg2002/support/additional/kvm'
mpi = Path(os.environ['NANOKVM_MPI_SOURCE']).resolve()
mmf = Path(os.environ['NANOKVM_MMF_OUTPUT']).resolve()
output = Path(os.environ['NANOKVM_CAPTURE_OUTPUT']).resolve()
sdk = Toolchain()
cross = sdk.tool('')
flags = ['-std=gnu++17', '-Wall', '-Wextra', '-Werror', '-fPIC',
         '-ffunction-sections', '-fdata-sections', *cpu_flags(), '-D__CV181X__', '-DNANOKVM_OS']
flags += ['-I'+str(p) for p in [base/'include', repo/'parts/capture', repo/'soc/sg2002/support/additional/kvm_mmf/include', mpi/'include']]
sources = [*sorted((base/'src').glob('*.cpp')), repo/'parts/capture/vi_state_shared.cpp']
if {p.name for p in sources} != {'kvm_vision.cpp', 'vi_state_shared.cpp', 'kvm_capture.cpp', 'kvm_i2c.cpp'}:
    raise SystemExit('Review changed capture source set')
output.mkdir(parents=True, exist_ok=True)
sdk.record(output/'cpu-profile.json', flags)
with tempfile.TemporaryDirectory(prefix='capture-', dir=output) as tmp:
    tmp = Path(tmp)
    objects = []
    for source in sources:
        obj = tmp/(source.stem+'.o')
        subprocess.run([*sdk.compile(True), *flags, '-MD', '-MF', str(tmp/(source.stem+'.d')),
                        '-c', str(source), '-o', str(obj)], check=True)
        objects.append(str(obj))
    dependencies = '\n'.join(p.read_text() for p in tmp.glob('*.d'))
    if 'opencv' in dependencies.lower() or 'maixcdk' in dependencies.lower():
        raise SystemExit('Forbidden transitive capture dependency')
    subprocess.run([*sdk.link(), '-shared', '-Wl,-z,defs,--exclude-libs,ALL', '-Wl,-soname,libkvm.so',
                    '-Wl,--as-needed', *objects, '-L'+str(mmf), '-lkvm_mmf',
                    '-Wl,-rpath-link,'+str(mpi/'lib'), '-Wl,-Map,'+str(tmp/'capture.map'),
                    '-pthread', '-o', str(tmp/'libkvm.so')], check=True)
    link_map = (tmp/'capture.map').read_text()
    if 'opencv' in link_map.lower() or 'maixcdk' in link_map.lower():
        raise SystemExit('Forbidden capture link input')
    shutil.copy2(tmp/'libkvm.so', output/'libkvm.so')
    shutil.copy2(tmp/'capture.map', output/'capture.map')
    (output/'dependencies.d').write_text(dependencies)
manifest = {'libkvm.so': hashlib.sha256((output/'libkvm.so').read_bytes()).hexdigest()}
(output/'manifest.json').write_text(json.dumps(manifest, indent=2)+'\n')
print('Capture linked without OpenCV/MaixCDK.')