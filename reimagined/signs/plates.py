"""Rasterize kind-5 faces and markers into their reserved bank slots."""
import csv, collections, struct
from pathlib import Path
import numpy as np
from .source import batches, charts, groups, loadpath, mats, pixels, routes
root=dest=Path("qa69/original")
src=Path('sign63')
pal=np.array([[0,0,0],[41,44,55],[84,91,99],[153,160,161],[215,214,205],[248,248,240],[175,43,29],[230,63,30],[238,140,56],[241,209,97],[23,49,102],[35,82,161],[91,137,192],[40,107,68],[129,76,36],[12,18,27]],dtype=int)
items={}
for name,offset in [('mapping.csv',0),('extra.csv',10000)]:
 for r in csv.DictReader((root/name).open()):
    i,j=int(r['route']),int(r['record'])
    for k in 'route record chunk batch material part chart metre'.split():r[k]=int(r[k])
    for k in 'top_m bottom_m width_m side_m dot12 raw_m'.split():r[k]=float(r[k])
    assert (i,j+offset) not in items
    items[i,j+offset]=r
assert len(items)==754+17
banks=sorted({i&~1 for i,j in items})
assert banks==[0,2,8,10,12,14]
def pack(a):
 n=len(a);q=a.reshape(n//8,8,n//8,8).transpose(0,2,1,3).reshape(-1,8)
 return (q[:,::2]|(q[:,1::2]<<4)).tobytes()
def render(t,q,faces,N):
 # Barycentric texture sampling on the projected source mesh. Wrap both axes.
 SS=4;L=N*SS
 yy,xx=np.indices((L,L));dst=np.stack([(xx+.5)/L,(yy+.5)/L,np.ones_like(xx)],-1)
 out=np.zeros((L,L,4),float)
 for f in faces:
    v=q[f]
    mat=np.c_[v[:,:2],np.ones(3)]
    if abs(np.linalg.det(mat))<1e-5:continue
    a=dst@np.linalg.inv(mat)
    sel=(a>=-1.e-7).all(2)
    uv=a[sel]@v[:,2:]
    iy,ix=np.floor((uv%1)*[t.shape[1],t.shape[0]]).astype(int).T[::-1]
    out[sel]=t[iy,ix]
 alpha=out[:,:,3]/255
 pix=lambda a:a.reshape(N,SS,N,SS,-1).mean((1,3))
 A=pix(alpha);rgb=pix(out[:,:,:3]*alpha[:,:,None])/np.maximum(A,.01)
 ix=(1+((rgb[:,:,None]-pal[None,None,1:])**2).sum(3).argmin(2)).astype('u1')
 ix[A[:,:,0]<.40]=0
 return ix
data=bytearray((src/'tiles.bin').read_bytes())
code=(src/'data.h').read_text()
mini=(src/'tiny64.h').read_text()
stations=[];extras=[];mp=[];notes=[]
existing={(int(q['route']),int(q['record'])):q for q in csv.DictReader(open('qa63/results/boards.csv'))}
dups=[]
for bank in banks:
 sel={k:v for k,v in items.items()if (k[0]&~1)==bank}
 course=routes[bank]['scene']
 info={i:loadpath(routes[i])for i in (bank,bank+1)}
 parts={}
 for ch,bid,mat,V,f in batches(course,mats[bank//2][3]):
    for idx,a,b,ff in groups(V[:,1:4],f):
        cs=charts(V,ff)
        for z,g in enumerate(cs,int(len(cs)>1)):parts[ch,bid,idx,z]=mat,V,g
 cache={};counts=collections.Counter();per={}
 for (i,j),r in sel.items():
    mat,V,g=parts[tuple(r[f]for f in ('chunk','batch','part','chart'))]
    assert mat==r['material']
    vk,ix=np.unique(g.ravel(),return_inverse=True);tri=ix.reshape(-1,3)
    p=V[vk,1:4].astype(float);uv=V[vk,7:9].astype(float)
    pos,u,*_=info[i]
    view=np.array([np.interp(max(0,r['raw_m']-12),u,col)for col in pos[:,::2].T])
    dx,dz=p[:,::2].mean(0)-view
    # The camera faces along the road. Keep the left-right orientation of the surface.
    X=(p[:,2]*dx-p[:,0]*dz)/np.hypot(dx,dz)
    Y=-p[:,1]
    X-=.5*(X.max()+X.min());Y-=.5*(Y.max()+Y.min())
    pole=(course,mat)in {('k_ez',85),('s_vh',95),('n_sy',48)}
    h=r['top_m']-r['bottom_m'];w=r['width_m']
    # Thin, textured roadside objects are represented by their upright silhouette.
    # Preserve the measured height. Quantise horizontal foreshortening like R64.
    ratio=.28 if pole else min([.25,.5,.75,1,1.5,2],key=lambda a:abs(a-np.ptp(X)/max(h,.01)))
    ratio=min(ratio,1.)if .8<w/h<1.2 else ratio
    if not pole and r['shape'] in ('diamond','hexagon'):ratio=1.
    if j>=10000 and w/h>=2:ratio=3.
    if pole and w>h:ratio=min(4.,w/h)
    X=X/max(np.ptp(X),1e-5)*min(1.,ratio)+.5
    Y=Y/max(np.ptp(Y),1e-5)*min(1.,1/ratio)+.5
    q=np.c_[X,Y,uv]
    if pole:
        # The narrow structural meshes have sides and a cap. Retain a single
        # upright face of the same textured object at its measured height.
        q=np.array([[.36,0,0,.995],[.64,0,.995,.995],[.36,1,0,.25],[.64,1,.995,.25]])
        if w>h:
            q[:,0]=[0,1,0,1];q[:,1]=[.375,.375,.625,.625]
        tri=np.array([[0,1,2],[1,2,3]])
    uvrect=tuple(round(float(r[k])/4)for k in ('x0','y0','x1','y1'))
    # Shared texture UV and vertex orientations use the same bank slot.
    uvkey=() if pole else tuple(np.round(q[np.argsort(uv[:,0]+2*uv[:,1]),:2].ravel()*4).astype(int))
    key=(mat,uvrect,uvkey)if not pole else (mat,'bar' if w>h else 'pole')
    # map5.py uses geometric winding on Myogi and Tsuchisaka. Some source batches share the
    # same shading normal on the front face, back face and the support.
    back=r['action'] in ('grey_back','skip_duplicate_kind6')
    r['view12']='marker' if pole else ('back' if back else 'front')
    if back:key=(mat,'back',r['shape'],ratio>2)
    if key not in cache:
        t=pixels(course,mat)
        faces69=render(t,q,tri,8),render(t,q,tri,16)
        if back:
            for img in faces69:img[img!=0]=14 if mat==94 else 3
        cache[key]=faces69
    counts[key]+=1;per[i,j]=(key,ratio,pole)
 print(course,len(sel),len(counts),flush=True)
 # Group rare, oblique views with the closest projection of the same texture coordinates.
 groups69=[]
 for key,n in counts.most_common():
    mat=key[0]
    if len(key)==2:tag=key
    elif key[1]=='back':tag=('back',key[2],key[3])
    else:
        r0=next(r for k,r in sel.items()if per[k][0]==key)
        tag=(mat,key[1],r0['uvfx'],r0['flipy'])
    for ref,rid,tag0 in groups69:
        if tag==tag0:break
    else:rid=len(groups69)
    groups69.append((key,rid,tag))
 ids={key:rid for key,rid,tag in groups69}
 assigned=sorted(set(ids.values()))
 print('  textures',len(assigned),'blank',[(k[0],n) for k,n in counts.items() if not cache[k][0].any()],flush=True)
 assert len(assigned)<=21
 slots={};loc=715
 for rid in assigned:
    key=groups69[rid][0]
    buf=pack(cache[key][0]);assert any(buf),(rid,key)
    data.extend(struct.pack('<BHH',bank,loc,len(buf))+buf);slots[rid]=[loc,0];loc+=1
 # Prefer full-size warning faces, then rear surfaces and small posts.
 def priority(rid):
    return sum(10 if r['view12']=='front' else 1 for k,r in sel.items() if ids[per[k][0]]==rid)
 for rid in sorted(assigned,key=priority,reverse=True):
    if loc+4>736:break
    key=groups69[rid][0]
    buf=pack(cache[key][1])
    data.extend(struct.pack('<BHH',bank,loc,len(buf))+buf);slots[rid][1]=loc;loc+=4
 for i in (bank,bank+1):
    mid=f'static const u16 boardIndex{i}[]={{\n';prefix,rest=code.split(mid)
    arr,tail=rest.split('};',1)
    idxs=list(map(int,arr.strip().strip(',').split(',')))
    orig=np.fromfile(f'build/world/obj{i}.dat','<u2,i2,u1,u1,i2')
    valid=np.flatnonzero(orig['f2']==5)
    if len(idxs)<=max(valid):idxs+=[0]*(max(valid)+1-len(idxs))
    for j in valid:
        r=sel[i,j];key,ratio,pole=per[i,j];lo,hi=slots[ids[key]]
        side=round(r['side_m']*256);t=round(r['top_m']*64);b=round(r['bottom_m']*64)
        assert t>b and r['metre']==orig[j][0]
        # For markers that intersect the shoulder, retain the original top and base.
        span=max(1,round((t-b)*max(1,ratio)))
        m=951 if pole or r['view12']=='back' or r['material']==94 else (938 if bank==14 else 933)
        assert idxs[j]==0
        idxs[j]=632+len(stations)
        old=existing.get((i,j-1))
        dup=(i in (8,9) and old and int(old['material'])==54 and int(old['metre'])==r['metre'] and abs(int(old['sideQ8'])-side)<=2 and abs(int(old['topQ6'])-t)<=2 and abs(int(old['bottomQ6'])-b)<=2)
        if dup:
            r['view12']='merged';dups.append((i,j))
        stations.append((side,1345+len(extras),0 if dup else 1+int((i,j+10000) in sel)))
        extras.append((t,b,lo,hi,span));mp.append(m)
        notes.append([i,j,r['metre'],r['material'],r['chunk'],r['batch'],r['part'],r['chart'],r['view12'],int(pole),side,t,b,span,lo,hi,m])
        if (i,j+10000) in sel:
            r=sel[i,j+10000];key,ratio,pole=per[i,j+10000];lo,hi=slots[ids[key]]
            t=round(r['top_m']*64);b=round(r['bottom_m']*64);span=max(1,round((t-b)*max(1,ratio)))
            m=934 if ratio>2 else (951 if r['view12']=='back' else 938)
            extras.append((t,b,lo,hi,span));mp.append(m)
            notes.append([i,j,r['metre'],r['material'],r['chunk'],r['batch'],r['part'],r['chart'],'sub_'+r['view12'],0,side,t,b,span,lo,hi,m])
    code=prefix+mid+''.join(','.join(map(str,idxs[j:j+32]))+',\n'for j in range(0,len(idxs),32))+'};'+tail
print('merged',dups);assert len(dups)==12 and len(extras)==771
for name,arr in [('Station',stations),('Panel',extras)]:
 head=f'list{name}63[]={{'
 left,right=code.split(head)
 a,b=right.split('};',1)
 code=left+head+a+''.join('{'+','.join(map(str,v))+'},\n'for v in arr)+'};'+b
mini=mini.split('};')[0].rstrip().rstrip(',')+',\n'+''.join(','.join(map(str,mp[k:k+24]))+',\n'for k in range(0,len(mp),24))+'};\n'
with (dest/'matched.csv').open('w',newline='')as fp:
 w=csv.writer(fp);w.writerow('route record metre material chunk batch part chart face12 marker sideQ8 topQ6 bottomQ6 spanQ6 small large tiny'.split());w.writerows(notes)
(dest/'tiny64.h').write_text(mini, newline='\n');(dest/'tiles.bin').write_bytes(data);(dest/'data.h').write_text(code, newline='\n')
# The road atlas uses the pre-merge version until the last placement pass.
(src/'tiny64.h').write_text(mini, newline='\n')
(src/'tiles.bin').write_bytes(data)
(src/'data.h').write_text(code, newline='\n')
