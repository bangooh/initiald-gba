"""Pack deltas for both axles, retaining R24 OBJ addresses and palette indices."""
import struct,csv
from pathlib import Path
from bake import FRONT,REAR,HERE

def read_groups(tmp,car):
    groups=[]
    for axle,m in [('rear',REAR),('front',FRONT)]:
        b=(tmp/f'{car}-{axle}.raw').read_bytes()
        p=0
        while p<len(b):
            records=[]
            for i in range(m-1):
                n=b[p];p+=1
                dx=struct.unpack_from(f'<{n}H',b,p);p+=n*2
                vals=b[p:p+n];p+=n
                records.append(tuple(zip(dx,vals)))
            groups.append(records)
    assert len(groups)==53*18
    return groups

def merge(seqs):
    # An index can start anywhere. Join suffix/prefix matches in descending
    # overlap order. One incoming and outgoing edge, with no cyclic chains.
    from collections import defaultdict
    idx={}
    blob=bytearray()
    seqs=sorted(seqs)
    edges=[None]*len(seqs)
    seen=[False]*len(seqs)
    for n in range(len(seqs[0])-1,0,-1):
        prefixes=defaultdict(list)
        for i,b in enumerate(seqs):
            if not seen[i]:prefixes[b[:n]].append(i)
        for i,b in enumerate(seqs):
            if edges[i]:continue
            candidates=prefixes.get(b[-n:])
            if not candidates:continue
            for j in reversed(candidates):
                k=j
                while k!=i and edges[k]:k=edges[k][0]
                if k==i:continue
                candidates.remove(j)
                edges[i]=(j,n)
                seen[j]=True
                break
    for i,b in enumerate(seqs):
        if seen[i]:continue
        n=0
        while True:
            seq=seqs[i]
            idx[seq]=len(blob)-n
            blob.extend(seq[n:])
            if not edges[i]:break
            i,n=edges[i]
    assert len(idx)==len(seqs)
    assert all(blob[k:k+len(s)]==s for s,k in idx.items())
    return idx,blob

def code(allg,stock):
    groups={}
    blob=bytearray(4*2*53*18)
    for rear in (True,False):
        unique=set()
        for m,entries in enumerate(allg):
            for j,g in enumerate(entries):
                if (j<53)!=rear:continue
                row,h=divmod(j,53)
                base=stock[m,h,0 if rear else row-9]
                pixels=sorted({p for frame in g for p,c in frame})
                sequence=[{}]+[dict(frame) for frame in g]
                current=groups[m*53*18+j]=[]
                for p in pixels:
                    s=bytes(frame.get(p,base[p]) for frame in sequence)
                    current.append((p,s))
                    unique.add(s)
        idx,data=merge(unique)
        bias=len(blob)
        blob.extend(data)
        blob.extend(bytes(-len(blob)%4))
        shared={}
        for j,group in sorted(groups.items()):
            if not group:continue
            assert len(blob)//4<65536
            key=tuple(group)
            if key in shared:
                struct.pack_into('<I',blob,4*j,shared[key])
                continue
            shared[key]=(len(group)<<16)|(len(blob)//4)
            struct.pack_into('<I',blob,4*j,shared[key])
            for p,s in group:
                assert 0<=p<10240 and bias+idx[s]<1<<18
                blob.extend(struct.pack('<I',(p<<18)|(bias+idx[s])))
        groups.clear()
    return blob

def pack(tmp):
    allg=[read_groups(tmp,i) for i in range(2)]
    from check import verify,read_player
    stock=read_player(tmp,allg)
    bank=code(allg,stock)
    assert len(bank)<244000
    (HERE/'spin.bin').write_bytes(bank)
    with (HERE/'spin.csv').open('w') as file:
        writer=csv.writer(file)
        writer.writerow(['model','angle','axle','lock','count','pixels','max'])
        for car,groups in enumerate(allg):
            for i,g in enumerate(groups):
                row,pose=divmod(i,53)
                counts=list(map(len,g))
                writer.writerow([car,pose+166,'front' if row else 'rear',row-9 if row else '',len(g)+1,sum(counts),max(counts)])
    print('Spin graphics',len(bank),'bytes')
    verify(tmp,allg,stock)
