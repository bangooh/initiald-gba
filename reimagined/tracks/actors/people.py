"""Rasterise spectator and parked-car models, then fit the shared OBJ palettes."""
from .owners import *
from .raster import _raster, sample, palette_for


def full(ix):
    code=routes[ix*2]['scene'];pool=defaultdict(list)
    for ch,bid,mat,V,f in batches(code,cars[ix]):pool[ch,mat].append((bid,V,f))
    out={}
    for (ch,mat),lst in pool.items():
        V=np.vstack([v for _,v,_ in lst]);ii=0;F=[];bs=[];bykey={}
        for bid,v,f in lst:
            for idx,a,b,ff in groups(v[:,1:4],f):
                bykey[ch,bid,idx]=int(ff[0,0])+ii
            F.append(f.astype(int)+ii);ii+=len(v);bs.extend([bid]*len(f))
        if not bykey:continue
        F=np.vstack(F);bs=np.array(bs)
        pts,j=np.unique(np.round(V[:,1:4],2),axis=0,return_inverse=True);j=j.ravel();tri=j[F]
        g=coo_matrix((np.ones(tri.size),(tri.ravel(),np.roll(tri,1,axis=1).ravel())),shape=(len(pts),)*2)
        n,L=connected_components(g,directed=False);lab=L[j]
        for k,z in bykey.items():
            take=lab[F[:,0]]==lab[z]
            ff=F[take];v,idx=np.unique(ff,return_inverse=True)
            out[k]=(ch,mat,int(lab[z])),V[v],idx.reshape(-1,3),sorted(set(bs[take].tolist()))
    return out
def group_by_shell(ix):
    q=full(ix)
    rows=[r for r in csv.DictReader((dest/'actors.csv').open())if int(r['route'])//2==ix and r['kind']=='10']
    seen=defaultdict(list)
    for r in rows:
        key=tuple(int(r[k])for k in ('chunk','batch','part'))
        id0,V,F,bs=q[key]
        seen[int(r['route']),id0].append(int(r['metre']))
        yield r,id0,V,F,bs
    for (i,k),gs in seen.items():
        if any(b-a<10 for a,b in zip(gs,gs[1:])):print('DUP',i,k,gs)
def orient(V,F,look):
    xz=V[:,[1,3]].astype(float)
    _,_,vt=np.linalg.svd(xz-xz.mean(0),full_matrices=False)
    axis=vt[0]
    d=xz@axis;d=d-d.mean()
    uv=V[:,7:9]%1
    sel=(uv[:,1]>.5)&(uv[:,0]<.49)
    if (d[sel].mean() if sel.any() else d[0])<0:axis=-axis
    returning=round(float(axis@look),2)
    turn=round(float(axis@[-look[1],look[0]]),2)
    return returning,turn

allactors=list(csv.DictReader((dest/'actors.csv').open()))
uv=defaultdict(list)
for r in csv.DictReader((dest/'people_uv.csv').open()):uv[r['code'],int(r['mat'])].append(r)
data=bytearray()
entries=[];swaps=[];details=[];inventory=[];assets=[];vehicles=[]
def chunk(i,t,b):
    data.extend(struct.pack('<BHH',i,t,len(b))+b)

def slots(i):
    # Explicit allocation shared across both route directions. Keep hardware
    # ranges in use by sign63, Akina's older panels, wall60, rain and smoke.
    avail=set([*range(757,765),773,774,777,*range(868,918),926,927,930])
    used=set()
    for j in (i,i+1):
        used.update(np.fromfile(f'build/world/obj{j}.dat',dtype='<u2,i2,u1,u1,i2')['f2'].tolist())
    if i in (0,2,8):
        assert 8 not in used
        avail.update(range(778,863))
    if i in (2,12):
        assert 3 not in used
        avail.update(range(683,704))
    if i in (2,6,8,16):
        avail.update([*range(765,773),775,776,*range(918,926),928,929])
    if i==8:avail.update([*range(670,683),*range(745,757)])
    if i in (2,8,12):avail.update([*range(935,938),*range(939,951),*range(952,962)])
    if i==14:avail.update([*range(939,951),*range(952,962)])
    if i==12:avail.update([755,756,929])
    if i==0:avail.add(961)
    if i in (6,16):assert not (avail&set([*range(640,683),*range(704,757),*range(931,963)]))
    if i==12:assert not (avail&set([*range(765,773),775,776,*range(918,926),928]))
    return avail

def place_tiles(available,levels):
    # Largest first, best fit in one contiguous OBJ run.
    tiles={};free=available.copy()
    for key,w,h in sorted(levels,key=lambda a:-a[1]*a[2]):
        n=w*h//64
        starts=sorted(k for k in free if k-1 not in free)
        fits=[]
        for k in starts:
            z=k
            while z in free:z+=1
            if z-k>=n:fits.append((z-k,k))
        if not fits:return None
        _,first=min(fits)
        free.difference_update(range(first,first+n))
        tiles[key,w,h]=first
    return tiles
def packed(a):
    h,w=a.shape
    v=a.reshape(h//8,8,w//8,8).transpose(0,2,1,3).reshape(-1,2)
    return (v[:,0]|v[:,1]<<4).astype('u1').tobytes()
def key(r):return int(r['route']),int(r['record'])
def shoe(a):
    nz=np.flatnonzero(a[:,:,3].any(axis=1));assert len(nz)
    delta=len(a)-nz[-1]-1
    if delta:
        a[delta:]=a[:-delta].copy();a[:delta]=0
    return a
def player(code,mat,tex,width,height):
    # The standing quads are camera-facing on either shoulder. Apply UV
    # orientation from the actual material's vertices and wrap its V axis.
    verts=uv[code,mat]
    x,y,u,v=np.array([[float(r[t])for t in ('x','y','u','v')]for r in verts]).T
    assert np.ptp(x)>0 and np.ptp(y)>0
    W=tex.shape[1];H=tex.shape[0]
    # Project the actual chart onto the upright billboard. This handles
    # n_sy quarter-turned UVs and s_uh 77's slanted mesh without a special case.
    basis=np.c_[x,y,np.ones_like(x)]
    transform=np.linalg.lstsq(basis,np.c_[u,v],rcond=None)[0]
    assert np.max(abs(basis@transform-np.c_[u,v]))<1.e-4
    row,col=np.indices((96,64))
    px=x.min()+np.ptp(x)*(col+.5)/64
    py=y.max()-np.ptp(y)*(row+.5)/96
    uu,vv=(np.stack([px,py,px*0+1],axis=-1)@transform).transpose(2,0,1)
    surf=tex[np.floor(vv*H).astype(int)%H,np.floor(uu*W).astype(int)%W].copy()
    surf[(uu<u.min())|(uu>u.max())|(vv<v.min())|(vv>v.max())]=0
    span=max(np.ptp(y),np.ptp(x)*2)
    hh=min(height,max(2,round(height*np.ptp(y)/span)))
    ww=min(width,max(2,round(height*np.ptp(x)/span)))
    canvas=np.zeros((height,width,4),float)
    left=(width-ww)//2
    canvas[-hh:,left:left+ww]=sample(surf,ww,hh,60)
    return shoe(canvas),span

def cars_for(ix,tex):
    # A parked body may span opaque and cutout batches. Match physical
    # components by common model vertices, then retain the largest matching
    # record when both pieces survived the old metre spacing filter.
    rows=list(group_by_shell(ix));merged=defaultdict(list)
    for r,shell,V,F,bs in rows:
        merged[(int(r['route']),shell)].append((r,shell,V,F,bs))
    result=[];omit=set()
    for (route,shell),rs in merged.items():
        for idx,(r,_,V,F,bs)in enumerate(rs):
            peers=[a for a,*_ in rs if abs(int(a['metre'])-int(r['metre']))<10]
            main=max(peers,key=lambda x:int(x['faces']))
            row=key(r)
            mat=int(r['material'])
            if key(main)!=row:omit.add(row)
            point=V[:,1:4].astype(float)
            look=point[:,::2].mean(0)-np.array([float(r['eyeX']),float(r['eyeZ'])])
            look/=np.linalg.norm(look)
            forward,turn=orient(V,F,look)
            yaw=float(np.rad2deg(np.arctan2(-look[0],-look[1])))
            # GBA camera approximated with a shallow downward tilt from the
            # road centre 14m upstream. Original per-vertex UVs and z-buffer.
            image=_raster([(mat,point,V[:,7:9],F)],tex,yaw,4,grade=False)
            assert image[:,:,3].any(),row
            width=np.ptp(point[:,::2]@[-look[1],look[0]])
            height=np.ptp(point[:,1])
            span=max(height,width*.5)
            vehicles.append(dict(route=row[0],record=row[1],metre=r['metre'],code=r['code'],material=mat,chunk=shell[0],component=shell[2],batches=' '.join(map(str,bs)),faces=len(F),yaw=yaw,forward=forward,turn=turn,width_m=width,height_m=height,primary=key(main)[1]))
            if row not in omit:
                result.append(dict(row=row,mat=mat,span=span,forward=forward,turn=turn,image=image,side=abs(float(r['side_m']))))
    return result,omit

def prepare(i):
    code=routes[i]['scene']
    rows=[r for r in allactors if int(r['route'])//2==i//2]
    counts=Counter(int(r['material'])for r in rows if r['kind']!='10')
    tex=texbank(code,{int(r['material']) for r in rows})
    actual,omit=cars_for(i//2,{m:t[::-1]for m,t in tex.items()})
    assert len(omit)==(2 if i==10 else 0)
    allowed=slots(i)
    levels=[];pals={};art={};ref={};priority=[];tiny=[];people={}
    for j,mat in enumerate(sorted(counts)):
        k=('p',mat,0)
        pals[k]=10 if j<(len(counts)+1)//2 else 15
        a,span=player(code,mat,tex[mat],8,16)
        art[k,8,16]=a;levels.append((k,8,16))
        people[mat]=span
        tiny.append((k,8,8))
        priority.append((.1+counts[mat]/sum(counts.values())*3,k,16,32))
    # Every distinct material/heading gets a separate raster. Select the
    # representative whose viewing angle is closest to the median of that
    # group. Mirroring is based on the camera-facing vehicle axis.
    clusters=defaultdict(list)
    for a in actual:
        c=('c',a['mat'],int(a['forward']>=0))
        clusters[c].append(a)
    for k,items in sorted(clusters.items()):
        mid=np.median([abs(q['turn'])for q in items])
        best=min(items,key=lambda q:(abs(abs(q['turn'])-mid),q['side']))
        pals[k]=14
        ref[k]=best
        levels.append((k,16,8))
        benefit=sum(min(1,9/max(q['side'],1))**2 for q in items)
        priority.append((.62+benefit,k,32,16))
    for mat in counts:
        k=('p',mat,0)
        ref[k]=dict(row=key(next(r for r in rows if r['kind']!='10' and int(r['material'])==mat)),turn=0)
    levels+=tiny
    assert place_tiles(allowed,levels) is not None,(code,'base')
    for score,k,w,h in sorted(priority,reverse=True):
        if place_tiles(allowed,levels+[(k,w,h)])is not None:
            levels.append((k,w,h))
    loc=place_tiles(allowed,levels)
    for k,w,h in levels:
        if (k,w,h)in art:continue
        if k[0]=='p':art[k,w,h]=player(code,k[1],tex[k[1]],w,h)[0]
        else:art[k,w,h]=shoe(sample(ref[k]['image'],w,h,70))
    palette={}
    for p in (10,14,15):
        pal=palette_for([a for (k,w,h),a in art.items()if pals[k]==p])
        palette[p]=pal
        for night in (0,1):
            # Same lighting rule as atlas.py for non-foliage actors.
            cols=(pal*8*np.array([.74,.75,.82])+3).astype(int)>>3 if night else pal
            packedpal=cols@np.array([1,32,1024])
            chunk(i+night,0,struct.pack('<B16H',p,0,*packedpal.tolist()))
    shapes=defaultdict(list)
    for k,w,h in levels:
        p=pals[k];tile=loc[k,w,h]
        a=art[k,w,h];pal=palette[p]
        rgb=np.clip(np.rint(a[:,:,:3]/8),0,31).astype(int)
        indices=1+np.argmin(np.sum((rgb[:,:,None]-pal)**2,axis=3),axis=2)
        indices[a[:,:,3]==0]=0
        assert indices[-1].any()
        payload=packed(indices)
        assert len(payload)==w*h//2
        chunk(i,tile,payload)
        shapes[k].append([w,h,(p<<12)|0x800|tile])
        assets.append(dict(bank=i,kind=k[0],material=k[1],orientation=k[2],width=w,height=h,tile=tile,palette=p,source_route=ref[k]['row'][0],source_record=ref[k]['row'][1],opaque=np.count_nonzero(indices)))
    for seq in shapes.values():seq.sort(key=lambda a:-a[1])
    lut={q['row']:q for q in actual}
    for r in rows:
        pair=key(r);mat=int(r['material']);flip=0
        if pair in omit:
            seq=[];lo=hi=0;templ='';kind='duplicate_panel'
        else:
            if r['kind']!='10':
                k=('p',mat,0);span=people[mat];kind='billboard'
            else:
                d=lut[pair]
                k=('c',mat,int(d['forward']>=0));span=d['span']
                flip=int(d['turn']*ref[k]['turn']<0)
                kind='car'
            seq=shapes[k];lo=0;hi=max(1,round(10*span))
            templ='/'.join(map(str,ref[k]['row']))
        result=dict(route=pair[0],record=pair[1],flip=flip,lo=lo,hi=hi,shapes=json.dumps(seq,separators=(',',':')))
        entries.append(result)
        details.append(dict(**result,metre=r['metre'],material=mat,code=code,kind=kind,template=templ))
        if i==2 and mat in (45,46):
            swaps.append({**result,'shapes':json.dumps(shapes['p',91-mat,0],separators=(',',':'))})
    used=sum(w*h//64 for k,w,h in levels)
    inventory.append(dict(bank=i,course=code,spectator_records=sum(counts.values()),spectator_materials=len(counts),parked_records=len(actual)+len(omit),duplicate_panels=len(omit),car_materials=len({a['mat']for a in actual}),car_views=len(clusters),near_people=sum(h==32 for k,w,h in levels),near_cars=sum(w==32 for k,w,h in levels),approved=len(allowed),used=used))
    print(inventory[-1],flush=True)
for bank in range(0,18,2):prepare(bank)
assert len(entries)==1804 and len(vehicles)==318 and len({key(q)for q in entries})==1804
for name,rows in [('map.csv',entries),('swap.csv',swaps),('parked.csv',vehicles),('assignment.csv',details),('banks.csv',inventory),('sprites.csv',assets)]:write(name,rows)
(dest/'tiles.bin').write_bytes(data)
print('total',len(entries),'swapped',len(swaps),'size',len(data))
