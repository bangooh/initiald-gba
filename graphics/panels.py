"""R75 shared 16-byte panel dictionary. Verify each decoded row before writing."""
from collections import defaultdict
import struct

def check(ok, reason):
    if not ok:
        raise ValueError(reason)

def merge(sequences):
    # A tile can start at any halfword. Join matching row prefixes and
    # suffixes without creating cycles. No dictionary of tile offsets in ROM.
    groups=sorted(set(sequences))
    n=len(groups)
    starts=[True]*n
    ends=[None]*n
    head=list(range(n))
    tail=list(range(n))
    for k in range(len(groups[0])-1,0,-1):
        buckets=defaultdict(list)
        for i,b in enumerate(groups):
            if starts[i]:buckets[b[:k]].append(i)
        for i,b in enumerate(groups):
            if ends[i]:continue
            options=buckets.get(b[-k:])
            if not options:continue
            at=-1
            if i==tail[options[-1]]:
                if len(options)==1:continue
                at=-2
            j=options.pop(at)
            ends[i]=(j,k)
            starts[j]=False
            tail[head[i]]=tail[j]
            head[tail[j]]=head[i]
    index={}
    blob=[]
    for i,ishead in enumerate(starts):
        if not ishead:continue
        k=0
        while True:
            index[groups[i]]=len(blob)-k
            blob.extend(groups[i][k:])
            if not ends[i]:break
            i,k=ends[i]
    check(len(index)==n and all(tuple(blob[j:j+len(g)])==g for g,j in index.items()),
          'invalid navigation row merge')
    return index,blob

SOURCE={
    'uiArt':('build/title_v3/menu.bin',1,106592,20000),
    'modeArt19':('arcade/mode.bin',1,103680,9000),
    'makerArt20':('garage/brand/brands.bin',7,3016,0),
    'wordArt20':('garage/brand/names.bin',7,4536,0),
    'thumb20':('garage/brand/mini.bin',35,2304,0),
}

def panels(root):
    output = root/'build/panel31'
    output.mkdir(exist_ok=True,parents=True)
    raw={};head={};tail={}
    for key,(path,n,size,end) in SOURCE.items():
        raw[key]=p=(root/path).read_bytes()
        check(len(p)==size*n+end,key+' layout changed')
        head[key]=b''.join(p[j*size:(j+1)*size]+bytes(-size%16) for j in range(n))
        tail[key]=p[n*size:]
        if key=='uiArt':
            # panelBack31 only loads the header and rows 24..141. Keep the
            # complete last row of its four-strip burst and both weather icons.
            head[key]=p[160*480:184*480]+p[24*480:142*480]
    index,words=merge(struct.iter_unpack('<4I',b''.join(head.values())))
    check(max(index.values())<65536,'panel word offset too large')
    data=struct.pack('<%dI'%len(words),*words)
    (output/'panelWords31.bin').write_bytes(data)
    for key,(_,n,size,end) in SOURCE.items():
        packed=b''.join(struct.pack('<H',index[k]) for k in struct.iter_unpack('<4I',head[key]))+tail[key]
        target=output/(key+'.bin')
        target.write_bytes(packed)

        # Verify all consumed bytes, including full covered rows and alpha bits.
        stored=target.read_bytes()
        count=len(stored)-end
        stride=size+(-size%16)
        decoded=b''.join(data[4*k:4*k+16] for k, in struct.iter_unpack('<H',stored[:count]))
        restored=b''.join(decoded[j*stride:j*stride+size] for j in range(n))+stored[count:]
        if key=='uiArt':
            check(decoded[:11520]==raw[key][76800:88320],'menu header')
            check(decoded[11520:]==raw[key][11520:68160],'menu rows 24..141')
            check(stored[count:]==raw[key][106592:],'both menu weather icons')
        else:
            check(restored==raw[key],key+' reconstruction failed')
