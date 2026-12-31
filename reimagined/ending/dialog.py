"""Compile the PC English dialog scripts and the course-specific backgrounds."""
import collections
import itertools
import json
import re
import struct
import unicodedata

KINDS=(0,7,14,3,10,17,4,11,18,21)
def records(native, n,ident=None):
    b=(native/'data/original_assets/rival_dialog'/(n+'.idasdialog')).read_bytes()
    sig,ver,rc,sc=struct.unpack_from('<8sIII',b);idx=20
    assert (sig,ver,rc,sc)==((b'IDAS3RD1',1,31,24) if n=='dialog' else (b'IDAS3BD1',1,8,51))
    def word():
        nonlocal idx
        idx+=4;return struct.unpack_from('<I',b,idx-4)[0]
    def token():
        nonlocal idx
        n=word();idx+=n;return b[idx-n:idx]
    ids=[(word(),word(),word(),token()) for _ in range(rc) if n=='dialog']
    if ident is not None:ident.extend(ids)
    rows=[]
    for i in range(rc):
        row=[]
        for j in range(sc):
            idx+=36;words=word()
            row.append(tuple(token() for _ in range(words) if word()))
        rows.append(row)
    assert idx==len(b)
    return [rows[id[0]] for id in ids] if ids else rows
def strings(code,table):
    row=next(t for t in code.splitlines() if ' '+table+'{' in t)
    for s in re.findall(r'string_view\("([^"]+)"',row):
        text=bytes.fromhex(s.replace('\\x','')).decode('euc_jp')
        text=unicodedata.normalize('NFKC',text).replace('−','-').replace('’',"'").replace('・','.')
        yield text.encode('ascii').decode()
def pairs(code,table):
    row=next(t for t in code.splitlines() if ' '+table+'{' in t)
    return [tuple(map(int,m)) for m in re.findall(r'\{(\d+),(\d+)\}',row)]
# bytes 0..8 are interpreter commands, 32..90 printable ASCII, 96..255
# byte-pair dictionary symbols. P/D/R/K are native picture, scale, name
# cue and clear commands, replaced by complete GBA page draws.
def compile22(section):
    z=bytearray()
    for tok in section:
        cmd=chr(tok[0]);n=0 if len(tok)<3 or cmd in 'N*' else int(tok[2:])
        if cmd=='*':z.extend(tok[1:].replace(b'\t',b'').replace(b'\n',b' '))
        elif cmd in 'PDRK':continue
        elif cmd=='E':z.append(0)
        elif cmd=='N':z.append(1)
        elif cmd=='C':z.extend((2,n))
        elif cmd=='W':z.extend((3,n//5));assert n%5==0
        elif cmd=='M':z.append(4)
        elif cmd=='U':z.append(5)
        else:
            assert n<=34
            z.extend((6,ord(cmd)>>4,ord(cmd)&15,n if len(tok)>1 else 63))
    assert z[-1]==0 and max(z)<96
    return bytes(z)
def build(native, output):
    code=(native/'src/original_rival_dialog_tables.inc').read_text()
    names=list(strings(code,'speakerNameStrings'));cars=list(strings(code,'carNames'))
    blocks=pairs(code,'speakerNameLists');groups=pairs(code,'rivalGroups')
    assert list(map(len,[names,cars,blocks,groups]))==[68,35,31,9]
    ident=[];nar=records(native, 'dialog',ident);bu=records(native, 'bunta')
    scripts=[compile22(r[j]) for r in nar for j in KINDS]+[compile22(r[j]) for r in bu for j in range(48)]
    uniq=list(dict.fromkeys(scripts));indices=[uniq.index(k) for k in scripts]
    seq=uniq[:];children=[];expanded=[bytes([i]) for i in range(96)];depth=[1]*96
    for code in range(96,256):
        freq=collections.Counter(pair for s in seq for pair in zip(s,s[1:]))
        pair=freq.most_common(1)[0][0]
        a,b=pair;children.extend(pair);expanded.append(expanded[a]+expanded[b])
        depth.append(1+max(depth[a],depth[b]))
        seq=[s.replace(bytes(pair),bytes([code])) for s in seq]
    assert max(depth)<24
    blob=bytearray();offsets=[]
    for original,compressed in zip(uniq,seq):
        assert b''.join(expanded[c] for c in compressed)==original
        offsets.append(len(blob));blob.extend(compressed)
    print(len(scripts),'selected',len(seq),'unique',sum(map(len,uniq)),'->',len(blob),'bytes, depth',max(depth))
    # The native dialogue bank choice is per enemy identity + weather.
    # Take the opening view of each road. All game2d textures are raw RGBA.
    from PIL import Image
    import numpy as np
    backnames=[];bgids=[];panels=[];pals=[]
    def back(course,night,wet):
        slot='rival_bg%02d'%course+('' if course==8 else ('n' if night else 'd')+('r' if wet else 'f'))
        if slot not in backnames:backnames.append(slot)
        bgids.append(backnames.index(slot))
    for _,course,night,_ in ident:
        for wet in (0,1):back(course,night,wet)
    for course in range(9):back(course,1,0)
    for slot in backnames:
        b = (native/'data/original_assets/rival_dialog/banks'/slot/'textures/textures.idastex').read_bytes()
        idx,w,h,size=struct.unpack_from('<4I',b,16)
        assert b[:7]==b'IDAS3T1' and idx==0 and size==w*h*4
        im=Image.frombytes('RGBA',(w,h),b[32:32+size]).convert('RGB').transpose(Image.Transpose.FLIP_TOP_BOTTOM)
        cropped=im.crop((2,h*8//32,w-2,h*23//32)).resize((80,24),Image.Resampling.LANCZOS).quantize(16)
        raw=np.asarray(cropped,dtype='uint8').ravel()
        panels.extend((raw[::2]|raw[1::2]<<4).tolist())
        pal=cropped.getpalette()[:48];pal.extend([0]*(48-len(pal)))
        for i in range(0,48,3):pals.append((pal[i]>>3)|((pal[i+1]>>3)<<5)|((pal[i+2]>>3)<<10))
    print(len(backnames),'backgrounds',len(panels)+2*len(pals),'bytes')
    print('Total stored data',len(panels)+2*len(pals)+len(blob)+len(indices)*4)
    def emit(f,fmt,name,nums):
        f.write('static const '+fmt+' '+name+'[]={\n')
        for i in range(0,len(nums),32):f.write('    '+','.join(map(str,nums[i:i+32]))+',\n')
        f.write('};\n')
    with (output/'scene22/scripts.h').open('w', newline='\n') as f:
        f.write('// Generated from the supplied English Legend and Bunta dialogue archives.\n')
        for sym,data in [('speakers22',names),('carWords22',cars)]:
            emit(f,'char *const',sym,[json.dumps(x) for x in data])
        emit(f,'u8','backId22',bgids)
        emit(f,'u16','backPal22',pals)
        emit(f,'u8','backTiles22',panels)
        emit(f,'u8','who22',list(itertools.chain(*blocks)))
        emit(f,'u8','groups22',list(itertools.chain(*groups)))
        emit(f,'u8','pairs22',children)
        emit(f,'unsigned','start22',[offsets[k] for k in indices])
        emit(f,'u8','story22',blob)
