from .source import *
types=['tree','half','bank','bark','surface']
labels={
'k_ez':([104,105,107,108,109],[],[],[110],[]),
's_nm':([97,98,101,102],[],[38],[],[]),
'h_hd':([57,58,59,60,61,62],[11,12],[56],[],[117,119]),
'k_df':(list(range(160,168)),[22,23],[24,25],[168],[]),
's_vh':([103],[],[86,104,105,107,108],[],[85]),
's_uh':([68,69,70,142,143,144,145],[33,34],[32,59],[],[161]),
'n_sy':([107,108,109,110,111,112],[103],[104],[],[52,53,84,89,90,101]),
'k_tu':([72,73,74,75,76],[135,136],[115,134,137],[],[]),
'k_df3':([160,161,162,163,164,188,189,190],[22,23],[24,25],[165],[168])}
nonTree={
 ('h_hd',117):'vine fence',('h_hd',119):'opaque terrain',
 ('s_vh',85):'repeating wire barrier',('s_uh',161):'opaque leaf-covered ground',
 ('n_sy',52):'vine fence',('n_sy',53):'flat metal or wall',
 ('n_sy',84):'brown surface',('n_sy',89):'window panel',
 ('n_sy',90):'chain-link fence',('n_sy',101):'building facade',
 ('k_df3',168):'picket fence'}
pairs={('h_hd',11):12,('h_hd',12):11,('s_uh',33):34,('s_uh',34):33}
for c in ('k_df','k_df3'):pairs[c,22]=23;pairs[c,23]=22
def category(r):
 c=r['scene'];m=int(r['mat'])
 cat=[name for name,group in zip(types,labels[c]) if m in group]
 assert len(cat)==1
 return cat[0]
rows=[];M=list(csv.DictReader((W/'bindings.csv').open()));R=list(csv.DictReader((W/'records.csv').open()))
for r,b in zip(R,M):
 assert (r['route'],r['rec'])==(b['route'],b['record'])
 m=int(r['mat']);c=r['scene']
 if m==-1:continue
 kind=category(r);p=pairs.get((c,m),m)
 reason=nonTree.get((c,m),'')
 method={'tree':'tree UV','half':('pair with '+str(p)if m!=p else 'mirrored U pair'),'bank':'foliage strip','bark':'compose with canopy','surface':'suppress tree'}[kind]
 rows.append(dict(route=int(r['route']),record=int(r['rec']),scene=c,mat=m,category=kind,method=method,description=reason,previousKind=r['k'],width=32 if int(r['k'])==1 else 64,src=r['src'],owner=r['owner'],chunk=r['chunk'],batch=r['batch'],part=r['part'],srcX=r['srcX'],srcY=r['srcY'],srcZ=r['srcZ'],uv=r['uv'],sourceFlip=b['sourceFlip'],heightDM=r['h'],sourceH=r['physH'],sourceW=r['physW'],alpha=r['alpha']))
assert len(rows)==16993
save('classified.csv',rows)
save('surfaces.csv',[r for r in rows if r['category']=='surface'])
stats=[];byclass=[]
for c in codes:
 items=[r for r in rows if r['scene']==c]
 cnt=collections.Counter(r['category']for r in items)
 byclass.append(dict(scene=c,active=len(items),**{k:cnt[k]for k in types}))
 for m in sorted(set(r['mat']for r in items)):
    group=[r for r in items if r['mat']==m];r=group[0]
    stats.append(dict(scene=c,material=m,category=r['category'],description=r['description'],method=r['method'],active=len(group),width32=sum(q['width']==32 for q in group),width64=sum(q['width']==64 for q in group),sourceTransparency=r['alpha']))
save('by_material.csv',stats);save('by_scene.csv',byclass)
print('All',collections.Counter(r['category']for r in rows))
