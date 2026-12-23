"""Retain source parts belonging to each placed building or bark submesh."""
from .survey import *
A=dest
R=list(csv.DictReader((A/'mapping.csv').open()))
parts={
 4:{0:{7:[2],8:list(range(5,16)),88:[2],89:[2]}},
 12:{1247:{13:[0,1,2],26:[0],27:[0],28:[0],29:[0,1]},
     525:{13:[0],14:[0],16:[0,1,2,3,4],17:[0,1,2,3],18:[0,1]},
     799:{12:[0,1],14:[0,1,2],15:[0],16:[0,1,2],17:[0,1],27:[0],60:[0]},
     800:{12:[0,1],13:[0],14:[0,1,2,3,4,5,6],15:[0],16:[0,1,2],17:[0,1],26:[0],27:[0,1,2],60:[0]},
     834:{14:[1,3,6],16:[3,4],19:[1],20:[1]},
     835:{14:[0],15:[0],16:[0],18:[0],19:[0]}}}
rows=[]
for b in (4,12):
 code=routes[b]['scene']
 C={int(r['index']):r for r in R if r['kind']=='2' and int(r['route'])&~1==b}
 D={};mats2=set();N=defaultdict(int)
 for ch,bid,mat,V,F in batches(code,range(300)):
    for index,r in C.items():
        if int(r['chunk'])!=ch or bid not in parts[b][index]:continue
        old=V[:,1:4]
        pts,j=np.unique(np.round(old,2),axis=0,return_inverse=True);j=j.ravel()[F]
        g=coo_matrix((np.ones(j.size),(j.ravel(),np.roll(j,1,axis=1).ravel())),shape=(len(pts),)*2)
        n,L=connected_components(g,directed=False)
        lab=L[j[:,0]]
        for idx in parts[b][index][bid]:
            f=F[lab==idx]
            if not len(f):continue
            v=V[f,1:9].copy()
            xyz=v[:,:,:3].mean((0,1))
            center=np.array([float(r[p])for p in ['X','Y','Z']])
            delta=xyz-center
            if np.linalg.norm(delta)>14:continue
            order=N[index];N[index]+=1;mats2.add(mat)
            D[f'c{index}_{order}_{mat}']=v
            rows.append(dict(bank=b,index=index,chunk=ch,batch=bid,material=mat,part=idx,triangles=len(f),mean_dx=delta[0],mean_dy=delta[1],mean_dz=delta[2]))
 for mat,t in texbank(code,mats2).items():D[f't{mat}']=t
 np.savez_compressed(A/f'context{b}.npz',**D)
 print(code,N)
export('context.csv',rows)
