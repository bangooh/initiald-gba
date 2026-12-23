"""From Tour after player32 has run: python3 color46/generate.py [--check].
Derive the 8bpp rival dictionaries. Reuse the original encoded commands, offsets,
and steering streams. No ID3 source archive is needed for this repack."""
from pathlib import Path
import re, struct, argparse, hashlib
HERE=Path(__file__).resolve().parent
ROOT=Path.cwd()
LUT=bytes.maketrans(bytes([*range(8,16),29,30,39]),bytes(range(48,209,16)))
REPEATED=(0,1,8,9,10,11,12,18)
def pairs(data):
    # Each steering command contains a halfword displacement and two colours.
    w=bytearray(data)
    for x in (0,1):
        assert max(w[x::4])<48
        w[x::4]=w[x::4].translate(LUT)
    return bytes(w)
def generate(root=ROOT):
    p=root/'build/p23'
    words=(p/'playerWords20.bin').read_bytes()
    quads=(p/'playerQuad23.bin').read_bytes()
    length=(64+8192)*16
    assert len(words)==length+(96*256-8192)*8
    assert max(words[:length])<48 and max(quads)<48
    # All indirect records are 4x16-bit IDs, not palette entries!
    translated=words[:length].translate(LUT)+words[length:]
    assert max(i[0] for i in struct.iter_unpack('<H',words[length:]))<len(quads)//4
    assert translated[length:]==words[length:]
    yield 'words.bin',translated
    yield 'quad.bin',quads.translate(LUT)
    light=(root/'lamp34/lights.bin').read_bytes()
    offsets=(root/'lamp34/offsets.h').read_text()
    word=lambda name:4*int(re.search(r'#define '+name+r'\s+(\d+)u',offsets)[1])
    start,end=word('LAMP_TABLE34'),word('TURN_OFFSETS34')
    commands=light[start:end]
    variants=bytearray()
    for bit in (14,20,26):
        for cmd, in struct.iter_unpack('<I',commands):
            ink=(cmd>>bit)&63
            assert ink<48 or ink==63
            variants.extend(struct.pack('<I',(cmd&0x3fff)|(LUT[ink]<<24)))
    assert len(variants)==3*(end-start)
    assert LUT[63]==63 and 63 not in LUT[:48]
    yield 'lamps.bin',bytes(variants)
    yield 'trueno.bin',pairs(light[word('TURN_TABLE34'):word('TURN_DATA34')])
    raw=(root/'garage/turn22/turn.bin').read_bytes()
    size=struct.unpack_from('<I',raw)[0]
    yield 'turn.bin',pairs(raw[34*4:size])
def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check',action='store_true')
    args=parser.parse_args()
    total=0
    for name,data in generate():
        target=HERE/name
        if args.check:assert target.read_bytes()==data,target.name
        else:target.write_bytes(data)
        total+=len(data)
        print(name,len(data),hashlib.sha256(data).hexdigest())
    print('Total bytes',total)
    print('Repeated fill values:',','.join('0x%08x'%(LUT[i]*0x01010101) for i in REPEATED))
if __name__=='__main__':main()
