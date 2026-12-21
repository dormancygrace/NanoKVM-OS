#!/usr/bin/env python3
"""Keep the Pro Desk stereo capability when selecting a monitor profile."""
from pathlib import Path
import sys

# CTA blocks from the Pro Desk EDID. Two LPCM channels, 32/44.1/48 kHz,
# 16/20/24 bits, front left/right speakers.
AUDIO = bytes.fromhex("23 09 07 07 83 01 00 00")


def with_audio(data):
    if len(data) != 256 or data[126] != 1 or data[128:130] != bytes((2, 3)):
        raise ValueError("expected a base block and a CTA-861 revision 3 extension")
    cta = bytearray(data[128:])
    if sum(data[:128]) % 256 or sum(cta) % 256:
        raise ValueError("bad EDID checksum")
    end = cta[2]
    if not 4 <= end <= 127 - len(AUDIO) or any(cta[127 - len(AUDIO):127]):
        raise ValueError("no room for HDMI audio")
    pos = 4
    while pos < end:
        if cta[pos] >> 5 in (1, 4):
            raise ValueError("unexpected existing audio or speaker block")
        pos += 1 + (cta[pos] & 31)
    if pos != end:
        raise ValueError("truncated CTA block")
    cta[end + len(AUDIO):127] = cta[end:127 - len(AUDIO)]
    cta[end:end + len(AUDIO)] = AUDIO
    cta[2] += len(AUDIO)
    cta[3] |= 0x40
    cta[127] = -sum(cta[:127]) & 255
    return data[:128] + cta


if __name__ == "__main__":
    for name in sys.argv[1:]:
        path = Path(name)
        path.write_bytes(with_audio(path.read_bytes()))
