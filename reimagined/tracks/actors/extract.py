"""Read the same Native banks as survey.py and extract backing plate UVs."""
from .survey import *
A=dest
R=list(csv.DictReader((A/'mapping.csv').open()))
M={0:([60],79),2:([],28),4:([],96),6:([85],27),8:([57],3),10:([],37),12:([],19),14:([24],111),16:([85],27)}
rear=[];aux=[];detailed=[]
for b,(mm,post) in M.items():
 code=routes[b]['scene']
 D=dict(np.load(A/f'bank{b}.npz'))
 for m,t in texbank(code,mm+[post]).items():
    D[f't{m}']=t
    aux.append(dict(bank=b,scene=code,material=m,role='support_sample' if m==post else 'rear',width=t.shape[1],height=t.shape[0],sha256=hashlib.sha256(t).hexdigest()))
 if mm:
    x=[]
    for ch,bid,mat,v,f in batches(code,mm):
        x.extend((ch,bid,mat,j,v[t,1:9].copy())for j,t in enumerate(f))
    pts=np.array([a[4][:,:3]for a in x]).astype(float)
    tree=cKDTree(pts.mean(1));areas=np.cross(pts[:,1]-pts[:,0],pts[:,2]-pts[:,0])
 for r in R:
    if int(r['route'])&~1!=b:continue
    v=D['v'+r['index']];f=D['f'+r['index']];p=v[:,:3].mean(0).astype(float)
    sight=np.array([float(r['viewX']),0,float(r['viewZ'])])
    cur=[]
    if r['kind']=='3' and mm:
        for j in sorted(tree.query_ball_point(p,.65)):
            err0=np.linalg.norm(pts[j][:,None,:]-v[None,:,:3],axis=2).min(1).max()
            if err0>.03 or x[j][0]!=int(r['chunk']):continue
            cur.append(j)
        assert len(cur)==2,(r,len(cur))
        assert all((areas[j]@sight>0)==(float(r['net12'])<0) for j in cur)
        q=np.concatenate([x[j][4]for j in cur])
        D['b'+r['index']]=q
        uv=q[:,6:8]
        rear.append(dict(route=r['route'],record=r['record'],material=r['material'],reverse=mm[0],chunk=x[cur[0]][0],batch=x[cur[0]][1],
                         indices=' '.join(str(x[j][3])for j in cur),rearVisible=int(float(r['net12'])<0),
                         u0=uv[:,0].min(),u1=uv[:,0].max(),v0=uv[:,1].min(),v1=uv[:,1].max()))
    for scope,src,ff,mat in [('source',v,f,r['material'])]+([('opposite',q,np.arange(6).reshape(-1,3),mm[0])]if cur else []):
        for n,idx in enumerate(ff):
            vs=src[idx]
            detailed.append(dict(bank=b,index=r['index'],face=scope,material=mat,tri=n,xyzuv=' '.join(','.join('%.7g'%t for t in row)for row in vs[:,[0,1,2,6,7]])))
 np.savez_compressed(A/f'mesh{b}.npz',**D)
export('backings.csv',rear);export('supplement.csv',aux)
unique={(r['bank'],r['index'],r['face'],r['tri']):r for r in detailed}
export('triangles.csv',list(unique.values()))
