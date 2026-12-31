#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The encoded pictures the capture stub (capture.c) gives the server: clips.py OUTPUT-DIRECTORY CHROMA.

1920x1080 at 60 frames a second of a moving test picture, encoded by FFmpeg at the bit rate of the server's Auto
(video/screen.hpp), with the encoder's settings that matter to who carries the stream: constant bit rate, no B-frames,
one slice, a key frame every ten seconds with its parameter sets. The noise gives the encoder enough to fill the rate. CHROMA is the JPEG pictures' sampling, 422 (SG2002) or 420
(AX630C). For tiled MJPEG the first record is the whole picture, the others changed tiles.
"""
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

SIZE, FPS, SECONDS, GOP, RATE = (1920, 1080), 60, 10, 600, 20000  # kbit/s
SOURCE = f'testsrc2=size={SIZE[0]}x{SIZE[1]}:rate={FPS}:duration={SECONDS}'
VIDEO = {
    'h264': ['-c:v', 'libx264', '-preset', 'ultrafast', '-tune', 'zerolatency', '-profile:v', 'main',
             '-x264-params', f'keyint={GOP}:min-keyint={GOP}:scenecut=0:sliced-threads=0:sei=0'],
    'h265': ['-c:v', 'libx265', '-preset', 'ultrafast', '-tune', 'zerolatency', '-x265-params',
             f'keyint={GOP}:min-keyint={GOP}:scenecut=0:bframes=0:strict-cbr=1:repeat-headers=1:info=0:'
             'log-level=error'],
}
TILE = 128
TILES_CHANGED = 12  # of 135


def ffmpeg(*args):
    subprocess.run(['ffmpeg', '-v', 'error', '-nostdin', '-y', *map(str, args)], check=True)


def record(data, key):
    return struct.pack('<IB', len(data), key) + data


def video(name, directory, work):
    raw = work / name
    ffmpeg('-f', 'lavfi', '-i', f'{SOURCE},noise=alls=16:allf=t', '-pix_fmt', 'yuv420p', *VIDEO[name], '-b:v', f'{RATE}k', '-maxrate', f'{RATE}k',
           '-bufsize', f'{RATE // 2}k', '-f', {'h264': 'h264', 'h265': 'hevc'}[name], raw)
    packets = json.loads(subprocess.check_output(
        ['ffprobe', '-v', 'error', '-f', {'h264': 'h264', 'h265': 'hevc'}[name], '-show_entries',
         'packet=pos,size,flags', '-of', 'json', raw]))['packets']
    data = raw.read_bytes()
    frames = [(data[int(p['pos']):int(p['pos']) + int(p['size'])], 'K' in p['flags']) for p in packets]
    if len(frames) != FPS * SECONDS or not frames[0][1] or sum(key for _, key in frames) != FPS * SECONDS // GOP:
        raise SystemExit(f'{name}: {len(frames)} frames, {sum(key for _, key in frames)} of them key frames')
    (directory / name).write_bytes(b''.join(record(*frame) for frame in frames))


def jpegs(directory, work, chroma):
    ffmpeg('-f', 'lavfi', '-i', SOURCE, '-frames:v', 30, '-pix_fmt', f'yuvj{chroma}p', '-q:v', 5, work / 'p%02d.jpg')
    pictures = [path.read_bytes() for path in sorted(work.glob('p*.jpg'))]
    (directory / 'jpeg').write_bytes(b''.join(record(p, 1) for p in pictures))
    ffmpeg('-f', 'lavfi', '-i', SOURCE, '-frames:v', 60, '-vf', f'crop={TILE}:{TILE}:640:384', '-pix_fmt', f'yuvj{chroma}p',
           '-q:v', 5, work / 't%02d.jpg')
    parts = [path.read_bytes() for path in sorted(work.glob('t*.jpg'))]
    header = struct.Struct('<BBHHH')
    messages = [record(header.pack(1, 1, 1, *SIZE) + struct.pack('<HHHHI', 0, 0, *SIZE, len(pictures[0])) + pictures[0], 1)]
    for i in range(len(parts)):
        chosen = [parts[(i + k) % len(parts)] for k in range(TILES_CHANGED)]
        rects = b''.join(struct.pack('<HHHHI', k % 6 * TILE, k // 6 * TILE, TILE, TILE, len(part))
                         for k, part in enumerate(chosen))
        messages.append(record(header.pack(1, 0, len(chosen), *SIZE) + rects + b''.join(chosen), 0))
    (directory / 'tiles').write_bytes(b''.join(messages))


def main():
    directory = Path(sys.argv[1])
    directory.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as work:
        with ThreadPoolExecutor() as pool:
            for job in [*(pool.submit(video, name, directory, Path(work)) for name in VIDEO),
                        pool.submit(jpegs, directory, Path(work), sys.argv[2])]:
                job.result()


if __name__ == '__main__':
    main()
