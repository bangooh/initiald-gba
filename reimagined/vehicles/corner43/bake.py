"""Bake visibility after depth and alpha tests. Only stock wheel draws write IDs.
From Tour: python3 -B corner43/bake.py Native
"""
import os,sys,struct,tempfile,ctypes as ct,subprocess,multiprocessing as mp
from pathlib import Path
import numpy as np
sys.path.insert(0,'garage/render')
import make
from concurrent.futures import ProcessPoolExecutor
def start():
    global read,cars
    read,cars=make.source(arc)
def vehicle(model):
    rims=[]
    car=make.assemble(read,cars[model],rims=rims)
    p,runs,tex,_,_,_=car
    labels={}
    for sl,m,raw,norm in rims:
        x,y,z=m[:3,3]
        # Original assembly: FR, FL, RR, RL. Local +X is screen left.
        corner=(0 if z>0 else 2)+(1 if x<0 else 0)
        labels[sl.start]=1+corner
    assert len(set(labels.values()))==4
    at=0
    for row in runs:
        row[5]=labels.get(at,0)
        at+=3*int(row[0])
    eye,views=make.fit(p[:,:3],model)
    for_pose=[]
    for pos,(cx,_) in enumerate(views):
        angle=(pos-26)*np.pi/128
        q=p.copy()
        q[:,:3]=make.projection(p[:,:3],angle,eye)
        q[:,0]=cx+q[:,0]*make.FOCAL39
        q[:,1]=-1+q[:,1]*make.FOCAL39
        out=np.zeros((320,512),'u1')
        z=np.zeros_like(out,dtype='f4')
        lib.raster(q.ctypes.data,runs.ctypes.data,len(runs),tex.ctypes.data,lut.ctypes.data,512,320,z.ctypes.data,out.ctypes.data,4)
        # Only columns with a clear majority of wheel coverage can move.
        samples=out.reshape(80,4,128,4)
        groups=[]
        for i in range(1,5):
            mask=(samples==i).sum(axis=(1,3))>=12
            cols=[]
            for x in np.flatnonzero(mask.any(axis=0)):
                y=np.flatnonzero(mask[:,x])
                if len(y)<4:continue
                a,b=int(y[0]),int(y[-1])
                if b-a+1!=len(y):continue
                # Keep the outer tyre row and the contact shadow fixed.
                b-=1
                assert a>=16 and b<80
                cols.append((int(x),a,b))
            groups.append(cols)
        for_pose.append(groups)
    return for_pose
def encode(groups):
    pool=bytearray()
    idx=[]
    existing={}
    cols=0
    high=0
    for poses in groups:
        for sections in poses:
            record=bytearray()
            counts=list(map(len,sections))
            record+=bytes(counts)
            for k,sec in enumerate(sections):
                for x,a,b in sec:
                    record+=bytes((x,a,b))
            high=max(high,sum(counts))
            cols+=sum(counts)
            r=bytes(record)
            if r not in existing:
                existing[r]=len(pool)
                pool+=r
            idx.append(existing[r])
    print('35*53 poses',cols,'wheel columns;',high,'peak;',len(pool),'bytes;',len(existing),'layouts',flush=True)
    assert high<=64 and len(pool)<(1<<24)
    s=struct.pack('<%dI'%len(idx),*idx)+pool
    Path('corner43/contact.bin').write_bytes(s)
if __name__=='__main__':
    arc=Path(sys.argv[1])
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=os.name=='nt') as tmp:
        lib,lut=make.tools(tmp)
        src=Path('garage/render/player.cpp').read_text()
        assert src.count('out[pix]=index;')==1
        f=Path(tmp)/'tag.cpp'
        f.write_text(src.replace('out[pix]=index;','out[pix]=(byte8)color;'))
        so=Path(tmp)/'tag.so'
        pic=[] if os.name=='nt' else ['-fPIC']
        subprocess.run([os.environ.get('CXX','c++'),'-std=c++17',*pic,'-shared','-O3',str(f),'-o',str(so)],check=True)
        l=ct.CDLL(str(so))
        l.raster.argtypes=lib.raster.argtypes
        l.raster.restype=None
        lib=l
        if 'fork' in mp.get_all_start_methods():
            with ProcessPoolExecutor(max_workers=3,mp_context=mp.get_context('fork'),initializer=start) as w:
                encode(list(w.map(vehicle,range(35))))
        else:
            start()
            encode([vehicle(i) for i in range(35)])
