"""Rebuild the R34 result glyphs, clock, plaque and pulse from PC resources."""
from pathlib import Path
import os
import struct
import subprocess
from collections import deque, defaultdict

import numpy as np

here = Path(__file__).resolve().parent

def build(n, root, out):
    src = n / 'src'
    lib = n / 'vendor/lz4'
    subprocess.run([os.environ.get('CC','cc'),'-c',lib/'lz4.c','-o',root/'lz.o'],check=True)
    units = 'native_assets native_asset_storage original_net_password original_time_attack_visit original_matrix'.split()
    link = ['-fuse-ld=lld', '-Wl,-Xlink=/force:unresolved'] if os.name == 'nt' else []
    subprocess.run([os.environ.get('CXX','c++'),'-std=c++20','-O0','-g0','-ffp-contract=off',
           '-ffunction-sections','-fdata-sections','-Wl,--gc-sections',*link,'-I',src,'-I',lib,here/'result.cpp',
           *[src/(u+'.cpp') for u in units],root/'lz.o','-o',out],check=True)
    (root/'lz.o').unlink()

def render(base,program,back=None):
    args=[program] if back is None else [program, 'timer']
    data=subprocess.check_output(args, cwd=base, input=back)
    return np.frombuffer(data,dtype='<u4').reshape((-1,160,240))

def rgb(x):
    return (((x>>19)&31)|((x>>6)&992)|((x<<7)&31744)).astype('<u2')

def lz(b):
    # BIOS 0x10 WRAM LZ77, independent word-aligned chunks.
    data=bytearray(struct.pack('<I',len(b)*256+16))
    keys=defaultdict(deque)
    pos=0
    while pos<len(b):
        flag=len(data)
        data.append(0)
        for bit in range(7,-1,-1):
            if pos==len(b):break
            q=keys[b[pos:pos+3]]
            while q and q[0]<pos-4096:q.popleft()
            best=2
            for j in reversed(q):
                m=3
                while m<18 and pos+m<len(b) and b[j+m]==b[pos+m]:m+=1
                if m>best:best,d=m,pos-j
                if m==18:break
            if best==2:
                data.append(b[pos]);best=1
            else:
                data[flag]|=1<<bit
                data+=struct.pack('>H',((best-3)<<12)|(d-1))
            for j in range(pos,pos+best):keys[b[j:j+3]].append(j)
            pos+=best
    data+=bytes(-len(data)%4)
    return data

def table(name,items,kind='u8'):
    a=[int(i) for i in items]
    return (f'static const {kind} {name}[{len(a)}] __attribute__((aligned(4)))={{\n'+
            ''.join('    '+','.join(map(str,a[k:k+24]))+',\n' for k in range(0,len(a),24))+'};\n')

def bake(base,program,out):
    print("Preparing original 240x160 artwork",flush=True)
    raw=render(base,program)
    timer=rgb(render(base,program,raw[1].tobytes()))
    title=rgb(raw[1]); digits=rgb(raw[2:14,33:42])
    slots=[52,61,69,84,92,101,109,124,132,141,149,164,172,181]
    rawglyphs=np.array([digits[:,:,x:x+8] for x in slots])
    palette,indices=np.unique(rawglyphs,return_inverse=True)
    assert len(palette)<=256
    codes=indices.astype('u1').reshape(rawglyphs.shape)
    for n in range(156):
        dest=title[33:42].copy()
        syms=[n if n<12 else n%12 if i&1 else (n//12+i//2-1)%12 for i in range(14)]
        for i,c in enumerate(syms):dest[:,slots[i]:slots[i]+8]=palette[codes[i,c]]
        for i in [4,8]:
            if 11 in syms[i:i+2]:dest[:,slots[i]+8]=digits[11,:,slots[i]+8]
        assert np.array_equal(dest,rgb(raw[2+n,33:42])),(n,np.where(dest!=rgb(raw[2+n,33:42])))
    clock=np.concatenate([timer[::10,6:20,187:203],timer[:10,6:20,203:219]])
    for t in range(31):
        dest=title.copy()
        dest[6:20,187:203]=clock[t//10]
        dest[6:20,203:219]=clock[4+t%10]
        assert np.array_equal(dest,timer[t])
    keep=np.rint(np.arcsin(np.linspace(-1,1,11))*45/np.pi).astype(int)%90
    pulse=np.frombuffer(subprocess.check_output([program,'pulse']),dtype='u1').astype(int)
    phase=np.abs(pulse[:,None]-pulse[keep]).argmin(axis=1)
    # Only store changes of intensity. No rounded loop period or clock drift.
    changes=np.where(phase[1:]!=phase[:-1])[0]+1
    # Omit the original external URL and registration prompt on the offline port.
    plaque=title[124:146].copy();plaque[3:19,36:204]=0
    center=title[43:51,32:208]
    layers=rgb(raw[158+keep,43:51,32:208])-center
    chunks=[title[i:i+8] for i in range(0,56,8)]+[plaque[:11],plaque[11:]]
    chunks.extend(np.split(codes.transpose(1,2,3,0),2))
    chunks.extend([clock,center,*layers])
    chunks=[lz(x.tobytes()) for x in chunks]
    print('BIOS compressed chunk sizes',list(map(len,chunks)))
    offsets=np.cumsum([4*len(chunks)]+list(map(len,chunks[:-1]))).astype('<u4')
    blob=offsets.tobytes()+b''.join(chunks)
    waits=np.diff(np.concatenate([[0],changes]))
    assert waits.max()<=15
    seq=np.concatenate([(waits<<4)|phase[changes],[0]])
    assert phase[0]==5 and len(changes)>0
    # Only the black edge of # touches the gap at x=100 or 140.
    assert tuple(digits[11,[3,5,5],[100,100,140]])==(0,1057,2113)
    length=len(blob)+len(slots)+len(palette)*2+len(seq)
    print(len(changes),'transitions,',length,'ROM bytes')
    out.write_text('// Rebuilt with result34/bake.py from the supplied menu assets.\n'+
        table('slot34',slots)+table('palette34',palette,'u16')+
        table('pulse34',seq)+table('art34',blob), newline='\n')
