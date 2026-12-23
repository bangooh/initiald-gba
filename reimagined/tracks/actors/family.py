"""Bake one genuine 64x64 RGBA canonical card per local material family."""
from .source import *
from .map import axis,measure
from ..roots import card
E=W;A=E/'art';A.mkdir(exist_ok=True,parents=True)
def read(p):
 with p.open()as f:return list(csv.DictReader(f))
R=read(W/'records.csv');M=read(W/'bindings.csv')
C={(r['route'],r['record']):r for r in read(E/'classified.csv')}
B={(r['route'],r['record']):r for r in read(E/'crown.csv')}
pair={('h_hd',11):12,('s_uh',33):34,('k_df',22):23,('k_df3',22):23}
alias={(c,r):l for (c,l),r in pair.items()}
g=[axis(r)for r in routes]
def directions(c,items):
 # Read the source TSP mirror mode and evaluate the actual selected triangle.
 # A bark object uses the crown's vertex fan for its orientation.
 groups=collections.defaultdict(list)
 for r,m,cat,reason in items:
    key=(r['route'],r['rec'])
    if m<0:continue
    if key in B:
        z=B[key];ch,j=int(z['chunk']),int(z['batch'])
    else:ch,j=int(r['chunk']),int(r['batch'])
    groups[ch,j].append(r)
 a=raw(c,'banks/'+c[2:]+'_pol.idasmesh');o=16
 for ch in range(struct.unpack_from('<I',a,12)[0]):
    count=struct.unpack_from('<I',a,o+12)[0];o+=112
    for j in range(count):
        z=struct.unpack_from('<28I',a,o);o+=112
        nv,ni,bs=z[1:4];tsp=z[6]
        if (ch,j)in groups:
            v=np.frombuffer(a,'<f4',11*nv,o).reshape(-1,11)
            f=np.frombuffer(a,'<u4',ni,o+44*nv).reshape(-1,3)
            mirror=bool(tsp&(1<<18)) and not bool(tsp&(1<<16))
            for r in groups.pop((ch,j)):
                key=(r['route'],r['rec'])
                if key in B:
                    vertex=int(B[key]['vertex']);ids=np.flatnonzero((f==vertex).any(1))
                    u=r.copy();measure(v,f[ids],ids,u,g)
                    if 'flipUV'in u:r['dir']=int(u['flipUV']);r['tri']=int(u['tri'])
                if r['tri']<0:continue
                mid=v[f[r['tri']],7].mean()
                r['dir']^=int(mid<0)^int(mirror and bool(int(np.floor(mid))&1))
        o+=44*nv+4*ni+bs
 assert not groups
data=[];report=[]
for n,c in enumerate(codes):
 items=[];mat={}
 for r,b in zip(R,M):
    if r['scene']!=c:continue
    key=(r['route'],r['rec']);m=int(r['mat'])
    r['dir']=max(0,int(b['sourceFlip']));r['tri']=int(b['triangle'])
    if m<0:cat=why='no_draw'
    else:cat=why=C[key]['category']
    if cat=='surface':m=-2
    if cat=='bark':m=int(B[key]['canopy']);why=B[key]['method']
    m=alias.get((c,m),m)
    if m>=0:mat[m]='tree'if cat=='bark'else cat
    else:r['dir']=0
    items.append((r,m,cat,why))
 directions(c,items)
 t=tex(c);ids={m:i for i,m in enumerate(sorted(mat))}
 assert len(ids)<=13
 for m,i in ids.items():
    image = card(c, m, t)
    (A/f'{2*n}_{i}.rgba').write_bytes(image.tobytes())
    report.append(dict(bank=2*n,scene=c,family=i,material=m))
 for r,m,cat,why in items:data.append(dict(route=r['route'],record=r['rec'],family=ids.get(m,m),flip=r['dir'],reason=why))
 print(c,ids,flush=True)
assert len(data)==17641 and len(report)==75 and all(q['flip']in(0,1)for q in data)
assert sum(q['family']>=0 and int(r['flip'])!=q['flip'] for r,q in zip(R,data))==7186
save('family.csv',data);save('families.csv',report)
print(collections.Counter(r['reason']for r in data))
