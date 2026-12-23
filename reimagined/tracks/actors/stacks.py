"""Resolve six two-plate Myogi stacks against one shared ground."""
from pathlib import Path
import sys,csv,collections
import numpy as np
from .source import batches, charts, loadpath, mats, routes
from ...signs.source import choose, groups, faceparts
dest=Path('build/actors/road')
def rows(p):return list(csv.DictReader((dest/p).open()))
def save(p,data):
 with (dest/p).open('w',newline='')as f:
    w=csv.DictWriter(f,list(data[0]));w.writeheader()
    for r in data:w.writerow({k:round(float(v),7)if isinstance(v,(float,np.floating))else v for k,v in r.items()})
def key(r):return int(r['route']),int(r['record'])
arrows={key(r):r for r in rows('mapping.csv') if int(r['route'])<2}
stacks=rows('myogi6.csv')
selected=[r for r in rows('supplementary.csv')if int(r['panels'])==2]
src=list(csv.DictReader(open('qa63/source/charts.csv')))
needed={key(r)for r in stacks if len([o for o in selected if o['route']==r['route']and o['stackRecord']==r['record']])}
assert len(needed)==6
CH=collections.defaultdict(list)
for r in src:
 if key(r)in needed:CH[key(r)].append(r)
batches0={}
for ch,bid,mat,V,ff in batches('k_ez',[63]):
 for n,a,t,faces in groups(V[:,1:4],ff):
    batches0[ch,bid,n]=(V,faces,a,t)
out=[];evidence=[]
for x in selected:
 i,j=key(x);stack=int(x['stackRecord']);pair=(i,stack)
 A=arrows[i,j];floor=float(A['Y'])-float(A['bottom_m'])
 oldrows=[t for t in stacks if key(t)==pair]
 assert len(oldrows)==2 and oldrows[0]['newFace']==oldrows[1]['newFace']
 face=oldrows[0]['newFace'];front=face=='front'
 ss=sorted(CH[pair],key=lambda r:(int(r['chunk']),-float(r['py'])))
 assert len(ss)==6
 assert all(abs(float(a['py'])-float(b['py']))<.01 and a['x0']==b['x0']and a['y0']==b['y0'] for a,b in zip(ss[:3],ss[3:]))
 pos,u,period,loop,end,t,edges=loadpath(routes[i])
 for k,r in enumerate(ss[:3]):
    part=tuple(int(r[p])for p in ('chunk','batch','part'))
    V,F,a,tall=batches0[part]
    v=V[np.unique(F.ravel())]
    p=(a+tall)*.5
    eye=np.array([np.interp(max(0,float(r['raw_m'])-12),u,col)for col in pos[:,::2].T])
    view=p[::2]-eye;view/=np.linalg.norm(view)
    tri=V[F,1:4].astype(float);n=np.cross(tri[:,1]-tri[:,0],tri[:,2]-tri[:,0])
    dot=(n[:,::2]@view).sum()/np.linalg.norm(n,axis=1).sum()
    right=v[:,3].astype(float)*view[0]-v[:,1].astype(float)*view[1]
    ux=np.corrcoef(right,v[:,7])[0,1];vy=np.corrcoef(v[:,2],v[:,8])[0,1]
    assert (dot>0)==(ux>0)==front and abs(ux)>.995 and vy>.995
    assert (int(r['x0']),int(r['y0']))==[(0,32),(32,0),(0,0)][k]
    assert abs(float(r['py'])-a[1])<.001 and abs(tall[1]-a[1]-.62)<.005
    if k:assert abs(float(ss[k-1]['py'])-a[1]-.8)<.001
    top=round(64*(tall[1]-floor));bottom=round(64*(a[1]-floor))
    tile=next(z for z in stacks if z['newFace']==face and z['x0']==r['x0']and z['y0']==r['y0'])
    if k<2:
        ref=oldrows[k]
        assert all(tile[z]==ref[z]for z in ('small','large','tiny'))
        ix,ot,ob=ref['globalPanel'],ref['top'],ref['bottom']
    else:
        ix,ot,ob='','',''
        assert 0<a[1]-floor-float(A['top_m'])<.02
    out.append(dict(route=i,record=stack,station=oldrows[0]['station'],panel=k,small=tile['small'],large=tile['large'],tiny=tile['tiny'],top=top,bottom=bottom,span=round(64*(tall[1]-a[1])),oldGlobalPanel=ix,oldTop=ot,oldBottom=ob,action='replace' if k<2 else 'insert',face=face,arrowRecord=j))
    evidence.append(dict(route=i,record=stack,metre=r['metre'],panel=k,material=63,chunk=part[0],batch=part[1],part=part[2],x0=r['x0'],y0=r['y0'],absoluteBottom=a[1],absoluteTop=tall[1],currentRoadY=float(r['py'])-float(r['bottom_m']),sharedRoadY=floor,arrowBottomY=A['Y'],arrowTopY=float(A['top_m'])+floor,geom12=dot,ux=ux,vy=vy,donorRoute=tile['route'],donorRecord=tile['record'],donorPanel=tile['panel']))
assert len(out)==18
save('stacks6.csv',out);save('stacks6_evidence.csv',evidence)
print('Reconstructed',len(out),'source panels for',len(selected),'stacks.')
