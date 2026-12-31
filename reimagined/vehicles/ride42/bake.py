"""Bake screen derivatives for the 35 chase-view player assemblies.
Run in Tour: python3 -B ride42/bake.py Native scratch
"""
from pathlib import Path
import sys,tempfile,struct,os
import numpy as np
sys.path.insert(0,'garage/render')
import make
from concurrent.futures import ProcessPoolExecutor
import multiprocessing
from scipy.spatial import cKDTree
H,W,S=80,128,4
def init():
    global read,cars
    read,cars=make.source(arc)
def one(model):
    car=make.assemble(read,cars[model],1)
    p,runs,tex,plate,digits,wheel=car
    eye,views=make.fit(p[:,:3],model)
    answer=np.zeros((53,16,3),np.float32)
    for pose,(cx,_) in enumerate(views):
        angle=np.pi*(pose-26)/128
        c,s=np.cos(angle),np.sin(angle)
        q=p.copy()
        uv=make.projection(p[:,:3],angle,eye)
        uv[:,0]=cx+uv[:,0]*make.FOCAL39
        uv[:,1]=-1+uv[:,1]*make.FOCAL39
        q[:,:3]=uv
        q[:,5]=-c*p[:,5]+s*p[:,7]
        q[:,7]=c*p[:,7]+s*p[:,5]
        ids=np.zeros((H*S,W*S),'u1');z=np.zeros_like(ids,dtype='f4');out=np.zeros((H,W),'u1')
        lib.raster(q.ctypes.data,runs.ctypes.data,len(runs),tex.ctypes.data,table.ctypes.data,W*S,H*S,z.ctypes.data,ids.ctypes.data,S)
        lib.reduce(ids.ctypes.data,out.ctypes.data,W,H,S)
        make.contour(out)
        # Derivatives of v = f(E-y)/(D+xcross) at neutral pitch and roll.
        # Local +X projects left. Local +Z points forward. The rasterizer
        # keeps reciprocal eye depth at every covered 4x sample.
        for j in range(16):
            patch=out[:,8*j:8*j+8]
            yy=np.nonzero(patch)[0]
            if len(yy)<5:continue
            low=yy.max()
            # Use the dark lower body seam. Keep contact pixels at rest,
            # avoid lamp/number plate rows and preserve the upper contour.
            opts=range(max(10,low-11),max(11,low-3))
            def score(t):
                band=patch[t-2:t+2]
                return int(np.count_nonzero(band[1:]!=band[:-1]))+int(np.count_nonzero((band>=23)&(band<=39)))*3+abs(low-6-t)*1.3
            cut=min(opts,key=score)
            if cut<=yy.min()+3:continue
            # Sample visible surfaces near the centre of this strip. The
            # median suppresses depth jumps behind openings in the body.
            start=max(0,int(yy.min()))
            iz=z[start*S:cut*S,8*j*S:8*(j+1)*S]
            iy,ix=np.where(iz[::3,::3]>0)
            if not len(ix):continue
            iz=iz[iy*3,ix*3]
            u=((ix*3+.5)/S+8*j-cx)
            v=((iy*3+.5)/S+start+1)
            d=1/iz
            y=eye-v*d/make.FOCAL39
            x=-u*d/make.FOCAL39*c+(d-make.DEPTH39)*s
            zz=u*d/make.FOCAL39*s+(d-make.DEPTH39)*c
            # Small-angle derivative includes perspective from the change
            # of eye depth for a rotated point, not only vertical travel.
            dp=(-zz*make.FOCAL39+v*y*c)*iz
            dr=(x*make.FOCAL39-v*y*s)*iz
            answer[pose,j]=(cut,np.median(dp),np.median(dr))
    print(model,cars[model]['folder'],np.count_nonzero(answer[:,:,0]),flush=True)
    return answer
def pack(data):
    # Each strip uses one index into a shared representative triple.
    # Build the representatives deterministically by maximum weighted error.
    x=data[data[...,0]!=0].astype(float)
    x=np.rint(x).astype('i4')
    weight=np.array([5.,1.,1.8])
    keys=[x[0]]
    err=np.full(len(x),1e20)
    for i in range(254):
        err=np.minimum(err,np.sum(((x-keys[-1])*weight)**2,axis=1))
        keys.append(x[np.argmax(err)])
    for _ in range(10):
        sel=cKDTree(np.array(keys)*weight).query(x*weight)[1]
        for j in range(len(keys)):
            m=x[sel==j]
            if len(m):keys[j]=np.rint(m.mean(0)).astype('i4')
    keys=np.array([[0,0,0],*keys])
    assert keys.min()>=-128 and keys.max()<=127
    index=np.zeros(data.shape[:-1],dtype='u1')
    index[data[...,0]!=0]=1+cKDTree(keys[1:]*weight).query(x*weight)[1]
    delta=abs(keys[index]-data)[index!=0]
    print('cut, pitch, roll abs deviations: avg, peak',delta.mean(0),delta.max(0))
    print('representative ranges',keys.min(0),keys.max(0))
    # Strip transparent margins without quantizing the projection again.
    offsets=bytearray();pool=bytearray();seen={}
    for row in index.reshape(-1,16):
        lo,hi=map(int,np.flatnonzero(row)[[0,-1]])
        entry=bytes([lo+16*(hi-lo)])+row[lo:hi+1].tobytes()
        if entry not in seen:
            seen[entry]=len(pool)
            pool+=entry
        offset=seen[entry]
        offsets+=struct.pack('<H',offset)
        assert bytes(lo)+pool[offset+1:offset+hi-lo+2]+bytes(15-hi)==row.tobytes()
    print('Surface bytes',768+len(offsets)+len(pool),'unique segments',len(seen))
    return keys.astype('i1').tobytes()+offsets+pool
if __name__=='__main__':
    arc,work=map(Path,sys.argv[1:3])
    work.mkdir(exist_ok=True,parents=True)
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=os.name=='nt') as tmp:
        lib,table=make.tools(tmp)
        if 'fork' in multiprocessing.get_all_start_methods():
            with ProcessPoolExecutor(max_workers=int(sys.argv[3]) if len(sys.argv)>3 else 2,mp_context=multiprocessing.get_context('fork'),initializer=init) as jobs:
                data=np.array(list(jobs.map(one,range(35))))
        else:
            init()
            data=np.array([one(i) for i in range(35)])
    np.save(work/'ref.npy',data)
    print(data.min((0,1,2)),data.max((0,1,2)))
    Path('ride42/surfaces.bin').write_bytes(pack(data))
