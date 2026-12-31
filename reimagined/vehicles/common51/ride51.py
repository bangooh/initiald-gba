"""Run from Tour. Emit the mean suspension projection derivative of each pose."""
from pathlib import Path
from struct import unpack_from
import sys
base=Path('ride42/surfaces.bin').read_bytes()
out=Path(sys.argv[1])
rows=[]
def avg(values):
    return round(sum(values)/len(values))
for m in range(35):
    row=[]
    for pose in range(53):
        offset=unpack_from('<H',base,768+2*(m*53+pose))[0]+768+2*35*53
        n=(base[offset]>>4)+1
        samples=[unpack_from('<3b',base,3*k) for k in base[offset+1:offset+1+n] if k]
        assert samples and all(0<cut<=63 for cut,_,_ in samples)
        row.append(tuple(avg([v[i] for v in samples]) for i in [1,2]))
    rows.append(row)
with out.open('w', newline='\n') as f:
    print('// Mean pitch/roll sensitivities in pixels per radian from ride42/surfaces.bin.',file=f)
    print('static const signed char motionSlope51[35][53][2]={',file=f)
    for row in rows:
        print('  {'+','.join('{%d,%d}'%v for v in row)+'},',file=f)
    print('};',file=f)
