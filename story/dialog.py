"""Compile the Export edition's English battles and Bunta pages for the GBA."""
import collections
import io
import itertools
import json
import struct
import unicodedata

import numpy as np
from PIL import Image

from graphics.pvr import Bank
from story.catalog import BASE, string_at

# One table of 24 script pointers per character. These are the original
# read-only sources of the relocated 32-byte display records. Only the text
# and command stream are needed for the handheld interpreter.
TABLES = (
    0x32626c, 0x3297f0, 0x335084, 0x33d094, 0x320be8, 0x32c20c, 0x33b7e8, 0x32a53c,
    0x328010, 0x3255e8, 0x32df4c, 0x336f54, 0x3306a8, 0x338cec, 0x334434, 0x337e14,
    0x326ffc, 0x32d218, 0x322c40, 0x335f54, 0x33c58c, 0x32f69c, 0x333128, 0x33f108,
    0x32b480, 0x331514, 0x3239dc, 0x32474c, 0x328c94, 0x33a470, 0x32173c,
)
KINDS = (0,7,14,3,10,17,4,11,18,21)


def tokens(data, row, branches=False):
    start = struct.unpack_from('<I', data, row)[0]-BASE
    if not 0 <= start < len(data):
        raise ValueError('Unknown script address')
    parts = []
    # In the Bunta bank a condition may skip over the first end marker.
    closers = {b'I':b'i', b'<':b'>', b'/':b'|', b'+':b'-'} if branches else {}
    pending = {0}
    seen = set()

    def get(index):
        while index >= len(parts):
            if len(parts) >= (512 if branches else 4096):
                raise ValueError('Unterminated dialogue block')
            address = struct.unpack_from('<I', data, start+4*len(parts))[0]-BASE
            if not 0 <= address < len(data):
                raise ValueError('Invalid dialogue token address')
            parts.append(data[address:data.index(0, address, address+4096)])
        return parts[index]

    while pending:
        i = pending.pop()
        if i in seen:
            continue
        seen.add(i)
        token = get(i)
        if token == b'E':
            continue
        pending.add(i+1)
        if token in closers:
            j = i+1
            while get(j) != closers[token]:
                j += 1
            pending.add(j+1)
    return parts


def words(data, table, count):
    for i in range(count):
        value = string_at(data, table, i, 'euc_jp')
        value = unicodedata.normalize('NFKC', value)
        yield value.replace('−','-').replace('’',"'").replace('・','.')


def background(host, slot):
    folder = host/'model'/'rival_bg'/slot[6:10]
    # These texture names include weather and time, unlike the folder.
    class Background(Bank):
        def __init__(self):
            from graphics.pvr import unpack
            self.data = unpack(folder/(slot+'_tex.bin.nz'))
            self.table = list(struct.iter_unpack('<HHB3xI4x', (folder/(slot+'_tex.tbl')).read_bytes()))

    image = Background().image(0).convert('RGB')
    w, h = image.size
    return image.crop((2, h*8//32, w-2, h*23//32)).resize(
        (80,24), Image.Resampling.LANCZOS).quantize(16)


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

def dialogue(host, data):
    names = list(words(data, 0x2fb908, 68))
    cars = list(words(data, 0x2fb5f8, 35))
    blocks = [((a-0x0c31b908)//4, n//4) for a, n in
              struct.iter_unpack('<2I', data[0x2fba18:0x2fba18+31*8])]
    ident = list(zip(*(struct.unpack_from('<31I', data, p)
                       for p in (0x24b81c, 0x2437f8, 0x243874))))
    courses = [course for _,course,_ in ident]
    groups = [(courses.index(i), courses.count(i)) for i in range(9)]
    groups[7] = (groups[7][0], 6)
    groups[3] = (groups[3][0], 5)
    nar = [[tokens(data, TABLES[char]+4*k) for k in range(24)] for char,_,_ in ident]
    bu = [[tokens(data, 0x343100+0x660*i+32*k, True) for k in range(48)] for i in range(8)]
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
    backnames=[];bgids=[];panels=[];pals=[]
    def back(course,night,wet):
        slot='rival_bg%02d'%course+('' if course==8 else ('n' if night else 'd')+('r' if wet else 'f'))
        if slot not in backnames:backnames.append(slot)
        bgids.append(backnames.index(slot))
    for _,course,night in ident:
        for wet in (0,1):back(course,night,wet)
    for course in range(9):back(course,1,0)

    for slot in backnames:
        cropped = background(host,slot)
        raw=np.asarray(cropped,dtype='uint8').ravel()
        panels.extend((raw[::2]|raw[1::2]<<4).tolist())
        pal=cropped.getpalette()[:48];pal.extend([0]*(48-len(pal)))
        for i in range(0,48,3):pals.append((pal[i]>>3)|((pal[i+1]>>3)<<5)|((pal[i+2]>>3)<<10))
    def emit(f,fmt,name,nums):
        f.write('static const '+fmt+' '+name+'[]={\n')
        for i in range(0,len(nums),32):f.write('    '+','.join(map(str,nums[i:i+32]))+',\n')
        f.write('};\n')
    with io.StringIO() as f:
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
        return f.getvalue().encode("ascii")
