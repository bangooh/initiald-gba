"""Build fixed aspect ratios from the ID3-04 projections shipped in camera39.
No per-frame lateral displacement is allowed to stretch a selected master.
Run from Tour with python3 rigid45/ratios.py."""
from pathlib import Path
import math, csv, numpy as np
here = Path(__file__).resolve().parent
q = np.fromfile(here.parent/'camera39/extents.bin','<i2').reshape(66,2,54,16).astype('f8')/16
views = [0]+[5*i/112.8542099 for i in range(1,5)] + [3.6/(4.599998474+d) for d in (10,5,2,0)]
peer = [math.tan(i*math.pi/128) for i in (0,2,5,8,13,20)]
def layout(model, front, angles):
    samples = []
    # Focus on the distances where two tyres, door and rear glass are legible.
    for dist in ([4,4.5,5,6,7,8,10,12] if front else [0,.5,1,1.5,2,3,4,6]):
        station=dist+front
        row=q[model,front,int(12+station*2 if station<=8 else 20+station)]
        h=row[-1]-row[-2]
        offsets=np.asarray(angles)*(dist+(0 if front else 4.599998474))
        w=np.interp(offsets,1.2*np.arange(7),row[1:14:2]-row[:14:2])
        samples.append(np.where(offsets<=7.2,w/h,np.nan))
    raw=np.nanmedian(samples,axis=0)
    # The last two renders are most often used near the previous 125x60 cap.
    # Bound their gaps too. Smooth ln(aspect) under a monotone step constraint.
    limit=2.12 if front else 2.09
    a=np.log(np.minimum(raw,limit))
    if len(angles)==9:
        bounds=[1.07]*6+[1.069,1.025]
    else:
        bounds=[1.115]*5
    # Constrain the nearly side-on angles where the two limits meet.
    ramp=np.r_[0.,np.cumsum(np.log(bounds))]
    # Isotonic least squares on log proportions minus the maximum step ramp.
    z=a-ramp
    groups=[]
    for x in z:
        groups.append((x,1))
        while len(groups)>1 and groups[-2][0]<groups[-1][0]:
            y,n=groups.pop()
            x,m=groups.pop()
            groups.append(((x*m+y*n)/(m+n),m+n))
    fit=np.exp(np.array([x for x,n in groups for _ in range(n)])+ramp)
    assert np.all(np.diff(fit)>-1e-8) and np.all(fit[1:]/fit[:-1]<np.array(bounds)+1e-7)
    return raw, fit
with (here/'shape.h').open('w', newline='\n') as f, (here/'ratios.csv').open('w',newline='') as g:
    rows=csv.writer(g)
    rows.writerow(['index39','bumper','angle_index','median_projected_w_h','locked_w_h','q12'])
    print('// Generated from camera39/extents.bin by rigid45/ratios.py.',file=f)
    for start,end,angles,label in ((0,32,views,'width45'),(31,66,peer,'peer45')):
        print(f'static const u16 {label}[{end-start}][2][{len(angles)}]={{',file=f)
        for m in range(start,end):
            print(' {',end='',file=f)
            for front in range(2):
                raw,fit=layout(m,front,angles)
                values=np.rint(fit*4096).astype(int)
                print('{'+','.join(map(str,values))+'},',end='',file=f)
                for k,v in enumerate(values):rows.writerow((m,front,k,round(raw[k],5),round(fit[k],5),v))
            print('},',file=f)
        print('};',file=f)
