"""Trace the dominant source triangle along the route tangent for a fixed OBJ mirror flag."""
from .source import *
from collections import Counter,defaultdict
from math import sin,cos,pi
def axis(r):
 p=np.fromfile(native/'data/courses'/(r['code']+'_path.bin'),'<f4',offset=8).reshape(-1,3).astype(float)
 if r['id']&1:p=p[::-1]
 period=len(p)-1;j=np.arange(r['start'],r['start']+r['goal']+1)
 if r['goal']>period:j%=period
 p=p[j]
 u=np.r_[0,np.linalg.norm(np.diff(p[:,::2],axis=0),axis=1).cumsum()]
 d=np.gradient(p[:,::2],axis=0);rgt=np.c_[-d[:,1],d[:,0]]
 return u,rgt/np.maximum(1e-7,np.linalg.norm(rgt,axis=1))[:,None]
def heading(r,g):
 u,rgt=g[int(r['route'])]
 j=min(len(u)-1,np.searchsorted(u,int(r['m'])));j-=int(j>0 and u[j]+u[j-1]>2*int(r['m']))
 return rgt[j]
def measure(v,f,face_ids,r,g):
 dx,dz=heading(r,g);ay=int(r['ry'])*pi/32768;ax=int(r['rx'])*pi/32768
 p=v[f];a=p[:,1:]-p[:,:1]
 x=a[:,:,1];y=a[:,:,2]*cos(ax)-a[:,:,3]*sin(ax);z=a[:,:,3]*cos(ax)+a[:,:,2]*sin(ax)
 dist=x*(dx*cos(ay)-dz*sin(ay))+z*(dx*sin(ay)+dz*cos(ay))
 area=dist[:,0]*y[:,1]-dist[:,1]*y[:,0]
 d=a[:,:,7]*np.where(p[:,:,7].mean(axis=1)<0,-1.,1.)[:,None]
 num=d[:,0]*y[:,1]-d[:,1]*y[:,0]
 valid=(abs(num)>1e-6)&(abs(area)>1e-6)
 if not valid.any():return
 q=np.argmax(abs(area)*valid)
 r['tri']=int(face_ids[q]);r['slope']=round(float(num[q]/area[q]),7);r['flipUV']=int(num[q]*area[q]<0)
def process(c,rows,g):
 todo=defaultdict(list)
 for r in rows:
    r.update(tri=-1,slope='',flipUV=-1)
    if int(r['mat'])>=0:todo[int(r['chunk']),int(r['batch'])].append(r)
 for ch,j,m,v,f in batches(c):
    group=todo.pop((ch,j),[])
    if not group:continue
    ids=np.arange(len(f))
    if any(r['src']=='mesh'for r in group):
        pts,ix=np.unique(np.round(v[:,1:4],2),axis=0,return_inverse=True)
        ii=ix.ravel()[f]
        graph=coo_matrix((np.ones(ii.size),(ii.ravel(),np.roll(ii,1,axis=1).ravel())),shape=(len(pts),)*2)
        _,L=connected_components(graph,directed=False);lab=L[ii[:,0]]
    for r in group:
        assert int(r['mat'])==m
        pick=ids if r['src']=='object'else ids[lab==int(r['part'])]
        measure(v,f[pick],pick,r,g)
 assert not todo
def make():
 rows=list(csv.DictReader((W/'records.csv').open()));audit=[]
 g=[axis(r)for r in routes]
 for n,c in enumerate(codes):
    st=[q for q in rows if q['scene']==c];process(c,st,g)
    for r in st:
        audit.append(dict(route=r['route'],record=r['rec'],scene=c,sourceMat=int(r['mat']),previousMat=r['bakeMat'],triangle=r['tri'],dU_dRight=r['slope'],sourceFlip=r['flipUV'],previousFlip=r['flip']))
 assert len(audit)==len(rows)
 save('bindings.csv',audit)
if __name__=='__main__':make()
