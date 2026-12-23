"""Reconstruct all selected kind6 surfaces in the built R69 Signs tree before merges."""
from pathlib import Path
import re,sys,collections,csv
import numpy as np
from .source import batches, charts, loadpath, mats, routes
from ...signs.source import choose, groups, faceparts
dest=Path('build/actors/road')
station=choose()
paths={r['id']:loadpath(r)for r in routes}
head=Path('qa69/original/data.h').read_text()
def table(name):
 body=head.split(name+'[]={')[1].split('};')[0]
 return [list(map(int,words.split(',')))for words in re.findall(r'\{([-\d,]+)\}',body)]
S=table('listStation63');P=table('listPanel63')
tiny=list(map(int,re.findall(r'\d+',Path('qa69/original/tiny64.h').read_text().split('mini64[]={')[1])))
G=list(csv.DictReader(open('qa64/shape/original/shapes.csv')))
def save(file,rs):
 with (dest/file).open('w',newline='')as output:
    w=csv.DictWriter(output,list(rs[0]));w.writeheader()
    for r in rs:w.writerow({k:round(float(v),6)if isinstance(v,(float,np.floating))else v for k,v in r.items()})
O=[]
def unit(v):return v/np.maximum(np.linalg.norm(v),1e-10)
for i in range(0,18,2):
 pair={k:v for k,v in station.items() if k[0]//2==i//2}
 if not pair:continue
 code=routes[i]['scene'];parts={}
 for ch,bid,mat,V,f in batches(code,mats[i//2][4]):
    for idx,a,b,faces in groups(V[:,1:4],f):
        cs=charts(V,faces)
        for num,ff in enumerate(cs,int(len(cs)>1)):
            parts[ch,bid,idx,num]=(mat,V,ff,np.array([(a[0]+b[0])/2,a[1],(a[2]+b[2])/2]))
 for (rid,rec),rr in pair.items():
    ix=list(map(int,head.split(f'boardIndex{rid}[]={{')[1].split('};')[0].strip().rstrip(',').split(',')))[rec]
    side,k,count=S[ix];assert len(rr)==count
    for j,r in enumerate(rr):
        a=tuple(int(r[x])for x in ['chunk','batch','part','chart'])
        mat,V,ff,anchor=parts[a];assert mat==r['material']
        normal=np.array([float(r[x])for x in ['nx','ny','nz']])
        pos,u,__,___,____,tree,edges=paths[rid]
        _,ji=tree.query(anchor)
        step=unit((pos[min(ji+1,len(pos)-1)]-pos[max(0,ji-1)])[::2])
        ids=next(g[0] for g in faceparts(V,ff,step) if np.allclose(g[7],normal,atol=1e-6))
        assert len(ids)==int(r['vertices'])
        uv=V[ids,7:9].astype(float);xyz=V[ids,1:4].astype(float)
        assert np.allclose(np.r_[uv.min(0),uv.max(0)],[float(r[x])for x in ['u0','v0','u1','v1']],atol=1e-6)
        tris=ff[np.isin(ff,ids).all(1)]
        v=V[tris,1:4].astype(float);norms=np.cross(v[:,1]-v[:,0],v[:,2]-v[:,0])
        vnorm=norms.sum(0)/max(np.linalg.norm(norms,axis=1).sum(),1.e-10)
        p=(xyz.max(0)+xyz.min(0))*.5
        def sight(d):
            eye=np.array([np.interp(max(0,r['raw_m']-d),u,col)for col in pos[:,::2].T])
            return unit(p[::2]-eye)
        dots={f'geom{d}':vnorm[::2]@sight(d)for d in [4,6,8,12,16,24,36,48,64]}
        direction=sight(12)
        X=xyz[:,2]*direction[0]-xyz[:,0]*direction[1]
        Y=xyz[:,1]
        U,VV=uv.T
        def corr(s,t):return unit(s-s.mean())@unit(t-t.mean())
        ux,vy,uy,vx=corr(U,X),corr(VV,Y),corr(U,Y),corr(VV,X)
        g=G[k+j];assert int(g['route'])==rid and int(g['record'])==rec and int(g['panel'])==j
        old=r['face'];new='front' if dots['geom12']>0 else 'back'
        change=old!=new
        top,btm,sm,big,span=P[k+j]
        rho=abs(dots['geom12'])*r['width_m']/(r['top_m']-r['bottom_m'])
        report=dict(route=rid,record=rec,metre=r['metre'],station=ix,panel=j,globalPanel=k+j,scene=code,material=mat,chunk=a[0],batch=a[1],part=a[2],chart=a[3],shape=g['geometry'],x0=r['x0'],x1=r['x1'],y0=r['y0'],y1=r['y1'],old=old,winding=new,change=int(change),areaCoherence=np.linalg.norm(vnorm),geoSlope=vnorm[1],shade12=r['dot'],**dots,ux=ux,vy=vy,uy=uy,vx=vx,oldFlipX=r['flipx'],oldFlipY=r['flipy'],ratio=rho,top=top,bottom=btm,small=sm,large=big,tiny=tiny[k+j],span=span)
        O.append(report)
 print(i,code,len(O),flush=True)
assert len(O)==1345
save('facing6.csv',O)
