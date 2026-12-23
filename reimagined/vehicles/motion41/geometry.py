"""Lossless road-camera table. Use exact wide rows when signed deltas overflow."""
from struct import pack,unpack_from,iter_unpack
from pathlib import Path
here=Path(__file__).resolve().parent
def verify(raw,b):
    assert len(raw)==66*108*32
    for i,(k,) in enumerate(iter_unpack('<H',b[:66*108*2])):
        offset=66*108*2+(k&32767)*16
        if k&32768:
            center=unpack_from('<16h',b,66*108*2+(i%108)*32)
            row=pack('<16h',*(a+c for a,c in zip(unpack_from('<16b',b,offset),center)))
        else:row=b[offset:offset+32]
        assert row==raw[32*i:32*i+32]
def build(raw):
    rows=list(iter_unpack('<16h',raw))
    centers=[tuple(sorted(col)[32] for col in zip(*rows[j::108])) for j in range(108)]
    table=bytearray(b''.join(pack('<16h',*c) for c in centers))
    indices=bytearray();bank={}
    for i,r in enumerate(rows):
        delta=[a-b for a,b in zip(r,centers[i%108])]
        narrow=min(delta)>=-128 and max(delta)<=127
        entry=pack('<16b',*delta) if narrow else pack('<16h',*r)
        if entry not in bank:
            bank[entry]=len(table)//16
            table.extend(entry)
        assert bank[entry]<32768
        indices+=pack('<H',bank[entry]+32768*narrow)
    out=indices+table
    verify(raw,out)
    print('Geometry: 7128 exact rows',len(raw),'->',len(out),'saved',len(raw)-len(out))
    return out
if __name__=='__main__':
    (here/'geometry.bin').write_bytes(build((here.parent/'camera39/extents.bin').read_bytes()))
