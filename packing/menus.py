"""Build the three R75 menu songs in isolation from the original sound banks."""
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import wave

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
from audio.convert import RATE, execute, level, require, resample
from audio.effects import Bank

CUES = ('TYPE', 'SELECT', 'RESULT')
DRIVER = '6b1a51d7576b6333a0aa741ce3b0b3ca6c3818d6de2b092d37b9196672478f67'


def verify_code(native, dst):
    """Copy just the verified sources, never the checkout's prebuilt data."""
    for line in (HERE/'native.sha256').read_text(encoding='ascii').splitlines():
        expected, name = line.split()
        p = native/name
        require(not p.is_symlink() and p.is_file() and p.stat().st_size < 1_000_000,
                f'Missing source file or unsupported link: {name}')
        code = p.read_bytes().replace(b'\r\n', b'\n')
        require(hashlib.sha256(code).hexdigest() == expected,
                f'Expected Reimagined 3a578831 source for {name}')
        (dst/name).parent.mkdir(parents=True, exist_ok=True)
        (dst/name).write_bytes(code)


def prepare(host, work, native):
    verify_code(native, work)
    driver = (host/'binary/AICADRV.bin').read_bytes()
    require(hashlib.sha256(driver).hexdigest() == DRIVER, 'AICA driver mismatch')
    plain = work/'plain'
    (plain/'binary').mkdir(parents=True)
    (plain/'binary/AICADRV.bin').write_bytes(driver)
    banks = plain/'sound/pack'
    banks.mkdir(parents=True)
    for name in (*CUES, 'PACK20', 'PACK21'):
        f = name + '.bin.nz'
        (banks/f).write_bytes(Bank(host/'sound/pack'/f).data)
    project = work/'project'
    project.mkdir()
    env = dict(os.environ, PYTHONOPTIMIZE='0', IDAS3_AUDIO_DRIVER=str(plain/'binary/AICADRV.bin'),
               IDAS3_AUDIO_PROJECT=str(project))
    env.pop('IDAS3_MUSIC_BAND_LIMITED', None)
    for name in ('import_original_selection_music', 'import_original_audio_dsp'):
        subprocess.run([sys.executable, '-B', work/'tools'/(name+'.py'),
                        '--hostfs', plain, '--project', project], cwd=work, check=True, env=env)

    def capture(key):
        temp = work/key
        temp.mkdir()
        (temp/(key+'_sound.bin')).write_bytes((banks/(key+'.bin.nz')).read_bytes())
        target = project/'data/original_audio/selection'/(key.lower()+'.idms')
        for script, arg in (('reference_original_music_sequence', key), ('fix_deferred_pitch', target)):
            subprocess.run([sys.executable, '-B', work/'tools'/(script+'.py'), arg], cwd=work,
                           env=dict(env, IDAS3_AUDIO_WORK=str(temp)), check=True)

    cxx = os.environ.get('CXX', 'c++')
    src = work/'src'
    with ThreadPoolExecutor(max_workers=3) as pool:
        jobs = [pool.submit(capture, key) for key in CUES]
        subprocess.run([cxx, '-std=c++20', '-O3', '-I', src, HERE/'render_cues.cpp',
                        *sorted(src.glob('*.cpp')), '-o', work/'render'], cwd=work, check=True)
        subprocess.run([cxx, '-std=c++17', '-O3', HERE.parent/'audio/encode_music.cpp',
                        '-o', work/'encode'], cwd=work, check=True)
        for job in jobs:
            job.result()
    subprocess.run([work/'render', project, work], cwd=work, env=env, check=True)


def filters():
    # 44100 -> 15768 has 438 phases. Separate 144-tap impulse responses
    # using prime period 149, coprime with the input step of 1225 frames.
    up, down, width, period = 438, 1225, 144, 149
    signal = np.zeros(down*(period+2), dtype='f')
    signal[::period] = 1
    response = resample(signal, 44100)
    phase = np.arange(up)[:, None]
    source = (phase*down)//up + np.arange(width) + 1 - width//2
    cycles = (-source*pow(down, -1, period)-1) % period + 1
    taps = response[phase+cycles*up].astype('<f4')
    require(abs(taps.sum(1)-1).max() < .0001, 'Unexpected menu filter')
    return taps.tobytes()


def menu_audio(folder, encoder):
    kernel = folder/'filter44'
    subprocess.run([os.environ.get('CXX', 'c++'), '-O3', '-std=c++17', '-ffp-contract=off',
                    HERE/'filter44.cpp', '-o', kernel], cwd=folder, check=True)
    coefficients = filters()
    metadata = json.loads((folder/'cues.json').read_text())
    for cue in CUES:
        label = cue.lower()
        info = metadata[label]
        with wave.open(str(folder/(label+'.wav')), 'rb') as wav:
            hz = wav.getframerate()
            require(hz == info['rate'] == 44100 and wav.getnchannels() == wav.getsampwidth() == 2,
                    'Expected 44.1 kHz stereo PCM16')
            pcm = np.frombuffer(wav.readframes(wav.getnframes()), '<i2').reshape(-1, 2).mean(1)
        start = info['loop_start']
        require(info['loop_end'] == len(pcm), 'Invalid menu loop end')
        yield encode_pcm(pcm, start, kernel, coefficients, encoder)


def encode_pcm(pcm, start, kernel, coefficients, encoder):
    """Encode a 44.1 kHz cue, preserving the independent intro and loop spans."""
    hz = 44100
    require(0 < start < len(pcm), 'Invalid rendered loop')
    blob = execute([kernel], struct.pack('<I', len(pcm)) + coefficients + pcm.astype('<f4').tobytes())
    y = np.frombuffer(blob, '<f4').astype(float)
    cycles, tail = divmod(len(pcm), 1225)
    length = (cycles-1)*438 + len(resample(np.zeros(1225+tail), hz))
    require(len(y) in (length, length+1), 'Unexpected menu resampling length')
    y = y[:length]
    # Round the introduction and repeating sections independently.
    first = round(start*RATE/hz/44)
    count = first + round((len(pcm)-start)*RATE/hz/44)
    mid = start*RATE/hz
    grid = np.concatenate((np.linspace(0, mid, first*44, endpoint=False),
                           np.linspace(mid, len(y), (count-first)*44, endpoint=False)))
    samples = level(np.interp(grid, np.arange(len(y)), y), 22, 85)
    data = execute([encoder], np.rint(samples*16).astype('<i2').tobytes())
    require(len(data) == 24*count, 'Short DPCM sequence')
    return data, count, first
