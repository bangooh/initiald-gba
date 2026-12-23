"""Compile exact 8bpp OBJ layouts from the mask union in R45. No pixel reduction."""
import sys
from pathlib import Path
from functools import lru_cache
import numpy as np
import itertools, struct
here=Path(__file__).resolve().parent
files=(here/'mask.bin').read_bytes()
x=np.frombuffer(files,'u1').reshape(-1,10240)
im=np.concatenate((x[:,:8192].reshape(-1,2,2,4,8,8,8).transpose(0,1,3,5,2,4,6).reshape(-1,64,128),x[:,8192:].reshape(-1,1,4,2,4,8,8).transpose(0,1,3,5,2,4,6).reshape(-1,16,128)),axis=1)
a=im!=0
for dy in (1,2,3):
    a[:,dy:]|=im[:,:-dy]!=0
    a[:,:-dy]|=im[:,dy:]!=0
masks=a.reshape(-1,10,8,16,8).any(axis=(2,4))
maskval=(masks<<np.arange(16)).sum(axis=2)
# GBA OBJ width,height in tiles; attr0 shape, attr1 size
shapes={(1,1):(0,0),(2,2):(0,1),(4,4):(0,2),(8,4):(1,3),(4,2):(1,2),(4,1):(1,1),(2,1):(1,0),(1,2):(2,0),(1,4):(2,1),(2,4):(2,2)}
CAP=120
def prune(items):
    keep={}
    for t,c,seq in items:
        if t<=CAP and (t not in keep or c<keep[t][0]):keep[t]=(c,seq)
    best=1<<30
    for t in sorted(keep):
        c,v=keep[t]
        if c<best:
            best=c
            yield (t,c,v)
def join(parts,other):
    return tuple(prune((t+r,c+z,u+v) for t,c,u in parts for r,z,v in other))
def move(parts,x,y):
    return tuple((t,c,tuple((xx+x,yy+y,w,h) for xx,yy,w,h in seq)) for t,c,seq in parts)
empty=((0,0,()),)
@lru_cache(None)
def options(mask,w,h,stride):
    if not any(mask):return empty
    b=[]
    if (w,h) in shapes:
        cost=16+12*(1 if w==stride else h)
        b.append((w*h,cost,((0,0,w,h),)))
        if sum(n.bit_count() for n in mask)==w*h:return tuple(b)
    for i in range(1,w):
        l=options(tuple(m&((1<<i)-1) for m in mask),i,h,stride)
        r=options(tuple(m>>i for m in mask),w-i,h,stride)
        b.extend(join(l,move(r,i,0)))
    for j in range(1,h):
        t=options(mask[:j],w,j,stride)
        btm=options(mask[j:],w,h-j,stride)
        b.extend(join(t,move(btm,0,j)))
    return tuple(prune(b))
def src(x,y):
    if y<8:return 32*((y>>2)*2+(x>>3))+8*(y&3)+(x&7)
    return 128+8*(x>>2)+4*(y&1)+(x&3)
def streams(seq):
    oam=[]; dmas=[]; tiles=0; proof=np.zeros((10,16),dtype=bool)
    for x,y,w,h in seq:
        shape,size=shapes[w,h]
        oam.append((y*8+shape*16384,x*8+size*16384,0x400+tiles*2))
        assert not proof[y:y+h,x:x+w].any()
        proof[y:y+h,x:x+w]=True
        for k in range(h):
            base=src(x,y+k)
            assert src(x+w-1,y+k)==base+w-1
            if dmas and dmas[-1][0]+dmas[-1][1]==base:
                dmas[-1][1]+=w
            else:dmas.append([base,w])
        tiles+=w*h
    assert tiles<=CAP and len(dmas)<64 and len(oam)<64
    return oam,dmas,proof
def layout(row):
    opts=empty
    for y,w,h in [(0,8,4),(4,8,4),(8,4,2)]:
        for x in range(0,16,w):
            mask=tuple((v>>x)&((1<<w)-1) for v in row[y:y+h])
            result=options(mask,w,h,w)
            opts=join(opts,move(result,x,y))
    t,c,seq=min(opts,key=lambda x:x[1]+2*x[0])
    o,d,p=streams(seq)
    return t,o,d,p
stats=[];table=[];bank=bytearray();used={}
for i,row in enumerate(maskval.tolist()):
    t,o,d,p=layout(row)
    assert np.all(~masks[i]|p)
    stats.append([t,len(o),len(d)])
    b=struct.pack('<BB',len(o),len(d))+b''.join(struct.pack('<BB',*pair) for pair in d)+b''.join(struct.pack('<HHH',*v) for v in o)
    if b not in used:
        used[b]=len(bank)//2
        bank.extend(b)
    table.append(used[b])
assert len(bank)<131072
print('Layouts',len(used),'Table',len(table)*2,'Body',len(bank),flush=True)
for col in np.array(stats).T:print((col.min(),col.mean(),np.percentile(col,95),col.max()))
(here/'layout.bin').write_bytes(struct.pack('<1855H',*table)+bank)
