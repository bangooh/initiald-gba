"""Fit the R63 sign art to the measured outlines and allocate the R64 slots."""
import csv, struct, hashlib, collections
from pathlib import Path
import numpy as np
from .source import pixels
source=Path('.')
survey=Path('qa64/shape/original')
data=(source/'sign63/data.h').read_bytes()
blob=(source/'sign63/tiles.bin').read_bytes()
assert hashlib.sha256(data).hexdigest()=='c6dc62be066f54997ee2fb2b436c4a026ac208aca1cee914804c87dccc5b8a71'
assert hashlib.sha256(blob).hexdigest()=='6e0201230f913233e5a703a881962ec660463e5efd8b655d425212b3bcaf0880'
old={};p=0
while p<len(blob):
    b,t,n=struct.unpack_from('<BHH',blob,p);p+=5
    assert (b,t) not in old
    old[b,t]=blob[p:p+n];p+=n
assert p==len(blob)
tiles=dict(old)
def load(path):
    with path.open()as stream:return list(csv.DictReader(stream))
audit=load(survey/'shapes.csv')
boards=load(source/'qa63/results/boards.csv')
vertices=collections.defaultdict(list)
def index(r):return r['route'],r['record'],r['panel']
for row in load(survey/'vertices.csv'):
    vertices[index(row)].append([float(row[c])for c in ('x','y','tex_x','tex_y')])
assert len(audit)==len(boards)==len(vertices)==1345
# The baseline palette and nearest-colour metric are those of qa63/art.py.
pal=np.array([[41,44,55],[84,91,99],[153,160,161],[215,214,205],[248,248,240],[175,43,29],[230,63,30],[238,140,56],[241,209,97],[23,49,102],[35,82,161],[91,137,192],[40,107,68],[129,76,36],[12,18,27]])
for b in (0,2,4,8,10,12,14):
    assert old[b,0][2:]==((pal>>3)@np.array([1,32,1024])).astype('<u2').tobytes()
def rebake(row,layout,n):
    # Express each upright outline in [0,1]^2. Keep the original corner UVs
    # and resolve the viewing side with the same 12 m rule as qa63/sort.py.
    v=np.array(vertices[index(row)])
    xy=v[:,:2].copy();uv=v[:,2:].copy();kind=row['geometry']
    if int((xy[:,0]-xy[:,0].mean())@uv[:,0]<0)!=int(layout['flipx']):xy[:,0]=1-xy[:,0]
    if kind=='diamond':
        corners=np.array([[0,.5],[.5,0],[1,.5],[.5,1]])
    elif kind=='hexagon':
        corners=np.array([[0,.5],[.25,0],[.75,0],[1,.5],[.75,1],[.25,1]])
    else:
        assert kind=='six_corners'
        corners=np.array([[0,1],[0,.70],[.46,0],[.54,0],[1,.70],[1,1]])
    ix=np.argmin(np.linalg.norm(corners[:,None]-xy,axis=2),axis=1)
    assert len(set(ix))==len(corners)==len(v)
    # Fit on the snapped profile. Quantize the face at nominal width: a
    # shared 4-pixel-wide source would erase the top row of a distant diamond.
    transform=np.linalg.lstsq(np.c_[corners,np.ones(len(v))],uv[ix],rcond=None)[0]
    transform=np.round(transform,5)
    def inside(x,y):
        if kind=='diamond':return abs(x-.5)+abs(y-.5)<=.500001
        if kind=='hexagon':return abs(x-.5)+.5*abs(y-.5)<=.500001
        return abs(x-.5)<=np.minimum(.50,.04+.46*y/.70)+1.e-6
    y,x=(np.mgrid[:n,:n]+.5)/n
    mask=inside(x,y)
    assert mask.any(0).all() and mask.any(1).all()
    if row['face']=='back':
        # Inherit the SignTest neutral reverse face for single-sided meshes.
        ix=np.full((n,n),3,dtype='u1')
    else:
        tex=pixels(row['code'],int(row['material']))
        s=6
        y,x=(np.mgrid[:n*s,:n*s]+.5)/(n*s)
        u,v=np.moveaxis(np.stack([x,y,np.ones_like(x)],axis=-1)@transform,-1,0)
        tx=np.clip(np.floor(u).astype(int),int(row['x0']),int(row['x1'])-1)
        ty=np.clip(np.floor(v).astype(int),int(row['y0']),int(row['y1'])-1)
        rgb=tex[ty,tx,:3].astype('i4')
        weights=inside(x,y).astype('i4')
        def down(z):return z.reshape(n,s,n,s,-1).sum(axis=(1,3))
        colour=down(rgb*weights[:,:,None])/np.maximum(1,down(weights))
        ix=((np.sum((colour[:,:,None]-pal)**2,axis=3).argmin(axis=2)+1)).astype('u1')
    ix[~mask]=0
    q=ix.reshape(n//8,8,n//8,8).transpose(0,2,1,3).reshape(-1,8)
    return (q[:,::2]|(q[:,1::2]<<4)).tobytes()
# Reclaim slots for three common far-view masks. Redirect only byte-identical
# faces, then move any overlapping 16x16 block intact before reusing a slot.
redirect={(0,951):929,(10,951):952,(10,962):948}
for (bank,t),dst in redirect.items():assert old[bank,t]==old[bank,dst]
for bank,duplicate in ((0,640),(10,668)):
    assert old[bank,939]==old[bank,duplicate]
    redirect[bank,939]=duplicate
    redirect[bank,931]=939
    tiles[bank,939]=tiles.pop((bank,931))
assert (14,935)not in tiles
redirect[14,934]=935
tiles[14,935]=tiles.pop((14,934))
for bank in (0,2,4,8,10,12,14):
    for t in (951,934,962):tiles[bank,t]=old[4,t]
header,lines=data.decode().split('static const Panel63 listPanel63[]={\n')
lines=lines.splitlines()
assert len(lines)==len(audit)+1 and lines[-1]=='};'
updates={};changed=[]
for j,(row,layout)in enumerate(zip(audit,boards)):
    bank=int(row['route'])&~1
    assert all(row[k]==layout[k]for k in ('route','record','metre','material','face','x0','y0','x1','y1'))
    spec=list(map(int,lines[j].strip('{},').split(',')))
    assert spec[2:4]==[int(row['tile8']),int(row['tile16'])]
    assert [spec[k]for k in(0,1,4)]==[int(layout[k])for k in('topQ6','bottomQ6','spanQ6')]
    for k,n in ((2,8),(3,16)):
        t=spec[k]
        if not t:continue
        dst=redirect.get((bank,t),t)
        if int(row['mismatch']):
            if bank==2 and t in (746,640):
                dst=756 if n==8 else 752
                assert (bank,dst)not in old
            value=rebake(row,layout,n)
            assert updates.setdefault((bank,dst),value)==value,(bank,dst,row['record'])
        spec[k]=dst
    if int(row['mismatch'])or spec[2:4]!=[int(row['tile8']),int(row['tile16'])]:
        changed.append(dict(route=row['route'],record=row['record'],panel=row['panel'],metre=row['metre'],geometry=row['geometry'],sourceMaterial=row['material'],repair=row['mismatch'],old8=row['tile8'],new8=spec[2],old16=row['tile16'],new16=spec[3]))
    lines[j]='{'+','.join(map(str,spec))+'},'
tiles.update(updates)
# Every non-target panel must retain exactly its previous art and scale.
for j,row in enumerate(audit):
    b=int(row['route'])&~1
    cur=list(map(int,lines[j].strip('{},').split(',')))
    for k,t in ((2,int(row['tile8'])),(3,int(row['tile16']))):
        if not t:continue
        assert (old[b,t]!=tiles[b,cur[k]])==bool(int(row['mismatch'])),(b,t,j)
        assert cur[k] not in (951,934,962)
assert sum(int(r['repair'])for r in changed)==110
for t in (766,768,922,951,934,962):assert tiles[4,t]==old[4,t]
seen=set()
for (i,t),s in tiles.items():
    if not t:continue
    if not (640<=t<963 and t+len(s)//32<=963):
        raise ValueError("Unexpected OBJ slot")
    for a in range(t,t+len(s)//32):
        if (i,a) in seen:
            raise ValueError("Overlapping sign tiles")
        seen.add((i,a))
out=Path('sign63')
header=header.replace('by qa63/art.py.', 'by qa63/art.py and qa64/shape/rebake.py.')
(out/'data.h').write_text(header+'static const Panel63 listPanel63[]={\n'+'\n'.join(lines)+'\n', newline='\n')
(out/'tiles.bin').write_bytes(b''.join(struct.pack('<BHH',b,t,len(v))+v for (b,t),v in tiles.items()))
with open('qa64/shape/changed.csv','w',newline='')as f:
    w=csv.DictWriter(f,list(changed[0]));w.writeheader();w.writerows(changed)
