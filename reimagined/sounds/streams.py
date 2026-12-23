"""Encode planar PC SPSD streams to 44-sample Tour packets."""
import os
from pathlib import Path
import struct
import subprocess

import numpy as np

from audio import convert

HERE = Path(convert.__file__).resolve().parent


def tools(work):
    def compile_tool(name):
        exe = work/name
        subprocess.run([os.environ.get('CXX', 'c++'), '-std=c++17', '-O3', '-ffp-contract=off',
                        HERE/(name+'.cpp'), '-o', exe], check=True)
        return exe
    encoder = compile_tool('encode_music')
    return encoder, (compile_tool('stream_filter'), convert.stream_taps())


def encode(blob, victory, encoder, filter_bank):
    convert.require(blob[:4] == b'SPSD' and blob[8] == 0 and blob[9] & 3 and blob[10:12] == b'\xff\0',
                    'Expected a stereo PCM16 SPSD stream')
    size, = struct.unpack_from('<I', blob, 12)
    convert.require(size == len(blob)-64 and size % 4 == 0, 'Invalid PCM16 stream size')
    rate, loop = struct.unpack_from('<HI', blob, 42)
    start = loop + 4096 if blob[9] & 128 else 0
    convert.require(8000 <= rate <= 48000 and start < size//4, 'Invalid stream rate or loop')
    x = np.frombuffer(blob, '<i2', offset=64).reshape(2, -1).mean(0)
    return convert.song_pcm(x, rate, start, victory, encoder, filter_bank)


def music(folder, encoder, filter_bank):
    bank = bytearray()
    index = []
    for key in ['WIN'] + [f'{i:02}' for i in range(2, 14)]:
        paths = [folder/'WIN.bin'] if key == 'WIN' else list(folder.glob(key+'_*.bin'))
        convert.require(len(paths) == 1, f'Expected one PC stream for {key}')
        data, count, first = encode(paths[0].read_bytes(), key == 'WIN', encoder, filter_bank)
        index.append(dict(offset=len(bank), packets=count, loop=first))
        bank.extend(data)
        print(paths[0].name, count, 'packets', flush=True)
    return bank, index
