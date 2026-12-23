"""Match kind-5 boards and resolve the different winding of shared supports."""
from collections import Counter,defaultdict
from pathlib import Path
import numpy as np
from scipy.spatial import ConvexHull
from .source import batches, dimensions, groups, mats, routes, survey, write

dest=Path("qa69/original")
dest.mkdir(parents=True,exist_ok=True)
# Coordinates are the original atlas, including the model's vertical inversion.
solids={('k_ez',85),('n_sy',48),('s_vh',95)}
icons={
 ('k_ez',65):{(0,32):'turn_right',(0,0):'reverse_bend_right'},
 ('k_ez',67):{(0,32):'slippery',(32,32):'falling_rocks',(32,0):'parking'},
 ('s_nm',12):{(v,0):'glyph_'+g for v,g in zip([0,21,42,64,85,106],'急カーブ注意')},
 ('s_nm',53):{(0,32):'winding',(32,32):'turn_right',(0,0):'falling_rocks',(32,16):'backing'},
 ('s_vh',64):{(0,64):'winding',(64,64):'hairpin_left',(128,64):'turn_right',
              (192,65):'route_56',(0,0):'falling_rocks',(64,0):'slippery',
              (128,43):'rock_text',(194,2):'backing',(198,6):'backing'},
 ('s_uh',83):'winding',('s_uh',85):'narrows',('s_uh',94):'vertical_text',
 ('k_tu',48):'turn_right',('k_tu',50):'attention',('k_tu',51):'narrows',
 ('k_tu',53):'falling_rocks',('k_tu',55):'reverse_bend_right',('k_tu',56):'winding',('k_tu',57):'slippery'
}
def icon(r):
    k=r['code'],r['material']
    if k in solids:return 'structural'
    code=icons[k]
    return code if isinstance(code,str)else code[r['x0'],r['y0']]

def describe(code,mat,verts,gn,sight):
    gd=gn[::2]@sight
    xyz=verts[:,1:4].astype(float)
    # Normalized projected coordinates. Measuring along the plate plane, instead
    # of across the road, preserves the diameter of angled diamonds.
    if (code,mat) in solids:
        return dict(shape='solid',geoDot12=gd,uvfx=-1,angle=0,xyuv='')
    xz=xyz[:,::2]
    axis=np.linalg.svd(xz-xz.mean(0),full_matrices=False)[2][0]
    if axis@np.array([-sight[1],sight[0]])<0:axis=-axis
    xy=np.column_stack([xz@axis,-xyz[:,1]])
    xy=(xy-xy.min(0))/np.ptp(xy,axis=0)
    hull=ConvexHull(xy)
    shape='other'
    if len(hull.vertices)==4:
        if .47<hull.volume<.53:shape='diamond'
        elif hull.volume>.97:shape='rect'
    elif len(hull.vertices)==6 and .74<hull.volume<.76:shape='hexagon'
    uv=verts[:,7:9].astype(float)
    uv=(uv-uv.min(0))/np.maximum(np.ptp(uv,axis=0),1.e-9)
    uv[:,1]=1-uv[:,1]
    flip=int((uv[:,0]-.5)@(xy[:,0]-.5)<0)
    angle=round(np.rad2deg(np.arctan2((uv[:,0]-.5)@(xy[:,1]-.5),(uv[:,0]-.5)@(xy[:,0]-.5))))
    xyuv=' '.join('/'.join(f'{x:.4f}'for x in np.r_[xy[j],uv[j]])for j in hull.vertices)
    return dict(shape=shape,geoDot12=gd,uvfx=flip,angle=angle,xyuv=xyuv)

def scan():
    groups5=defaultdict(list)
    for ix in range(9):
        code=routes[ix*2]['scene'];components=[];tex={}
        if ix not in (2,3,8):
            tex=dimensions(code)
            for ch,bid,mat,V,tri in batches(code,mats[ix][3]):
                for idx,a,b,faces in groups(V[:,1:4],tri):
                    components.append((ch,bid,mat,idx,a,b,V,faces))
        for route in routes[ix*2:ix*2+2]:
            srcrows=list(survey(route,components,tex,5,describe))
            split={(r['record'],r['component_rank'])for r in srcrows if r['chart']}
            for r in srcrows:
                if r['chart'] or (r['record'],r['component_rank'])not in split:
                    groups5[r['route'],r['record']].append(r)
    assert len(groups5)==754
    return groups5

def visible(r):
    # The Route 56 hexagon has reversed winding, but consistent normals and text.
    # Where vertex normals are reliable, retain the 12m survey normal test.
    if r['code'] in ('k_ez','k_tu'):return r['geoDot12']>0
    return r['view12']=='front'

def choose(key,rs):
    base=next(q for q in rs if q['chosen'])
    nr=[q for q in rs if q['chunk']==base['chunk']]
    if base['shape']=='solid':
        return pack(base,'skip_structural'),[]
    if all(icon(q)=='backing'for q in nr):
        assert base['code']=='s_vh'
        i,j=key
        objs=np.fromfile(f'build/world/obj{i}.dat',dtype='<u2,i2,u1,u1,i2')
        a,b=objs[j-1],objs[j]
        assert a[2]==6 and all(a[g]==b[g]for g in [0,1,3,4])
        return pack(base,'skip_duplicate_kind6'),[]
    # Some stations have a second plate at the same metre and lateral offset
    # on the opposite side of the support. Prefer the visible non-grey UV chart.
    art=[q for q in nr if icon(q)!='backing']
    top=max(q['top_m']for q in art)
    primary=[q for q in art if q['top_m']>=top-.1]
    other=[q for q in art if q['top_m']<top-.1]
    best=min(primary,key=lambda r:(not visible(r),r['component_rank']))
    return pack(best),[pack(r)for r in other]

def pack(q,action=None):
    front=visible(q)
    if action is None:action='panel' if front else 'grey_back'
    rotation=0
    if q['shape']=='diamond':rotation=45 if q['code']in ('k_ez','k_tu')else -45
    flip=q['uvfx']if action=='panel'else 0
    shown=icon(q)if action=='panel'else action
    if flip:shown={'turn_right':'turn_left','reverse_bend_right':'reverse_bend_left','hairpin_left':'hairpin_right'}.get(shown,shown+'_mirrored')
    return dict(**q,action=action,art=icon(q),shown=shown,rotate_cw=rotation,mirror_after=flip,height_m=q['top_m']-q['bottom_m'])

def main():
    byrec=scan()
    mapped=[];extras=[]
    for key,rs in sorted(byrec.items()):
        a,b=choose(key,rs)
        mapped.append(a);extras+=b
    write(dest,'source5.csv',[r for rs in byrec.values()for r in rs])
    write(dest,'mapping.csv',mapped)
    write(dest,'extra.csv',extras)
    cnt=Counter((r['code'],r['material'],r['shape'],r['action'],r['shown'])for r in mapped)
    write(dest,'mat5.csv',[dict(code=k[0],material=k[1],shape=k[2],action=k[3],shown=k[4],n=v)for k,v in sorted(cnt.items())])
    print('records',len(mapped),Counter(q['action']for q in mapped))
    print('primary shapes',Counter(q['shape']for q in mapped))
    print('extras',len(extras),Counter(q['art']for q in extras))
    print('displayed',Counter(q['shown']for q in mapped))
    assert Counter(q['shape']for q in mapped)==dict(solid=123,diamond=561,hexagon=8,rect=62)
    assert sum(q['action']=='skip_duplicate_kind6'for q in mapped)==12
if __name__=='__main__':main()
