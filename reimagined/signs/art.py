"""Convert surveyed material UVs to GBA 4bpp OBJ tiles."""
import struct,csv,collections,math
from pathlib import Path
import numpy as np
from PIL import Image
from .source import choose, sprite, pixels
Path("qa63/results").mkdir(parents=True,exist_ok=True)
Path("sign63").mkdir(exist_ok=True)
out=Path('sign63')
g=choose()
# Canonical colours for all views of a bank. Derived shades include neutral
# steel for the shaft/back and red and blue for regulatory plates.
pal=np.array([[0,0,0],[41,44,55],[84,91,99],[153,160,161],[215,214,205],[248,248,240],[175,43,29],[230,63,30],[238,140,56],[241,209,97],[23,49,102],[35,82,161],[91,137,192],[40,107,68],[129,76,36],[12,18,27]],dtype=int)
roundSigns={sprite(r) for rows in g.values() for r in rows if int(r['vertices'])>=10 and .83<r['width_m']/(r['top_m']-r['bottom_m'])<1.22}
def material(key):
 code,m,x0,y0,x1,y1,fx,fy,aspect=key
 tex=pixels(code,m)[y0:y1,x0:x1]
 assert tex.size
 tex=tex[::-1 if fy else 1,::-1 if fx else 1]
 tex=tex.copy()
 if not np.any(tex[:,:,3]>=96):tex[:,:,3]=255
 if aspect<0:tex[:,:,:3]=[153,160,161]
 return Image.fromarray(tex)
def tile(im,aspect,n,key):
 # Preserve the aspect rather than stretching wide signs vertically.
 w,h=(n,max(2,round(n/aspect))) if aspect>1 else (max(2,round(n*aspect)),n)
 rgb=np.array(im.resize((w,h),Image.Resampling.LANCZOS)).astype('i4')
 d=(rgb[:,:,None,:3]-pal[None,None,1:,:])
 ix=np.sum(d*d,axis=3).argmin(2)+1
 ix[rgb[:,:,3]<96]=0
 if key[:-1] in roundSigns:
    # Vertex rings surrounding circular plates cut off the atlas corners.
    u,v=np.ogrid[:h,:w]
    ix[((u+.5-h/2)/(h/2))**2+((v+.5-w/2)/(w/2))**2>1.02]=0
 a=np.zeros((n,n),'u1');a[(n-h)//2:(n-h)//2+h,(n-w)//2:(n-w)//2+w]=ix
 if not a.any():raise RuntimeError(key)
 return a
def compress(a):
 n=len(a);q=a.reshape(n//8,8,n//8,8).transpose(0,2,1,3).reshape(-1,8)
 return (q[:,::2]|(q[:,1::2]<<4)).tobytes()
def params(r):
 height=r['top_m']-r['bottom_m']
 w=r['width_m']*min(1,max(.40,abs(r['dot'])))
 aspect=min((.5,1.,2.,3.),key=lambda x:abs(math.log(x/(w/height))))
 return sprite(r)+(aspect if r['face']=='front' else -aspect,),round(64*height*max(1,aspect))
# Shared indices 1..15 shrink an OBJ about its centre. Each panel has
# independent top and bottom at road-relative heights in Q6.
records={}
def tile_record(bank,slot,contents):
    if (bank,slot) in records:
        raise ValueError("Repeated sign tile allocation")
    records[bank,slot]=contents


def akagi_silhouettes():
    """The R63 Akagi test layout shares two identical faces to free mini slots.

    Plate 766 is round, 768 is its secondary rectangle, and 922 is the
    diamond. The reduced silhouettes use the plate's modal nonzero ink.
    The GBA affine origin at the half size is displaced one pixel.
    """
    def indices(slot):
        values=np.frombuffer(records[4,slot],dtype='u1')
        return np.stack((values&15,values>>4),axis=1).reshape(8,8)

    def dominant(face):
        return np.bincount(face[face>0]).argmax()

    # The same atlas area appears twice in the opposite viewing direction.
    aliases={}
    for slot in (934,951):
        matches=[k for (b,k),v in records.items() if b==4 and k!=slot and v==records[4,slot]]
        if len(matches)!=1:
            raise ValueError("Missing duplicate Akagi plate")
        aliases[slot]=matches[0]

    # Fit the grey diamond to the 8-pixel cell with a stippled stripe
    # through its centre. Derive both inks from its original texture.
    face=indices(922)
    field=dominant(face)
    shade=face[face>0].min()
    y,x=np.mgrid[:8,:8]
    diamond=np.where(abs(y-3.5)+abs(x-3.5)<=4,field,0)
    diamond[(abs(y-3.5)<1)&(x%2==1)]=shade
    records[4,922]=compress(diamond.astype('u1'))
    round_ink=dominant(indices(766))
    flat_ink=dominant(indices(768))
    distance=(x-4.5)**2+(y-4.5)**2
    records[4,951]=compress(np.where(distance<=4,round_ink,0).astype('u1'))
    records[4,934]=compress(np.where((abs(x-4.5)<2)&(abs(y-4.5)<1),flat_ink,0).astype('u1'))
    records[4,962]=compress(np.where((x==4)&(y==4),round_ink,0).astype('u1'))
    return aliases


maps={};keys={};refs=[]
for i in range(0,16,2):
 by={k:v for k,v in g.items() if k[0]//2==i//2}
 if not by:continue
 kinds=set()
 for j in [i,i+1]:
    kinds.update(np.fromfile(f'build/world/obj{j}.dat',dtype='<u2,i2,u1,u1,i2')['f2'])
 assert not (kinds&{12,13})
 # Retire only the old flag and disjoint sign slots absent in both directions.
 slots=[(736,757),(931,963)]
 for kind,a,b in [(2,640,683),(4,704,715),(5,715,736)]:
    if kind not in kinds:slots.append((a,b))
 # Publicly unused strips in R62, except Shomaru, where posts use them.
 if i!=12:slots.extend([(765,773),(775,777),(918,926),(928,930)])
 available={a for lo,hi in slots for a in range(lo,hi)}
 assert len(available)==sum(hi-lo for lo,hi in slots)
 # 8x32 single and double width grey supports.
 for tileid in [736,740]:
    shade=np.zeros((32,8),'u1')
    shade[:,4]=4 if tileid==736 else 3
    if tileid==740:shade[:,3]=2
    tile_record(i,tileid,(shade[:,::2]|(shade[:,1::2]<<4)).tobytes())
    available-=set(range(tileid,tileid+4))
 # Four visible rows in the last half of a short distant post.
 short=np.zeros((8,8),dtype="u1")
 short[4:,4]=4
 tile_record(i,744,compress(short))
 available.remove(744)
 # Resolve frequent and wide panels at 16x16 in addition to their far view.
 count=collections.Counter()
 for k,l in by.items():
    for r in l:
        key,extent=params(r)
        count[key]+=extent+(5000 if k in [(4,295),(4,294),(4,293)] else 0)
 def allocate(n):
    for x in sorted(available):
        a=set(range(x,x+n))
        if a<=available:available.difference_update(a);return x
    return 0
 assert len(count)<=len(available),(i,len(count),len(available))
 big={}
 for key,score in count.most_common():
    if len(available)<len(count)+4:break
    hi=allocate(4)
    if not hi:break
    tile_record(i,hi,compress(tile(material(key),abs(key[-1]),16,key)))
    big[key]=hi
 for key in count:
    lo=allocate(1)
    assert lo
    tile_record(i,lo,compress(tile(material(key),abs(key[-1]),8,key)))
    keys[i,key]=(lo,big.get(key,0))
 print(i,len(count),len(big),len(available))
 for bank in [i,i+1]:
    q=(np.clip(np.rint(pal*(np.array([.72,.76,.84]) if bank%2 else 1)),0,255).astype('i4')>>3)
    tile_record(bank,0,(q[:,0]+(q[:,1]<<5)+(q[:,2]<<10)).astype('<u2').tobytes())
aliases=akagi_silhouettes()
(out/'tiles.bin').write_bytes(b''.join(struct.pack('<BHH',b,k,len(v))+v for (b,k),v in records.items()))
panels=[];stations=[]
for i in range(18):
 a=np.fromfile(f'build/world/obj{i}.dat',dtype='<u2,i2,u1,u1,i2')
 valid=np.flatnonzero(a['f2']==6)
 if not len(valid):continue
 base=int(valid.min());m=[0]*(int(valid.max())+1)
 for rec in valid:
    l=g[i,rec]; assert l and l[0]['metre']==a[rec]['f0']
    m[rec]=len(stations)
    side=round(np.mean([r['side_m'] for r in l])*256)
    stations.append((side,len(panels),len(l)))
    for r in l:
        key,extent=params(r)
        lo,hi=keys[i&~1,key]
        top,btm=round(r['top_m']*64),round(r['bottom_m']*64)
        panels.append((top,btm,aliases.get(lo,lo) if i in (4,5) else lo,hi,extent))
        refs.append([i,int(rec),r['metre'],side,r['material'],r['face'],*key[2:],top,btm,lo,hi,extent])
 maps[i]=m
assert len(stations)==len(g)==632
with open('qa63/results/boards.csv','w')as f:
 w=csv.writer(f);w.writerow('route record metre sideQ8 material face x0 y0 x1 y1 flipx flipy aspect topQ6 bottomQ6 tile8 tile16 spanQ6'.split());w.writerows(refs)
with (out/'data.h').open('w', newline='\n')as f:
 f.write('// Generated from supplied scene geometry and material UVs by qa63/art.py.\n')
 for i,m in maps.items():
    f.write(f'static const u16 boardIndex{i}[]={{\n')
    for j in range(0,len(m),32):f.write(','.join(map(str,m[j:j+32]))+',\n')
    f.write('};\n')
 f.write('static const u16 *const boardIndex63[18]={'+','.join(f'boardIndex{i}' if i in maps else '0'for i in range(18))+'};\n')
 for name,values in [('Station',stations),('Panel',panels)]:
    f.write(f'static const {name}63 list{name}63[]={{\n')
    for r in values:f.write('{'+','.join(map(str,r))+'},\n')
    f.write('};\n')
print('stations',len(stations),'panels',len(panels))
