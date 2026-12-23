"""Find a canopy UV centreline above the trunk. Merge bark triangles sharing
rounded vertices across batches. Branch-only components may have no such
centreline, so classify separately and flag inferred associates."""
from .source import *
E=W;R=list(csv.DictReader((E/'classified.csv').open()));O=[]
def parts(p,f):
 pts,ix=np.unique(np.round(p,2),axis=0,return_inverse=True)
 ii=ix.ravel()[f];graph=coo_matrix((np.ones(ii.size),(ii.ravel(),np.roll(ii,1,axis=1).ravel())),shape=(len(pts),)*2)
 _,L=connected_components(graph,directed=False)
 return L[ix.ravel()]
for c,whitelist in [('k_ez',[103,104,105]),('k_df',[160,161,162,163,164]),('k_df3',[160,161,188,189,190])]:
 rows=[r for r in R if r['scene']==c and r['category']=='bark']
 barkMat=int(rows[0]['mat']);chunks={int(r['chunk']) for r in rows}
 bark=collections.defaultdict(list);crowns=collections.defaultdict(list)
 for ch,j,m,v,f in batches(c):
    if ch not in chunks:continue
    if m==barkMat:bark[ch].append((j,v[:,1:4].copy(),f.copy()))
    if m in whitelist:
        vi=np.arange(len(v))
        crowns[ch].append(np.column_stack([v[vi,1:4],v[vi,7:9],np.full_like(vi,m),np.full_like(vi,j),vi]))
 touched={}
 for ch,bs in bark.items():
    pts=np.vstack([p for j,p,f in bs]);fs=[];o=0
    for j,p,f in bs:fs.append(f+o);o+=len(p)
    globalPart=parts(pts,np.vstack(fs));o=0
    for j,p,f in bs:
        localPart=parts(p,f)
        for k in set(localPart):
            g=np.unique(globalPart[o:o+len(p)][localPart==k]);assert len(g)==1
            touched[ch,j,k]=np.unique(pts[globalPart==g[0]],axis=0).astype(float)
        o+=len(p)
 for r in rows:
    ch=int(r['chunk']);j=int(r['batch']);p=int(r['part']);pv=touched[ch,j,p]
    base=pv[pv[:,1]<np.min(pv[:,1])+.06*np.ptp(pv[:,1])].mean(0)
    top=pv[pv[:,1]>np.max(pv[:,1])-.06*np.ptp(pv[:,1])].mean(0)
    b=dict(route=r['route'],record=r['record'],scene=c,bark=r['mat'],chunk=ch,barkBatch=j,barkPart=p,vertices=len(pv))
    if not crowns[ch]:
        O.append(dict(**b,canopy=-1,batch=-1,vertex=-1,u='',v='',method='no_crown',gapM='',secondMat=-1,secondGapM=''));continue
    q=np.vstack(crowns[ch])
    tt=(q[:,1]-base[1])/(top[1]-base[1])
    d1=np.linalg.norm(q[:,:3]-(base+(top-base)*tt[:,None]),axis=1)
    d1[(tt<.05)|(tt>1.75)|(abs(q[:,3]-.5)>.015)]=np.inf
    nearest=cKDTree(pv).query(q[:,:3])[0]
    if np.min(d1)<.95:
        dist=d1;method='stem_axis'
    else:
        dist=nearest;method='component_nearest'
    l=int(dist.argmin());m=int(q[l,5]);choices=np.where((q[:,5]!=m)&np.isfinite(dist))[0]
    runner=int(choices[np.argmin(dist[choices])])if len(choices)else -1
    O.append(dict(**b,canopy=m,batch=int(q[l,6]),vertex=int(q[l,7]),u=round(q[l,3],6),v=round(q[l,4],6),method=method,gapM=round(float(dist[l]),6),secondMat=int(q[runner,5])if runner>=0 else -1,secondGapM=round(float(dist[runner]),5)if runner>=0 else ''))
 y=[z for z in O if z['scene']==c]
 print(c,len(y),collections.Counter(z['canopy']for z in y),collections.Counter(z['method']for z in y))
assert len(O)==1042
save('crown.csv',O)
