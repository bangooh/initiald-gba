"""Build the R75 music and effects from PC Native source and audio resources."""
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

import numpy as np

from audio import convert, event_audio
from packing import convert as packing, menus
from .engines import Engines
from . import streams


def gain(src):
    """Read the original stream volume steps from the native player."""
    text = (src/'original_stream_gain.cpp').read_text(encoding='utf-8')
    table = re.search(r'\blevelTable\s*\{([\d,\s]+)\}', text)
    if not table:
        raise ValueError('Missing original stream gain table')
    return packing.gain_header(bytes(int(n) for n in re.findall(r'\d+', table[1])))


def render(native, work):
    """Play the PC selection sequences through the PC mixer and DSP."""
    src = native/'src'
    # The interface sources in this revision pair the IDMS event streams
    # with their DTPK instruments. No importing or sequence capture is needed.
    sources = []
    for line in (menus.HERE/'native.sha256').read_text(encoding='ascii').splitlines():
        expected, name = line.split()
        if not name.startswith('src/'):
            continue
        path = native/name
        if convert.digest(path.read_bytes().replace(b'\r\n', b'\n')) != expected:
            raise ValueError('Unexpected PC audio source revision: ' + name)
        if name.endswith('.cpp'):
            sources.append(path)
    exe = work/'render'
    subprocess.run([os.environ.get('CXX', 'c++'), '-std=c++20', '-O3', '-I', src,
                    menus.HERE/'render_cues.cpp', *sources, '-o', exe], check=True)
    env = os.environ.copy()
    env.pop('IDAS3_MUSIC_BAND_LIMITED', None)
    subprocess.run([exe, native, work], cwd=work, env=env, check=True)


def events(engines, folder, encoder, fir):
    def stinger(name):
        blob = (folder/(name+'.bin')).read_bytes()
        return streams.encode(blob, True, encoder, fir)[0]

    def packets(samples):
        convert.require(len(samples) % 44 == 0, 'Packet alignment')
        raw = convert.execute([encoder], np.rint(samples*16).astype('<i2').tobytes())
        convert.require(len(raw) == 24*(len(samples)//44), 'Truncated DPCM')
        return raw

    return event_audio.render_banks(engines.bank, convert.resample, convert.level, packets, stinger)


def finish(work, engines, encoder, fir):
    out = {}
    for key, value in events(engines, engines.root/'streams', encoder, fir).items():
        p = Path(key)
        if p.parent == packing.SOURCE:
            (work/p.name).write_bytes(value)
        else:
            out[key] = value
    raw, header = packing.raw_audio(work, menus.menu_audio(work, encoder))
    packed = packing.pack_bank(work, raw, header)
    out.update({packing.BANK: packed, packing.BANK_HEADER: header})
    out.update(packing.additional_banks(work, packed, engines.backfire, engines.bank))
    return out


def build(native: Path, output: Path):
    native = native.resolve()
    audio = native/'data/original_audio'
    engines = Engines(audio)
    files = engines.produce()
    files['music25/gain.h'] = gain(native/'src')
    with tempfile.TemporaryDirectory(prefix='tour-sounds-') as tmp:
        work = Path(tmp)
        encoder, fir = streams.tools(work)
        effects, fx_index = engines.sound_effects()
        (work/'effects.bin').write_bytes(effects)
        songs, song_index = streams.music(audio/'streams', encoder, fir)
        (work/'streams.bin').write_bytes(songs)
        index = {'streams': song_index, 'effects': fx_index}
        (work/'components.json').write_text(json.dumps(index), encoding='utf-8')
        del songs, effects
        render(native, work)
        files.update(finish(work, engines, encoder, fir))
    for name, data in files.items():
        packing.verify(name, data)
    for name, data in files.items():
        path = output/name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
