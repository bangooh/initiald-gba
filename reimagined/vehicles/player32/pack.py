"""Per-pose lossless 16-pixel strip coding, followed by a byte-exact reconstruction.
Executed in place of Pack.player in pack23/pack.py. No third party modules.
"""
from collections import Counter
import re,struct,sys,array

DIRECT=144
MID=96*256
SHORT=64
EXPANDED=8192
PALETTE=(0,1,8,9,10,11,12,18)

def half(n):
    return struct.pack('<H',n)

def quarters(s):
    return s[:4],s[4:8],s[8:12],s[12:16]
def player(p):
    pixels=p.take('playerWords20')
    original=p.take('playerArt20')
    src=array.array('H')
    src.frombytes(original)
    if sys.byteorder!='little':src.byteswap()
    text=(p.root/'build/player20.h').read_text()
    banks,*rows=[list(map(int,row.split(','))) for row in re.findall(r'\{([0-9,]+)\}',text)]
    assert len(banks)==len(rows)==35 and all(len(r)==53 for r in rows)
    def runs(b,pos):
        while src[pos+1]:
            offset,n=src[pos:pos+2]
            assert offset%16==0 and 0<=offset and offset+16*n<=10240
            data=[]
            for key in src[pos+2:pos+2+n]:
                x=b*4+16*key
                block=pixels[x:x+16]
                assert len(block)==16
                data.append(block)
            yield offset,data
            pos+=2+n
    # Choose the 144 most frequent 16-byte strips without per-model duplicates.
    # Middle dictionary is ranked by bytes avoided including literal lane flags.
    stats=Counter()
    for b,row in zip(banks,rows):
        for pos in row:
            for _,data in runs(b,pos):stats.update(data)
    pool=list(stats)
    direct=[k for k,n in stats.most_common(DIRECT)]
    fixed=set(direct)
    hot=set(direct)
    for _ in range(3):
        votes=Counter()
        for block,n in stats.items():
            if block in hot:continue
            for lane in quarters(block):votes[lane]+=n
        cheap={q for q,n in votes.most_common(256)}
        def saved(block):
            # Cost of one explicit occurrence minus two bytes of reference.
            return stats[block]*(7-sum(q in cheap for q in quarters(block)))
        medium=sorted((k for k in pool if k not in fixed),key=saved,reverse=True)[:MID]
        hot=fixed.union(medium)
    assert len(medium)==MID

    # Keep a 16-byte prefix of frequently used strips, with two 8-byte
    # views per strip available for free. Uniform fills have their own codes.
    colors={bytes([v])*16:i for i,v in enumerate(PALETTE)}
    ranked=[k for k in pool if k in hot and k not in colors]
    ranked.sort(key=stats.get,reverse=True)
    refs={k:i for i,k in enumerate(ranked[:SHORT+MID])}
    quad={q:i for i,(q,_) in enumerate(votes.most_common(256))}
    def ids(block):
        return [quad.setdefault(q,len(quad)) for q in quarters(block)]
    data=bytearray()
    halves={}
    for block,key in refs.items():
        if key<SHORT+EXPANDED:
            halves.setdefault(block[:8],2*key)
            halves.setdefault(block[8:],2*key+1)
            data+=block
        else:
            a,b,c,d=ids(block)
            data+=struct.pack('<4H',b,a,d,c)
    assert len(data)==(SHORT+EXPANDED)*16+(MID-EXPANDED)*8

    # (tag, extra bytes, extra halfwords). Tags >=128 use the wide stream.
    # Byte tags 96..104 borrow one or both halves of expanded strips.
    def literal(block):
        a=halves.get(block[:8])
        b=halves.get(block[8:])
        if a is not None and b is not None:
            return 104,b'',half(a)+half(b)
        if a is not None:
            tag,words,lanes=96,bytearray(half(a)),quarters(block)[2:]
        elif b is not None:
            tag,words,lanes=100,bytearray(half(b)),quarters(block)[:2]
        else:
            tag,words,lanes=112,bytearray(),quarters(block)
        tail=bytearray()
        for j,q in enumerate(lanes):
            key=quad.setdefault(q,len(quad))
            if key<256:
                tail.append(key)
            else:
                tag|=1<<j
                words+=half(key)
        return tag,tail,words

    def commands(pieces):
        i=0
        while i<len(pieces):
            block=pieces[i]
            i+=1
            if block in colors:
                extra=0
                while i<len(pieces) and pieces[i]==block and extra<3:
                    extra+=1
                    i+=1
                yield 64+extra*8+colors[block],b'',b''
            elif block in refs:
                key=refs[block]
                yield (key if key<SHORT else 128+key-SHORT),b'',b''
            else:
                yield literal(block)

    stream=bytearray()
    poses=[]
    counts=[0]*5
    for b,row in zip(banks,rows):
        dest=[]
        for pos in row:
            dest.append(len(stream)//2)
            bytes8=bytearray()
            words=bytearray()
            for offset,pieces in runs(b,pos):
                at=offset//16
                for start in range(0,len(pieces),63):
                    ops=list(commands(pieces[start:start+63]))
                    for j in range(0,len(ops),31):
                        group=ops[j:j+31]
                        words+=half(at | (len(group)<<10) | ((group[0][0]>=128)<<15))
                        for n,(tag,tail,wide) in enumerate(group):
                            following=n+1<len(group) and group[n+1][0]>=128
                            if tag>=128:
                                words+=half(((tag-128)<<1) | following)
                                counts[2+(tag>=128+EXPANDED)]+=1
                            else:
                                bytes8.append((tag<<1) | following)
                                counts[0 if tag<64 else 1 if tag<96 else 4]+=1
                            bytes8+=tail
                            words+=wide
                            at+=1+((tag-64)//8 if 64<=tag<96 else 0)
                assert at==offset//16+len(pieces)
            words+=b'\0\0'
            stream+=half(1+len(words)//2)+words+bytes8
            if len(stream)&1:
                stream.append(0)
        poses.append(dest)
    assert len(quad)<=65536
    lut=b''.join(quad)

    # Independent reconstruction from serialized bytes. Check every byte
    # (including transparent margins), token boundary and both stream ends.
    def verify(entry,end):
        out=bytearray(10240)
        hi=entry*2
        def word():
            nonlocal hi
            value=struct.unpack_from('<H',stream,hi)[0]
            hi+=2
            return value
        start=lo=hi+2*word()
        def byte():
            nonlocal lo
            value=stream[lo]
            lo+=1
            return value
        def lanes(keys):
            return b''.join(lut[k*4:k*4+4] for k in keys)
        while True:
            header=word()
            if not header:
                break
            dst=(header&1023)*16
            wide=header>>15
            count=(header>>10)&31
            assert count
            for _ in range(count):
                token=word() if wide else byte()
                tag=(token>>1)+(128 if wide else 0)
                wide=token&1
                if tag<64 or tag>=128:
                    key=tag if tag<64 else tag-128+SHORT
                    if key<SHORT+EXPANDED:
                        block=data[16*key:16*key+16]
                    else:
                        base=(SHORT+EXPANDED+key)*8
                        y,x,t,z=struct.unpack_from('<4H',data,base)
                        block=lanes((x,y,z,t))
                elif tag<96:
                    block=bytes([PALETTE[tag&7]])*(16*(1+((tag-64)>>3)))
                elif tag==104:
                    a,b=word()*8,word()*8
                    block=data[a:a+8]+data[b:b+8]
                else:
                    assert tag<104 or tag>=112
                    base=word()*8 if tag<104 else None
                    block=lanes(word() if tag&(1<<j) else byte()
                                for j in range(2 if tag<104 else 4))
                    if base is not None:
                        part=data[base:base+8]
                        block=part+block if tag<100 else block+part
                assert len(block)%16==0 and dst+len(block)<=len(out)
                out[dst:dst+len(block)]=block
                dst+=len(block)
            assert not wide
        assert hi==start and lo+(lo&1)==end*2
        return out

    tests=0
    boundaries=[slot for row in poses for slot in row]+[len(stream)//2]
    for b,row in zip(banks,rows):
        for pos in row:
            ref=bytearray(10240)
            for offset,pieces in runs(b,pos):
                ref[offset:offset+len(pieces)*16]=b''.join(pieces)
            assert verify(boundaries[tests],boundaries[tests+1])==ref
            tests+=1
    assert tests==1855
    page=['// Relative halfword offsets. Two independent reads start in each pose.',
          '#define PLAYER_SPLIT32 1','#define PLAYER_FAST32 1',
          'static const unsigned playerBank20[35]={0};',
          'static const unsigned playerPose20[35][53]={']
    page+=['    {'+','.join(map(str,row))+'},' for row in poses]
    page+=['};','extern const u32 playerQuad23[];']
    (p.target/'player23.h').write_text('\n'.join(page)+'\n', newline='\n')
    p.emit('playerWords20',data);p.emit('playerArt20',stream);p.emit('playerQuad23',lut)
    size=len(stream)+len(data)+len(lut)
    print('Player32',tests,'matches',counts,'quad count',len(quad),'sizes',len(stream),len(data),len(lut),'total',size,'saved vs P23',3357828-size,flush=True)
    p.stats.append(['player',len(pixels)+len(original),size])
