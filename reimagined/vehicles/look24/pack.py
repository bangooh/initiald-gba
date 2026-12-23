"""Encode the changed preview pixels and verify every serialized overlay."""
from pathlib import Path
import struct,csv
import numpy as np

def diff(before,after):
    data=bytearray()
    for y in np.flatnonzero(np.any(before!=after,axis=1)):
        use=np.flatnonzero(before[y]!=after[y])
        for run in np.split(use,np.flatnonzero(np.diff(use)>1)+1):
            data.extend(bytes((y,run[0],len(run))))
            data.extend(after[y,run].tobytes())
    data.append(255)
    return bytes(data)

def slot_id(slot):
    return slot if slot<8 else slot-1

def index(slot,value):
    assert 0<=slot<10 and 1<=value<=7
    return slot*7+value-1

def pack(root,dest,COUNTS):
    # 70 direct part offsets and a word offset to the correction directory.
    table=np.zeros((35,71),'<u4')
    data=bytearray(table.nbytes)
    seen={}
    report=[]
    def store(p):
        if len(p)==1:return 0
        if p not in seen:
            seen[p]=len(data)
            data.extend(p)
        return seen[p]
    def overlay(frame,k):
        if not k:return
        k=int(k)
        while data[k]!=255:
            y,x,n=data[k:k+3]
            assert y<80 and 0<n<=144-x
            frame[y,x:x+n]=np.frombuffer(data,'u1',n,k+3)
            k+=n+3
    for i in range(35):
        singles=np.load(root/f'car{i}.npz')
        courses=np.load(root/f'course{i}.npz')
        anchor=singles['stack'][0]
        assert np.array_equal(anchor,courses['stack'][0])
        for pair,variant in zip(singles['parts'].tolist(),singles['stack'][1:]):
            s,v=pair
            k=index(slot_id(s),v)
            code=diff(anchor,variant)
            table[i,k]=store(code)
            actual=anchor.copy()
            overlay(actual,table[i,k])
            assert np.array_equal(actual,variant)
            report.append((i,s,v,int((actual!=anchor).sum()),len(code)-1))
        exact={}
        for j,(key,variant) in enumerate(zip(courses['parts'].tolist(),courses['stack'][1:])):
            stage=j>=COUNTS[i]
            actual=anchor.copy()
            for slot,v in enumerate(key):
                if v:overlay(actual,table[i,index(slot,v)])
            # Apply a residual for this complete combination. This preserves
            # fender-to-wheel occlusion and the source's alternate slot rules.
            correction=diff(actual,variant)
            token=sum(v<<(s*3) for s,v in enumerate(key))
            pos=store(correction)
            if pos:
                assert token and exact.get(token,pos)==pos
                exact[token]=pos
            overlay(actual,pos)
            assert np.array_equal(actual,variant)
            report.append((i,12 if stage else 11,j+1-COUNTS[i] if stage else j+1,int((actual!=anchor).sum()),len(correction)-1))
        if exact:
            data.extend(bytes(-len(data)%4))
            table[i,70]=len(data)//4
            for token,off in exact.items():data.extend(struct.pack('<II',token,off))
            data.extend(bytes(8))
    data[:table.nbytes]=table.tobytes()
    data.extend(bytes(-len(data)%4))
    assert len(data)<550*1024,len(data)
    (dest/'look.bin').write_bytes(data)
    with (dest/'look.csv').open('w',newline='') as f:
        w=csv.writer(f)
        w.writerow(['model','slot','value','pixels','overlay_payload'])
        w.writerows(report)
    print(len(report),'fixtures,',len(seen),'distinct overlays,',len(data),'bytes')
