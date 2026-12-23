from ..roots import MATERIALS as ab
from .source import *
from collections import Counter,defaultdict
import math
from ..contacts import land_ids as land
def info(v,t,m):
 a,b=v[:,1:4].min(0),v[:,1:4].max(0)
 S=v[:,7:9]
 lo,hi=S.min(0),S.max(0)
 span=hi-lo;alpha=float((t[m][:,:,3]<128).mean())if m in t else -1.
 return dict(mat=m,uv=','.join(str(round(float(q),4))for q in [*lo,*hi]),du=round(float(span[0]),4),dv=round(float(span[1]),4),vUp=int(np.dot(v[:,8]-np.mean(v[:,8]),v[:,2]-np.mean(v[:,2]))>0),alpha=round(alpha,4),physH=round(float(b[1]-a[1]),4),physW=round(float(np.hypot(b[0]-a[0],b[2]-a[2])),4))
def mesh(c,n,t):
 cloud=[];chunks=defaultdict(list)
 for ch,j,m,v,f in batches(c):
    dim=np.ptp(v[:,1:4],axis=0)
    if dim[1]>0.2:chunks[ch].append(dict(batch=j,**info(v,t,m)))
    if m not in mats[n][0]or m in land[n]or m not in t:continue
    P,idx=np.unique(np.round(v[:,1:4],2),axis=0,return_inverse=True)
    idx=idx.ravel()[f]
    g=coo_matrix((np.ones(idx.size),(idx.ravel(),np.roll(idx,1,axis=1).ravel())),shape=(len(P),)*2)
    ct,L=connected_components(g,directed=False)
    lo=np.full((ct,3),np.inf);hi=-lo
    np.minimum.at(lo,L,P);np.maximum.at(hi,L,P)
    D=hi-lo;dx,h,dz=D.T;w=np.hypot(dx,dz)
    lab=L[idx[:,0]]
    for q in np.flatnonzero((h>2.2)&(h<23)&(w>1.4)&(w<22)):
        p=(lo[q]+hi[q])*.5;p[1]=lo[q,1]
        vv=v[np.unique(f[lab==q])]
        cloud.append((p,m%2,round(10*min(11,h[q])),dict(src='mesh',owner=-1,chunk=ch,batch=j,part=q,model=-1,scale=1,ry=0,rx=0,**info(vv,t,m))))
 return cloud,chunks
def main():
 full=[];summary=[];counts=[];bb=[];ob=[]
 for n,c in enumerate(codes):
    t=tex(c)
    cloud,chunks=mesh(c,n,t)
    for rev in [0,1]:
        i=n*2+rev;scene='scene_day_'+('reverse'if rev else'forward')
        owners,ds=objects(c,rev)
        tree=cloud.copy()
        matFreq=Counter()
        for ow,j,k,x,y,z,ry,rx,s in owners:
            ids=ds[ow]
            assert len(ids)<=1
            ch=k+next(iter(ids))if ids else -1
            cards=chunks[ch]
            card=max(cards,key=lambda q:q['physW']*q['physH']*(q['alpha']>=.1))if cards else None
            note=dict(src='object',owner=ow,chunk=ch,part=j,model=k,scale=round(s,6),ry=ry,rx=rx)
            if not card:note.update(batch=-1,mat=-1,uv='',du=-1,dv=-1,vUp=-1,alpha=-1,physH=0,physW=0)
            else:note.update(card)
            matFreq[ch,note['mat']]+=1
            tree.append(([x,y,z],8 if k%3!=1 else 1,round(10*min(11,max(5,7.6*s))),note))
        for (ch,m),ct in sorted(matFreq.items()):
            ob.append(dict(route=i,scene=c,chunk=ch,mainTexture=m,ownerCount=ct,materials=' '.join(str(q['mat'])for q in chunks[ch])))
        a=raw(c,scene+'.idasbillboards');o=24
        bset=set()
        for g in range(struct.unpack_from('<I',a,16)[0]):
            num=struct.unpack_from('<I',a,o)[0];o+=4
            for _ in range(num):
                bset.add(struct.unpack_from('<I3f',a,o+4));o+=20
        for ch,ct in Counter(k for k,*_ in bset).items():
            bb.append(dict(route=i,scene=c,chunk=ch,count=ct,materials=' '.join(str(q['mat'])for q in chunks[ch])))
        tab=np.loadtxt(f'build/world/contact{i}.csv',delimiter=',')
        r=np.fromfile(f'build/world/obj{i}.dat',dtype='<u2,i2,u1,u1,i2')
        rec=np.flatnonzero(np.isin(r['f2'],[0,1,8]));assert np.array_equal(tab[:,0],rec)
        assert np.array_equal(tab[:,1:4],np.stack([r['f0'][rec],r['f1'][rec],r['f2'][rec]],1))
        idx=cKDTree(np.array([[*p,k,h]for p,k,h,d in tree],float))
        find=np.column_stack([tab[:,4:7],tab[:,3],r['f3'][rec]])
        dist,j=idx.query(find)
        bad=np.where(dist>.005)[0]
        counts.append(dict(route=i,scene=c,mesh=len(cloud),objects=len(owners),billboards=len(bset),trees=len(tab),matched=int((dist<=.005).sum()),moved=int((tab[:,10]>0).sum()),farError=round(float(dist.max()),6)))
        print(i,c,'mesh',len(cloud),'object',len(owners),'billboards',len(bset),'total',len(tab),'bad',len(bad),flush=True)
        for row,key,err in zip(tab,j,dist):
            slot,m,s,k=map(int,row[:4]);note=tree[key][3]
            assert err<0.005
            assert round((row[8]-row[12])*64)==int(r['f4'][slot])
            full.append(dict(route=i,scene=c,rec=slot,m=m,k=k,flip=int(s>0),side=s,h=int(r['f3'][slot]),riseQ6=int(r['f4'][slot]),srcX=row[4],srcY=row[5],srcZ=row[6],hitX=row[7],hitY=row[8],hitZ=row[9],moved=row[10],roadY=row[12],diff=round(float(err),7),bakeMat=ab[n][[0,1,8].index(k)],**note))
        for kind in [0,1,8]:
            rows=[q for q in full if q['route']==i and q['k']==kind]
            if not rows:continue
            mat=Counter(q['mat']for q in rows)
            summary.append(dict(route=i,scene=c,k=kind,N=len(rows),mesh=sum(q['src']=='mesh'for q in rows),object=sum(q['src']=='object'for q in rows),bake=rows[0]['bakeMat'],match=mat[rows[0]['bakeMat']],top=mat.most_common(1)[0][0],freq=' '.join(f'{a}={b}'for a,b in mat.most_common())))
 save('records.csv',full);save('summary.csv',summary);save('census.csv',counts);save('billboards.csv',bb);save('owners.csv',ob)
if __name__=='__main__':main()
