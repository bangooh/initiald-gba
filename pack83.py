"""Pack verified inputs for the two camera-specific 35-car sets.

Run on the disposable link tree only. Every replacement carries a new hash,
and duplicate banks must match before they are removed.
"""
from pathlib import Path
from hashlib import sha256
import re
import json
import struct
import rom

# W4. The baked anchor for Myogi's 8x8 unflipped shrub samples the
# column to the left of its only bottom texel. Day and night both use x=4.
# Apply the metadata correction to a newly staged header only.
def align_shrub4(work):
    header=work/'build/tree58.h'
    src=header.read_bytes()
    if sha256(src).hexdigest()!='9cba926fdb9771793c772d5b4e7a63ea5647a84c99d2284103a51f3646c04d23':
        raise ValueError("W4 build expects the verified W3 tree table")
    lines=src.splitlines(keepends=True)
    base=next(i for i,line in enumerate(lines) if line.startswith(b'static const signed char root70['))
    i=base+1+2*(171-170)
    values=lines[i].split(b',')
    assert values[16:18]==[b'-1',b'-1']
    values[16]=b'0'
    lines[i]=b','.join(values)
    temp=header.with_suffix('.w4.tmp')
    with temp.open('xb') as f:f.write(b''.join(lines))
    temp.replace(header)


def lz(src):
    # GBA BIOS SWI 11, four-byte aligned start and padded output.
    src=bytes(src)
    assert 0<len(src)<1<<24
    p=0
    a=bytearray([16])+len(src).to_bytes(3,'little')
    while p<len(src):
        j=len(a);a.append(0)
        for b in range(7,-1,-1):
            if p==len(src):break
            q=-1
            for n in range(3,min(19,len(src)-p+1)):
                x=src.rfind(src[p:p+n],max(0,p-4096),p+n-1)
                if x<0:break
                q=x;k=n
            if q<0:a.append(src[p]);p+=1
            else:
                a[j]|=1<<b
                a.extend(((k-3)<<12|(p-q-1)).to_bytes(2,'big'))
                p+=k
    a.extend(bytes(-len(a)%4))
    assert unlz(a,0)==src
    return bytes(a)

def unlz(data,index):
    assert index%4==0 and data[index]==16
    n=int.from_bytes(data[index+1:index+4],'little')
    i=index+4
    out=bytearray()
    while len(out)<n:
        flags=data[i];i+=1
        for bit in range(7,-1,-1):
            if flags&(1<<bit):
                ct=data[i]>>4;distance=(data[i]&15)*256+data[i+1]+1;i+=2
                assert distance<=len(out)
                for _ in range(ct+3):out.append(out[-distance])
            else:out.append(data[i]);i+=1
            if len(out)>=n:break
    assert len(out)==n
    return out

def enc(bufs):
    data=bytearray(4*len(bufs))
    for i,body in enumerate(bufs):
        assert len(body)<=0x2000
        struct.pack_into('<I',data,4*i,len(data))
        data.extend(lz(body))
    return bytes(data)
def dec(data,idx):
    return unlz(data,struct.unpack_from('<I',data,4*idx)[0])

PAL=36+181*512
def preview(src):
    start=PAL+35*80*8
    rows=list(struct.iter_unpack('<IBBxx',src[PAL:start]))
    chunks=[]
    compact=bytearray(src[:PAL])
    for i in range(35):
        buf=bytearray()
        for pos,lo,hi in rows[80*i:80*i+80]:
            assert 0<=lo<=hi<=144
            compact.extend(struct.pack('<HBB',len(buf),lo,hi))
            buf+=src[start+pos:start+pos+hi-lo]
        chunks.append(buf)
    return compact+enc(chunks)
def unpreview(buf):
    start=PAL+35*80*4
    pixels=bytearray()
    rows=bytearray(buf[:PAL])
    for i in range(35):
        pix=dec(buf[start:],i)
        for j in range(80):
            offset,lo,hi=struct.unpack_from('<HBB',buf,PAL+4*(i*80+j))
            rows.extend(struct.pack('<IBBxx',len(pixels),lo,hi))
            pixels.extend(pix[offset:offset+hi-lo])
    return rows+pixels

def menu_blobs(work):
    repl={}
    for row in rom.manifest('r75.csv'):
        key=row['symbol']
        if key not in ('faces19','preview20'):continue
        assert int(row['offset'])==0
        original=(work/row['path']).read_bytes()
        assert rom.sha(original)==row['sha256']
        filename='build/menu7_'+key+'.bin'
        p=work/filename
        if p.exists():raw=p.read_bytes()
        elif key=='faces19':raw=enc([original[i:i+6400]for i in range(0,len(original),6400)])
        else:raw=preview(original)
        if key=='faces19':
            assert len(original)==31*6400
            decoded=b''.join(dec(raw,i) for i in range(31))
        else:decoded=unpreview(raw)
        assert decoded==original
        if not p.exists():p.write_bytes(raw)
        repl[key]=dict(row,path=filename,sha256=rom.sha(raw),size=str(len(raw)))
        print(key,len(original),len(raw),len(original)-len(raw))
    assert len(repl)==2
    return repl
def once(t,x,y):
    assert t.count(x)==1,x
    return t.replace(x,y)

def nums(t):return list(map(int,re.findall(r'-?\d+',t)))
def array(t,s):
    m=re.search(r'^static const [^\n]+\b'+s+r'\[[^\n]*?=\s*\{(.*?)\};',t,re.M|re.S)
    assert m,s
    return m
def rows(xs,n):
    return '\n'+''.join('  '+','.join(map(str,xs[i:i+n]))+',\n' for i in range(0,len(xs),n))
def credits(t):
    raw=bytes(nums(array(t,'rollTiles25')[1]))
    pal=[0,1,31,37]
    exp=[bytes(pal[(i>>k)&3] for k in (0,2,4,6)) for i in range(256)]
    chips=[];regular=[];ids=[]
    assert len(raw)==1597*64
    for i in range(1597):
        tile=raw[64*i:64*i+64]
        if i and set(tile)<=set(pal):
            ids.append(len(chips)|32768)
            chip=bytes(exp.index(tile[k:k+4]) for k in range(0,64,4))
            assert tile==b''.join(exp[v] for v in chip)
            chips.append(chip)
        else:
            ids.append(len(regular)); regular.append(tile)
    assert ids[0]==0 and all(ids[1:]) and len(chips)==1181
    for key in ('staffMap25','photoMap25'):
        match=array(t,key)
        orig=nums(match[1]);now=[ids[i] for i in orig]
        for i,j in zip(orig,now):
            rec=b''.join(exp[x] for x in chips[j&32767]) if j&32768 else regular[j]
            assert rec==raw[i*64:i*64+64]
        t=once(t,match[1],rows(now,24))
    out=('\nstatic const unsigned int rollExpand7[256]={'+rows([int.from_bytes(v,'little') for v in exp],12)+'};\n')
    for name,buf,n in [('roll2bits7',chips,16),('rollTiles25',regular,64)]:
        out+=f'static const unsigned char {name}[][{n}] __attribute__((aligned(4)))={{\n'
        out+=''.join('  {'+','.join(map(str,x))+'},\n' for x in buf)+'};\n'
    return once(t,array(t,'rollTiles25')[0],out)
def uniq(t,pairs):
    for gone,keep in pairs:
        m=array(t,gone)
        assert nums(m[1])==nums(array(t,keep)[1])
        t=once(t,m[0],'')
        t=once(t,gone,keep)
    return t
def clear(t):
    idx=nums(array(t,'clearOffset46')[1]); seq=nums(array(t,'clearRuns46')[1])
    assert len(idx)==1855
    new=[];offsets=[];known={}
    for i,j in zip(idx,idx[1:]+[len(seq)]):
        a=tuple(seq[i:j])
        assert a[-1]==0 and 0 not in a[:-1]
        if a not in known:
            known[a]=len(new);new.extend(a)
        at=known[a];offsets.append(at)
        assert at<65536 and tuple(new[at:at+len(a)])==a
    for name,values in [('clearOffset46',offsets),('clearRuns46',new)]:
        t=once(t,array(t,name)[1],rows(values,16))
    return t
def pack(work):
    repl=menu_blobs(work)
    inputs={r['path']:r['sha256'] for r in rom.manifest('inputs.csv')}
    for path,fn in [('rival/line18.h',lambda t:uniq(t,[('rival'+s+str(i+10),'rival'+s+str(i)) for i in (6,7) for s in ('Speed','Line')])),
                    ('arcade/pace.h',lambda t:uniq(t,[('paceCuts19','paceCuts15')])),
                    ('share46/clear46.h',clear),('credits25/data25.h',credits)]:
        raw=(work/path).read_bytes()
        assert rom.sha(raw)==inputs[path]
        (work/path).write_text(fn(raw.decode('ascii')))
    man=rom.manifest('r75.csv')
    new=[repl.get(x['symbol'],x) for x in man]
    return new

def _array(t,key):
    return list(map(int,re.findall(r'\d+',t.split(key+'[]={')[1].split('}')[0])))

def _harray(k,items):
    return ('static const u16 '+k+'[]={\n'+''.join(','.join(map(str,items[i:i+20]))+',\n' for i in range(0,len(items),20))+'};\n')

def _merge_clear(work,tolerance=14):
    # All cells marked here are cleared BEFORE applying the body renderer.
    # Non-empty cells are then written in full by the normal 16-byte commands.
    # Collapse near-identical clear stencils by their union, never intersection.
    path=work/'share46/clear46.h'
    h=path.read_text()
    offsets=_array(h,'clearOffset46')
    seq=_array(h,'clearRuns46')
    source=[]
    for j in offsets:
        bits=0
        while seq[j]:
            n=seq[j]>>10;pos=seq[j]&1023
            assert n>0 and pos+n<=640
            bits|=((1<<n)-1)<<pos;j+=1
        source.append(bits)
    bins=[]; index={}
    for s in sorted(set(source),key=lambda x:(-x.bit_count(),x)):
        n=s.bit_count()
        cost,i,c=min([((s|x).bit_count()-x.bit_count(),i,s|x) for i,x in enumerate(bins)
            if (s|x).bit_count()-n<=tolerance]or[(9999,0,0)])
        if cost<=tolerance:bins[i]=c
        else:i=len(bins);bins.append(s)
        index[s]=i
    seq2=[]; starts=[]
    for s in bins:
        starts.append(len(seq2))
        while s:
            k=(s&-s).bit_length()-1
            v=s>>k;cnt=min(63,(v^(v+1)).bit_length()-1)
            seq2.append(cnt*1024+k)
            s^=((1<<cnt)-1)<<k
        seq2.append(0)
    off=[starts[index[a]] for a in source]
    assert len(off)==1855 and max(off)<65536
    for j,s in zip(off,source):
        bits=0
        while seq2[j]:
            n=seq2[j]>>10;pos=seq2[j]&1023
            bits|=((1<<n)-1)<<pos;j+=1
        assert (bits&s)==s and (bits^s).bit_count()<=tolerance
    path.write_text(_harray('clearOffset46',off)+_harray('clearRuns46',seq2))
    return 2*(len(seq)-len(seq2))

def _verify_body(work,stream,words,peer):
    assert len(words)==len(peer)==263168
    assert words[132096:]==peer[132096:]
    h=(work/'build/p23/player23.h').read_text()
    offs=list(map(int,re.findall('[0-9]+',h.split('playerPose20[35][53]={')[1].split('};')[0])))+[len(stream)//2]
    assert len(offs)==1856
    for start,end in zip(offs,offs[1:]):
        pos=2*start
        def half():
            nonlocal pos
            x=struct.unpack_from('<H',stream,pos)[0];pos+=2;return x
        lo=pos+2*half()
        def byte():
            nonlocal lo
            x=stream[lo];lo+=1;return x
        while True:
            h=half()
            if h==0:break
            wide=h>>15
            for _ in range((h>>10)&31):
                tok=half() if wide else byte();tag=(tok>>1)+(128 if wide else 0);wide=tok&1
                if tag>=128 or tag<96:continue
                if tag==104:
                    assert half()<16512 and half()<16512
                else:
                    if tag<104:assert half()<16512
                    for j in range(2 if tag<104 else 4):
                        half() if tag&(1<<j) else byte()
        assert pos<=lo<=end*2

def _verify_lamps(lamp,peer,ink):
    def reader(pos):return struct.unpack_from('<I',lamp,pos*4)[0]
    table=39806
    for c,shift in enumerate((14,20,26)):
        for j in range(2764):
            v=reader(table+j)
            assert (v&16383)|(ink[v>>shift&63]<<24)==struct.unpack_from('<I',peer,4*(c*2764+j))[0]
    cap=0
    for i in range(35*53):
        p=reader(i//53)+struct.unpack_from('<H',lamp,35*4+i*2)[0];n=offset=0
        while lamp[p]:
            k=lamp[p];p+=1;extra=0
            if k>=201:
                x=lamp[p];p+=1
                if k>=247:k=937+(k-247)*256+x;extra=lamp[p];p+=1
                else:k=201+(k-201)*16+(x>>4);extra=x&15
            elif k>=181:extra=lamp[p];p+=1
            assert k<2764
            op=reader(table+k)
            assert (op&16383)+extra<=16383
            op+=extra
            count=((op>>12)&3)+1
            offset+=(op&4095)+count-1
            assert offset<10240
            n+=count
        cap=max(cap,n)
    assert cap<=192
    return cap

def packspace(work, rows):
    assert __debug__
    work=Path(work)
    table={r['symbol']:r for r in rows}
    out=work/'build'/'small9'
    out.mkdir(exist_ok=True)
    saved={};repl={}
    def raw(key):
        r=table[key];a=int(r['offset']);n=int(r['size'])
        with (work/r['path']).open('rb') as f:f.seek(a);buf=f.read(n)
        assert len(buf)==n and sha256(buf).hexdigest()==r['sha256'],key
        return buf
    def put(key,blob):
        saved[key]=int(table[key]['size'])-len(blob)
        if blob:
            f=out/(key+'.bin');f.write_bytes(blob)
            repl[key]=dict(table[key],size=str(len(blob)),offset='0',path=str(f.relative_to(work)),sha256=sha256(blob).hexdigest())
        else:repl[key]=None
    # Player and rival direct strips have different colours; tuple references
    # (the final 128 KiB) are byte-identical. The literal replaces one add.
    words=raw('playerWords20');peer=raw('rivalWords46')
    _verify_body(work,raw('playerArt20'),words,peer)
    put('rivalWords46',peer[:132096])
    # Preserve static body, light and steer data. Use one 64-entry peer paint map.
    ink=bytes(16*(k-5) if 8<=k<=15 else {29:176,30:192,39:208}.get(k,k) for k in range(64))
    turn=raw('turnArt22');lamp=raw('truenoArt')
    for name,source in [('rivalTurn46',turn[34*4:]),('rivalTrueno46',lamp[43021*4:])]:
        target=raw(name)
        for i,(a,b) in enumerate(zip(source,target,strict=False)):
            assert b==(ink[a] if i%4<2 else a),(name,i,a,b)
        put(name,b'')
    cap=_verify_lamps(lamp,raw('rivalLamps46'),ink)
    put('rivalLamps46',b'');put('lightRuns48',b'')
    saved['clearRuns46']=_merge_clear(work)
    # Signal animation tiles and two time-attack result strips.
    # The per-frame copy still writes every tile in VRAM; only source indexing changes.
    pages=raw('taArt')
    assert len(pages)==76312
    strip=pages[24+26*2048:]
    pool={}; index=[]
    for j in range(24,24+26*2048,32):
        k=pages[j:j+32]
        index.append(pool.setdefault(k,len(pool)))
    tiles=b''.join(pool)
    assert b''.join(tiles[k*32:k*32+32] for k in index)==pages[24:24+26*2048]
    payload=pages[:24]+struct.pack('<1664H',*index)+tiles
    assert len(payload)%4==0
    section=len(payload)
    assert section==9516*2  # halfword offset in title_v3/ta_pages.h
    put('taArt',payload+strip)
    result=[repl.get(r['symbol'],r) for r in rows if repl.get(r['symbol'],r)]
    report=dict(bytes_saved=saved,total=sum(saved.values()),max_lamp_pixels=cap,reference_poses=1855)
    print('Packed sections',report,flush=True)
    (out/'packing.json').write_text(json.dumps(report,indent=2))
    return result
