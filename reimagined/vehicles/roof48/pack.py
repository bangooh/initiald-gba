"""R75 reversible lamp codes from the reset table."""
from pathlib import Path
import numpy as np,struct
from collections import Counter
def array(a,k):return np.asarray(a,dtype=k).tobytes()
def put(name,data):
    Path('roof48/'+name+'.bin').write_bytes(data)
r=np.fromfile('color46/reset.bin','<u2')
positions=r[:3710].view('<u4').tolist()+[len(r)-3710]
commands=r[3710:].tolist()
common=[k for k,v in Counter(commands).most_common(255) if k!=0][:254]
ids={v:i+1 for i,v in enumerate(common)}
packed=bytearray();offsets=[]
for i,j in zip(positions,positions[1:]):
    offsets.append(len(packed))
    assert commands[j-1]==0
    for c in commands[i:j-1]:
        if c in ids:packed.append(ids[c])
        else:packed+=struct.pack('<BH',255,c)
    packed.append(0)
for i,idx in enumerate(offsets):
    rez=[]
    while packed[idx]:
        n=packed[idx];idx+=1
        if n==255:
            rez.append(struct.unpack_from('<H',packed,idx)[0]);idx+=2
        else:rez.append(common[n-1])
    assert rez==commands[positions[i]:positions[i+1]-1]
put('lights',array(offsets,'<u4')+array([0]+common,'<u2')+packed)
print('Lamp bytes',len(packed)+7930,'total bytes',sum(x.stat().st_size for x in Path('roof48').glob('*.bin')))
