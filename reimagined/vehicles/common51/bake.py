"""From Tour: python3 -B common51/bake.py. Fixed-point height normalization."""
import re
from pathlib import Path
import numpy as np
t=np.fromfile('camera39/extents.bin','<i2').reshape(66,2,54,16)
model=list(map(int,re.search(r'model43\[31\]\s*=\s*\{([\d,]+)\}',Path('coach43/tables.h').read_text())[1].split(',')))+list(range(35))
s=Path('share46/layout46.h').read_text().split('static const Parts46')[0]
bounds=np.array([list(map(int,x.split(','))) for x in re.findall(r'\{(\d+,\d+,\d+,\d+,\d+)\}',s)]).reshape(35,53,5)
grip=np.array([list(map(int,row.split(',')))[:4] for row in re.findall(r'\{([-\d,]+)\}',Path('grip21/data.h').read_text().split('shapes21[35]={')[1].split('};')[0])])/4096
D,F,E=4.599998474,112.8542099,1.680000067
# Use the same 54 distance stations as camera39/bake.py. Blend into
# the reconstructed full-mesh projection before rounding either edge.
stations=[i*.5 for i in range(-12,17)]+list(range(9,17))+list(range(20,85,4))
with Path('common51/gain.h').open('w', newline='\n') as o:
    print('// Inverse scale at 54 original mesh stations. 256 at d=0.',file=o)
    print('static const u16 depth51[66][54]={',file=o)
    for i,m in enumerate(model):
        mesh=(t[i,0,:,15]-t[i,0,:,14]).astype(float)
        h0=int(bounds[m,26,3]-bounds[m,26,1]+1)
        series=[]
        for j,station in enumerate(stations):
            d=max(station,-1)
            pd=256*(D+d)/D
            if d>7:
                fade=min((d-7)/8,1)
                far=256*min(mesh[12]/mesh[j],h0/2)
                pd+=(far-pd)*fade
            series.append(round(pd))
        assert series[12]==256 and all(a<=b for a,b in zip(series,series[1:]))
        print('    {'+','.join(map(str,series))+'},',file=o)
    print('};',file=o)
    # A single cap per model avoids a change of scale when the heading changes.
    sizes=np.max(bounds[:,:,2:4]-bounds[:,:,:2]+1,axis=1)
    limit=[max(220,(256*w+123)//124,(256*h+69)//70) for w,h in sizes]
    assert max(limit)<=256
    print('static const u8 minPd51[35]={'+','.join(map(str,limit))+'};',file=o)
    print('static const u16 bearing51[513]={'+','.join(str(round(np.degrees(np.arctan(i/512))*256)) for i in range(513))+'};',file=o)
# Unmodified rear contact in canvas coordinates.
layouts=Path('share46/layout46.h').read_text().split('static const Parts46 parts46[]={')[1]
core=np.array([list(map(int,re.findall(r'\d+',line)))[1:3] for line in layouts.splitlines() if line.strip().startswith('{')])*8
with Path('common51/gain.h').open('a', newline='\n') as o:
    print('// Rear axle midpoint. One stock view per heading, Q8 rows.',file=o)
    print('static const i16 rear51[35][53]={',file=o)
    for m in range(35):
        _,b,_,w=grip[m]
        rows=[]
        for q in range(-26,27):
            c,s=np.cos(q*np.pi/128),np.sin(q*np.pi/128)
            u=np.array([-w,w])
            denom=D+b*c-u*s
            cy=core[bounds[m,q+26,4],1]+32
            v=F*E/denom-1-cy
            rows.append(round(256*v.mean()))
        assert max(map(abs,rows))<32768
        print('    {'+','.join(map(str,rows))+'},',file=o)
    print('};',file=o)
    print('// Rear contact station in Q8 rows from the horizon.',file=o)
    print('static const u16 floor51[35][33]={',file=o)
    for m in range(35):
        Dr=D+grip[m,1]
        B=7+F*E/Dr
        series=[round(256*B*Dr/(Dr+n/2)) for n in range(-2,31)]
        assert max(series)<65536
        print('    {'+','.join(map(str,series))+'},',file=o)
    print('};',file=o)
