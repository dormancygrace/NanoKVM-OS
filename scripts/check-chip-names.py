#!/usr/bin/env python3
"""The code all devices share names no chip or model and asks for no CPU.

What differs between chips is a question in server-cpp/src/device/soc.hpp, answered in soc/<chip>/server. What
differs between models is a field of devices/<model>/device.yaml. A chip takes no file from another chip's
directory: what two of them need is in parts/. A check like "is this aarch64?" works until the
second chip with that CPU. Comments may name both. `EXCEPTIONS` are the
names from before this rule: remove one when its code has moved, and do not add any.
"""
import re
import subprocess
import sys

MODEL = re.compile(r'"(cube|lite|pcie|pro(-desk|-pcie)?)"')
SHARED = ['server-cpp/src', 'server-cpp/tools', 'server-cpp/CMakeLists.txt', 'web/src']
CODE = re.compile(r'\.(c|cpp|h|hpp|inc|S|ts|tsx)$|CMakeLists\.txt$')
# Instruction set extensions (__riscv_xtheadvector) are features of a CPU, not a chip.
NAME = re.compile(r'sg2002|sg200x|cv18\dx|cvi[-_]|cvimodel|ax630c?|axera|axmodel|__aarch64__|__riscv\b'
                  r'|alpine_arch\b\)*\s*[=!]=|CMAKE_SYSTEM_PROCESSOR', re.I)
OTHER_CHIP = re.compile(r'(?:\bsoc|\.\.)/([\w.-]+)')
COMMENT = re.compile(r'''("(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])*'|`(?:\\.|[^`\\])*`)|//[^\n]*|/\*.*?\*/''', re.S)
CMAKE_COMMENT = re.compile(r'("(?:\\.|[^"\\])*")|#[^\n]*')

EXCEPTIONS = {
    'server-cpp/src/common/arch.hpp': 'the name of the CPU architecture itself',
    'server-cpp/CMakeLists.txt': 'the C906 string functions',
    'server-cpp/src/ai/mcp_tools.inc': 'the text size limits of both chips in one description',
    'server-cpp/src/usb/gadget.hpp': 'the SG2002 file with the unique ID',
    'server-cpp/src/video/edid_profiles.cpp': 'the families of monitor profiles, which device.yaml chooses from',
    'server-cpp/src/video/edid_profiles.hpp': 'the families of monitor profiles, which device.yaml chooses from',
    'server-cpp/src/video/mjpeg.cpp': 'the SG2002 picture comparison driver',
    'server-cpp/src/video/monitor.cpp': 'a parameter of the SG2002 capture driver',
    'server-cpp/src/video/screen_text.cpp': 'the model files and the driver of the TPU and the NPU',
    'server-cpp/src/video/settings.cpp': 'parameters of the SG2002 capture and codec drivers',
    'server-cpp/src/video/source.cpp': 'a parameter of the SG2002 codec driver',
    'server-cpp/src/video/watermark.cpp': 'the SG2002 region driver',
    'web/src/pages/desktop/menu/settings/about/credits.tsx': 'the credit of a project',
}


def without_comments(path, text):
    pattern = CMAKE_COMMENT if path.endswith('CMakeLists.txt') else COMMENT
    # Newlines stay, so the line numbers are those of the file.
    return pattern.sub(lambda m: m[1] or '\n' * m[0].count('\n'), text)


def other_chips(path, line, chips):
    """The directories of other chips that LINE of a file of soc/ or parts/ names."""
    own = path.split('/')[1] if path.startswith('soc/') else None
    return [m[0] for m in OTHER_CHIP.finditer(line) if m[1] in chips and m[1] != own]


def borrowed():
    """Lines of soc/ and parts/ that take a file from the directory of another chip."""
    files = subprocess.run(['git', 'ls-files', '-z', '--', 'soc', 'parts'], capture_output=True, text=True, check=True).stdout.split('\0')
    chips = {path.split('/')[1] for path in files if path.startswith('soc/') and path.count('/') >= 2}
    for path in files:
        if not path or path.endswith(('.md', '.patch')):
            continue
        try:
            with open(path, encoding='utf-8') as f:
                text = f.read()
        except UnicodeDecodeError:
            continue
        code = CODE.search(path)
        if code:
            text = without_comments(path, text)
        for number, line in enumerate(text.split('\n'), 1):
            if not code and line.lstrip().startswith('# '):
                continue
            for name in other_chips(path, line, chips):
                yield f'{path}:{number}: "{name}": what several chips need belongs in parts/'


def main():
    files = subprocess.run(['git', 'ls-files', '-z', '--', *SHARED], capture_output=True, text=True, check=True).stdout
    found, failed = set(), False
    for path in filter(CODE.search, files.split('\0')):
        with open(path, encoding='utf-8') as f:
            lines = without_comments(path, f.read()).split('\n')
        for number, line in enumerate(lines, 1):
            m = NAME.search(line) or path.startswith('server-cpp/') and MODEL.search(line)
            if not m:
                continue
            found.add(path)
            if path not in EXCEPTIONS:
                failed = True
                print(f'{path}:{number}: "{m[0]}" in shared code: see the top of scripts/check-chip-names.py')
    for path in sorted(EXCEPTIONS.keys() - found):
        failed = True
        print(f'{path}: names no chip any more: remove it from EXCEPTIONS in scripts/check-chip-names.py')
    for problem in borrowed():
        failed = True
        print(problem)
    return failed


if __name__ == '__main__':
    sys.exit(main())
