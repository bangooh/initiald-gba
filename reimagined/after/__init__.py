"""Render and pack the six R75 dialogue songs from Reimagined's sequencer."""
from pathlib import Path
import hashlib
import math
import os
import re
import struct
import subprocess
import tempfile

import numpy as np

from packing import convert, menus

HERE = Path(__file__).resolve().parent
CUES = (34, 35, 38, 33, 36, 37)


def row(values):
    return '{'+','.join(map(str, values))+'}'


def numbers(text,field):
    return list(map(int,re.search(field+r'\s*\{([0-9,]+)\}',text)[1].split(',')))
def fade(src,root,id):
    # The sequencer attenuates individual voices. Approximate this on the
    # pre-mix using the RMS gain of this bank's actual note-on contexts.
    text=(src/'original_music_control.cpp').read_text()
    step=numbers(text,'fadeSteps')[8];levels=numbers(text,'fadeLevels')
    desc=(src/'original_selection_music.cpp').read_text()
    name,level=re.findall(r'\{"([A-Z0-9_]+)\.bin",0x[0-9a-f]+,0x[0-9a-f]+,(\d+)\}',desc)[id]
    blob=(root/f'data/original_audio/music/{name.lower()}.idms').read_bytes()
    notes=[blob[p+104:p+111] for p in range(32,len(blob),112) if struct.unpack_from('<I',blob,p)[0]==1]
    def power(vol):
        energy=0
        for velocity,layer,channel,_,master,_,flags in notes:
            n=velocity
            for k in [layer,channel,127 if flags&1 else int(level),master]+([] if flags&1 else [vol]):
                n=n*2*k>>8
                if n:n+=1
            att=n^255
            if att!=255:att>>=1
            energy+=int(32768*2**(-att/16))**2
        return energy
    head=power(127)
    gains=[]
    for t in range(22):
        v=((127<<16)-(t*735//44)*step)>>16
        gains.append(round(math.sqrt(power(levels[v])/head)*32768))
    return gains


# Digest of the independently encoded 44-sample packets, before bank packing.
DPCM = {
    33: '2444615caa31b1d3b220af5496c93297c40bba821645985e692868df807ad132',
    34: '7b890a278efed25b313392d9de4499a75e529b40a22e5587186855aa0fb0e0a3',
    35: '86fc940e3a0fe7c5309d439bf674c320f4f7268755e97ba8be699dbb5f8b777f',
    36: 'dadbeb5cb4baa6b2c497ed472f98a8faa3acc852a72c8280c0a43df5ab0cd289',
    37: 'c84bf6ab2e2ab41e2cf13612259fad3f04541378b04c0e446a51c83856123e34',
    38: '04ca04f9d16215d58344ee06a6a18a5543b8117ee53c300cb7bfffe79786e129',
}


def encode(cue, mono, first, work, taps):
    # Rounding of the last bit in FFmpeg filters depends on SIMD support.
    # Re-run only the local resampler and accept only the exact packet digest.
    from audio.convert import execute, RATE, level
    for flags in ([], ['-cpuflags', '0'], ['-cpuflags', '-avx2-avx-fma3'], None):
        if flags is None:
            raw, _, intro = menus.encode_pcm(mono,first,work/'filter',taps,work/'encode')
        else:
            args = ['ffmpeg', *flags, '-nostdin','-v','error','-threads','1','-filter_threads','1',
                    '-f','f32le','-ar','44100','-ac','1','-i','pipe:0',
                    '-af',f'aresample={round(RATE)}:filter_size=48:cutoff=0.94','-f','f32le','pipe:1']
            filtered = np.frombuffer(execute(args,mono.astype('<f4').tobytes()),'<f4').astype(float)
            intro = round(first*RATE/44100/44)
            repeat = round((len(mono)-first)*RATE/44100/44)
            mid = first*RATE/44100
            at = np.concatenate((np.linspace(0,mid,intro*44,endpoint=False),
                                 np.linspace(mid,len(filtered),repeat*44,endpoint=False)))
            y = level(np.interp(at,np.arange(len(filtered)),filtered),22,85)
            raw = execute([work/'encode'],np.rint(y*16).astype('<i2').tobytes())
        if hashlib.sha256(raw).hexdigest() == DPCM[cue]:
            return raw, len(raw)//24, intro
    raise ValueError(f'R75 resampling mismatch for cue {cue}')


def render(native, work):
    src = native/'src'
    cxx = os.environ.get('CXX','c++')
    sources = [src/'original_selection_music.cpp', *sorted(src.glob('original_music_*.cpp')),
               *sorted(src.glob('original_audio_dsp*.cpp')), src/'original_ics_audio.cpp',
               src/'original_ics_player.cpp']
    subprocess.run([cxx, '-std=c++20', '-O2', '-ffp-contract=off', '-I', src,
                    HERE/'render.cpp', *sources, '-o', work/'render'], check=True)
    for source, name in [(menus.HERE/'filter44.cpp', 'filter'),
                         (HERE.parents[1]/'audio/encode_music.cpp','encode')]:
        subprocess.run([cxx,'-std=c++17','-O3','-ffp-contract=off',source,'-o',work/name],check=True)
    env = os.environ.copy()
    env.pop('IDAS3_MUSIC_BAND_LIMITED', None)
    taps = menus.filters()
    for cue in CUES:
        audio = subprocess.run([work/'render', native, str(cue)], capture_output=True,
                               check=True, env=env)
        first, end, peak = map(int, audio.stderr.split())
        if len(audio.stdout) != end*4 or not peak:
            raise ValueError(f'Invalid PCM for cue {cue}')
        mono = np.frombuffer(audio.stdout,'<i2').reshape(-1,2).mean(1)
        del audio
        raw, count, start = encode(cue, mono, first, work, taps)
        del mono
        print('Rendered cue', cue, start, count, flush=True)
        yield cue, start, raw


def pack(native, output, work, streams):
    bank = output/convert.BANK
    lut = bank.read_bytes()
    convert.verify(convert.BANK, lut)
    convert.verify(convert.BANK_HEADER, (output/convert.BANK_HEADER).read_bytes())
    tables = []
    for i in range(7):
        words = struct.unpack_from('<2048I', lut, 8192*i)
        tables.append({w >> 24: (w & 4095, j) for j, w in enumerate(words) if not (w & 0xfff000)})
    del lut
    subprocess.run([os.getenv('CC','cc'),'-std=c11','-O2','-I',output,HERE/'recode.c',
                    '-o',work/'convert'],check=True)
    src = native/'src'
    losses = numbers((src/'original_legend_return.cpp').read_text(), 'lossMusic')
    data = bytearray()
    clips, loops, modes, gains = [], [], [], []
    for cue, intro, raw in streams:
        if cue != CUES[len(clips)]:
            raise ValueError('Unexpected cue order')
        length = len(raw)//24
        head = convert.pack_score(raw[:intro*24],tables)
        body = convert.pack_score(raw[intro*24:],tables)
        encoded = head + bytes(-len(head)%4) + body + bytes(-len(body)%4)
        (work/'song').write_bytes(encoded)
        fields = subprocess.check_output([work/'convert',bank,work/'song',str((len(head)+3)//4),
                                          str(intro),str(length),work/'recoded'],text=True)
        mode, split = map(int,fields.split())
        clips.append(row([len(data), length, intro]))
        loops.append(len(data)//4+split)
        modes.append(mode)
        gains.append(row(fade(src,native,cue)))
        data.extend((work/'recoded').read_bytes())
    if len(clips)!=len(CUES) or len(losses)!=31:
        raise ValueError('Incomplete after-race audio')
    text = ['// Generated by music28/configure31.py. Byte offsets, packets, word offsets.',
            'extern const u32 afterBank28[];',
            'static const u8 lossCues28[31]='+row(losses)+';',
            'static const Clip afterSongs28[]='+row(clips)+';',
            'static const unsigned afterLoops28[]='+row(loops)+';',
            'static const u16 afterGain28[][22]='+row(gains)+';',
            'static const u8 afterDelta31[]='+row(modes)+';']
    dest = output/'build/x31'
    dest.mkdir(parents=True, exist_ok=True)
    (dest/'after.bin').write_bytes(data)
    (dest/'banks.h').write_text('\n'.join(text)+'\n', newline='\n')


def build(native, output):
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        pack(native, output, work, render(native, work))
