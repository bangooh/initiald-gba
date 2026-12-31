"""Pack the exact OBJ canvas as indexed 16-byte runs for ARM7TDMI LDM/STM."""
import struct, re, array, sys
from pathlib import Path
art=Path('garage/render')
raw=(art/'player.bin').read_bytes()
poses=[list(map(int,r.split(','))) for r in re.findall(r'\{([0-9,]+)\}',(art/'player.h').read_text())]
assert len(poses)==35 and all(len(p)==53 for p in poses)
def unpack(pos):
    img=bytearray(10240)
    while True:
        off,n=struct.unpack_from('<HH',raw,pos)
        pos+=4
        if not n:break
        assert off+4*n<=len(img)
        img[off:off+4*n]=raw[pos:pos+4*n]
        pos+=4*n
    return bytes(img)
zero=bytes(16)
table=bytearray()
indices=array.array('H')
base=[]
offsets=[]
d={}
sizes=[]
for angles in poses:
    frames=[unpack(p) for p in angles]
    unique=dict.fromkeys(im[i:i+16] for im in frames for i in range(0,len(im),16))
    if len(d.keys() | unique.keys())>65536:
        sizes.append(len(d));d={}
    base.append(len(table)//4-4*len(d))
    for block in unique:
        if block not in d:
            d[block]=len(d);table.extend(block)
    assert len(d)<=65536
    row=[]
    for im in frames:
        row.append(len(indices))
        blocks=[im[j:j+16] for j in range(0,len(im),16)]
        live=[j for j,b in enumerate(blocks) if b!=zero]
        start=prior=live[0]
        for j in live[1:]+[len(blocks)+2]:
            if j-prior>2:
                indices.extend([16*start,1+prior-start])
                indices.extend(d[b] for b in blocks[start:prior+1])
                start=j
            prior=j
        indices.extend([0,0])
        # Independently reconstruct using the exact stream format consumed on GBA.
        canvas=bytearray(10240);p=row[-1]
        while indices[p+1]:
            dst,n=indices[p:p+2];p+=2
            for code in indices[p:p+n]:
                off=4*base[-1]+16*code
                canvas[dst:dst+16]=table[off:off+16]
                dst+=16
            p+=n
        assert p+2==len(indices) and canvas==im
    offsets.append(row)
sizes.append(len(d))
if sys.byteorder!='little':indices.byteswap()
Path('build/player20.tiles').write_bytes(table)
Path('build/player20.ids').write_bytes(indices.tobytes())
with Path('build/player20.h').open('w', newline='\n') as f:
    f.write('static const unsigned playerBank20[35]={'+','.join(map(str,base))+'};\n')
    f.write('static const unsigned playerPose20[35][53]={\n')
    for row in offsets:f.write('    {'+','.join(map(str,row))+'},\n')
    f.write('};\n')
print('Player graphics',len(raw),'->',len(table)+len(indices)*2,'bytes, 16-byte banks',sizes)
