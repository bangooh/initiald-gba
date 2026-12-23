"""Convert GDS-0033 sound/stream and sound/pack directly to Tour audio components."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import platform
import tempfile

import numpy as np

if __package__:
    from . import effects, voices, event_audio
else:
    import effects
    import event_audio
    import voices

HERE = Path(__file__).resolve().parent
RATE = 16777216 / 1064


def digest(data):
    return hashlib.sha256(data).hexdigest()


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def execute(cmd, data):
    return subprocess.run(cmd, input=data, stdout=subprocess.PIPE, check=True).stdout


def resample(x, hz):
    # Keep the SSE path on x86 to limit rounding differences from the original.
    opts = ['-cpuflags', '-avx2-avx-fma3'] if platform.machine().lower() in ('x86_64', 'amd64') else []
    cmd = ['ffmpeg', *opts, '-nostdin', '-v', 'error', '-f', 'f32le', '-ar', str(hz),
           '-ac', '1', '-i', 'pipe:0', '-af', f'aresample={round(RATE)}:filter_size=48:cutoff=0.94',
           '-f', 'f32le', 'pipe:1']
    return np.frombuffer(execute(cmd, x.astype('<f4').tobytes()), '<f4').astype(float)


def level(x, rms, cap):
    x = x - np.mean(x)
    power = np.sqrt(np.mean(x*x))
    require(power > 0, 'silent input')
    gain = min(rms/power, cap*1.12/np.quantile(np.abs(x), .9999))
    return np.clip(x*gain, -cap, cap)


def stream_taps():
    """Read the polyphase coefficients from a periodic train of unit impulses.

    For the 22050 -> 15768 Hz ratio there are 876 phases, each spanning
    72 samples. Spacing the impulses 73 apart isolates one tap at a time.
    Each phase visits all 73 positions because 73 and 1225 are coprime.
    """
    up, down, width, period = 876, 1225, 72, 73
    signal = np.zeros(down*(period+2), dtype='f')
    signal[::period] = 1
    response = resample(signal, 22050)
    phase = np.arange(up)[:, None]
    source = (phase*down)//up + np.arange(width) + 1-width//2
    cycles = (-source*pow(down, -1, period)-1) % period + 1
    coeff = response[phase+cycles*up].astype('<f4')
    require(abs(coeff.sum(1)-1).max() < .0001, 'unexpected resampler filter')
    return coeff.tobytes()


def song(blob, victory, decode, encode, fir=None):
    require(len(blob) >= 64 and blob[:4] == b'SPSD' and blob[8] == 3 and blob[9] & 3
            and blob[10:12] == b'\xff\0', 'expected SPSD planar stereo ADPCM')
    size, = struct.unpack_from('<I', blob, 12)
    require(size == len(blob)-64 and size % 2 == 0, 'invalid SPSD size')
    rate, loop = struct.unpack_from('<HI', blob, 42)
    start = loop + 16384 if blob[9] & 128 else 0
    require(8000 <= rate <= 48000 and start < size, 'invalid SPSD rate or loop')
    pcm = execute([decode], blob[64:])
    require(len(pcm) == 4*size, 'short SPSD decode')
    x = np.frombuffer(pcm, '<i2').reshape(2, size).mean(0)
    return song_pcm(x, rate, start, victory, encode, fir)


def song_pcm(x, rate, start, victory, encode, fir=None):
    size = len(x)
    # Snap both sections independently to 44-sample packets so loop seeks stay exact.
    if rate == 22050:
        require(fir is not None, 'SPSD music requires four-lane resampling')
        exe, taps = fir
        raw = execute([exe], struct.pack('<I', len(x)) + taps + x.astype('<f4').tobytes())
        y = np.frombuffer(raw, '<f4').astype(float)
        # FFmpeg flushes only the samples supported by its reflected tail.
        # Reproduce that count with one complete phase cycle plus the residue.
        cycles, tail = divmod(len(x), 1225)
        require(cycles > 0, 'SPSD track too short')
        expected = (cycles-1)*876 + len(resample(np.zeros(1225+tail), rate))
        require(len(y) in (expected, expected+1), 'unexpected resampler duration')
        y = y[:expected]
    else:
        y = resample(x, rate)
    first = round(start*RATE/rate/44)
    count = first + round((size-start)*RATE/rate/44)
    if first:
        mid = start*RATE/rate
        grid = np.concatenate((np.linspace(0, mid, first*44, endpoint=False),
                               np.linspace(mid, len(y), (count-first)*44, endpoint=False)))
    else:
        grid = np.linspace(0, len(y), count*44, endpoint=False)
    samples = level(np.interp(grid, np.arange(len(y)), y), 22 if victory else 21, 85)
    encoded = execute([encode], np.rint(samples*16).astype('<i2').tobytes())
    require(len(encoded) == 24*count, 'short packet encode')
    return encoded, count, count if victory else first


def streams(root, work):
    folder = root/'sound'/'stream'
    tools = []
    for name in ('decode', 'encode_music', 'stream_filter'):
        exe = work/(name + ('.exe' if os.name == 'nt' else ''))
        subprocess.run([os.environ.get('CXX', 'c++'), '-O3', '-std=c++17', '-ffp-contract=off',
                        HERE/(name+'.cpp'), '-o', exe], check=True)
        tools.append(exe)
    decode, encode, mixer = tools
    fir = (mixer, stream_taps())
    bank = bytearray()
    entries = []
    for key in ['WIN'] + [f'{i:02}' for i in range(2, 14)]:
        paths = [folder/'WIN.bin'] if key == 'WIN' else list(folder.glob(key+'_*.bin'))
        require(len(paths) == 1, f'expected one stream for {key}')
        path = paths[0]
        blob = path.read_bytes()
        data, count, first = song(blob, key == 'WIN', decode, encode, fir)
        entries.append(dict(source=path.relative_to(root).as_posix(), source_sha256=digest(blob),
                            offset=len(bank), bytes=len(data), packets=count, loop=first,
                            sha256=digest(data)))
        bank.extend(data)
        print(path.name, count, 'packets', flush=True)

    def packets(samples):
        require(len(samples) % 44 == 0, 'packet alignment')
        raw = execute([encode], np.rint(samples*16).astype('<i2').tobytes())
        require(len(raw) == 24*(len(samples)//44), 'truncated DPCM')
        return raw

    def stinger(name):
        blob = (folder/(name+'.bin')).read_bytes()
        return song(blob, True, decode, encode, fir)[0]

    clips = event_audio.render(root, resample, level, packets, stinger)
    return bank, entries, clips


def sound_effects(root):
    return pack_effects(effects.extract(root))


def pack_effects(sources):
    items = ['change', 'confirm', 'back', 'result_count', 'count', 'go', 'refill',
             'impact', 'impact_body', 'impact_alt', 'skid', 'skid_alt']
    items += [f'engine_0_{i}' for i in range(1, 6)] + [f'engine_1_{i}' for i in range(6)]
    bank, entries = bytearray(), []
    for name in items:
        pcm, hz, meta = sources[name]
        y = resample(np.frombuffer(pcm, '<i2'), hz)
        if name.startswith('engine'):
            y = level(y, 9 if name.startswith('engine_0') else 12, 34)
        elif name.startswith('skid'):
            y = level(y, 12, 36)
        else:
            y = level(y, 21, 56)
            y[:16] *= np.linspace(0, 1, 16)
            y[-48:] *= np.linspace(1, 0, 48)
        bank.extend(bytes(-len(bank) % 4))
        data = np.rint(y).astype('i1').tobytes()
        entries.append(dict(name=name, offset=len(bank), samples=len(data),
                            source_rate=hz, sha256=digest(data), **meta))
        bank.extend(data)
    bank.extend(bytes(-len(bank) % 4))
    return bank, entries


def convert(root, output):
    root = root.resolve()
    output = output.resolve()
    require(root != output and root not in output.parents, 'choose a separate output directory')
    engine, header, meta = effects.engine_samples(root)
    engine_map, layout = voices.generate(root, meta)
    fx, fx_index = sound_effects(root)
    with tempfile.TemporaryDirectory() as folder:
        songs, song_index, clips = streams(root, Path(folder))
    files = {
        'build/s30/engineSamples21.bin': engine,
        'build/s30/loops.h': header,
        'sound22/voices.bin': engine_map,
        'sound22/layout.h': layout,
        'boost23/data.h': voices.boost(root),
        'build/title_v3/audio/streams.bin': songs,
        'build/title_v3/audio/effects.bin': fx,
        **clips,
    }
    # Separate components: TYPE/SELECT/RESULT need the sequencer and DSP.
    # Never name an incomplete bank audio.bin or audioBank.bin.
    report = dict(rate=RATE, streams=song_index, effects=fx_index,
                  missing_scores=['TYPE', 'SELECT', 'RESULT'],
                  files={p: dict(bytes=len(b), sha256=digest(b)) for p, b in files.items()})
    files['build/title_v3/audio/components.json'] = (json.dumps(report, indent=2)+'\n').encode()
    for name in files:
        dest = output / name
        require(output in dest.resolve().parents and not dest.is_symlink(), f'unsafe path: {dest}')
        require(not dest.exists() or dest.read_bytes() == files[name], f'refusing to overwrite {dest}')
    for name, data in files.items():
        dest = output / name
        dest.parent.mkdir(parents=True, exist_ok=True)
        if not dest.exists():
            with dest.open('xb') as f:
                f.write(data)
        print(name, len(data), digest(data), flush=True)
    return report


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('hostfs', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    convert(args.hostfs, args.output)
