"""Use Reimagined's section maps for the shared fixed-point and race converters."""
import hashlib
import json
import re
import struct
import unicodedata

from chassis import convert as chassis
from tables import contact, convert, rivals, vehicles
from tour import PROGRAM_SHA256
from . import legend


def rows(root):
    def read(name):
        return (root/'data'/name).read_bytes()
    data=read('original_tuning/tables.idastune')
    assert hashlib.sha256(data).hexdigest()==json.loads(read('original_tuning/manifest.json'))['table_sha256']
    assert data[:8]==b'IDASTN1\0'
    cursor=8
    def get(n):
        nonlocal cursor
        r=struct.unpack_from('<'+str(n)+'I',data,cursor);cursor+=4*n
        return r
    assert get(2)==(1,35)
    models=[]
    for model in range(35):
        source=get(8); courses=[]
        for j in range(source[1]):
            ptr,n=get(2)
            courses.append([get(5) for _ in range(n)])
        extras=[get(6) for _ in range(source[3])]
        get(source[5])
        assert source[7]==58
        performance=[get(3) for _ in range(58)]
        models.append((courses,extras,performance))
    text={}
    for i in range(get(1)[0]):
        addr,n=get(2)
        text[addr]=unicodedata.normalize('NFKC',data[cursor:cursor+n].decode('euc-jp')).strip()
        cursor+=n
    assert cursor==len(data)
    return models,text

def result_tables(src):
    blob = (src/"data/original_frontend/name_entry.bin").read_bytes()
    assert struct.unpack_from('<4sII',blob)==(b'IDNE',1,221)
    glyphs=blob[20:20+221*2].decode('euc_jp')
    assert glyphs[162:198]=='ＡＢＣＤＥＦＧＨＩＪＫＬＭＮＯＰＱＲＳＴＵＶＷＸＹＺ１２３４５６７８９０'
    assert glyphs[202]=='‐' and glyphs[220]=='　' and not any(i in glyphs for i in '.．')
    header=(src/'src/original_net_password_data.h').read_text()
    names=('baseTimes','permutationA','permutationB','order','symbols','substitution')
    out=['// Extracted with tables.py from the supplied original_net_password_data.h.']
    for name in names:
        values=re.search(r'\b'+name+r'\{([^}]+)\}',header)[1].replace('u','').split(',')
        tp='u32' if name=='baseTimes' else 'u8'
        out.append(f'static const {tp} {name}34[{len(values)}]={{')
        for i in range(0,len(values),20):out.append('    '+','.join(values[i:i+20])+',')
        out.append('};')
    return '\n'.join(out)+'\n'


class Data:
    """Read only the resources needed by the shared table emitters."""
    def __init__(self, native):
        self.data = native/'data'

    def __truediv__(self, key):
        folder, _, name = key.partition('/')
        if key == 'sound/stream':
            return self.data/'original_audio/streams'
        if folder == 'path':
            return self.data/'courses'/name
        raise ValueError(f'Unknown table source {key}')

    def collision(self, code, rev):
        return (self.data/'original_physics'/f'collision_{code}_{rev}.rcl').read_bytes()

    def marker_data(self, route, alternate):
        suffix = '_alternate' if alternate else ''
        path = self.data/'original_rival'/f'path_{route:02}{suffix}.bin'
        return path.read_bytes()[24:]


def native_tables(native):
    # Index just the PC data tables by their legacy offsets. No program code.
    tables = bytearray(0x300000)
    def put(offset, data):
        if offset < 0x240000 or offset + len(data) > len(tables):
            raise ValueError('Table outside the supported ranges')
        tables[offset:offset+len(data)] = data

    physics = native/'data/original_physics'
    meta = json.loads((physics/'manifest.json').read_bytes())
    if meta['source_program_sha256'] != PROGRAM_SHA256:
        raise ValueError('Wrong physics revision')
    pack = (physics/'tables.bin').read_bytes()
    for section in meta['sections']:
        start = section['pack_offset']
        data = pack[start:start + section['bytes']]
        if hashlib.sha256(data).hexdigest() != section['sha256']:
            raise ValueError('Unexpected physics table')
        put(int(section['original_address'],16)-vehicles.BASE, data)
    folder = native/'data/original_rival'
    meta = json.loads((folder/'manifest.json').read_bytes())
    data = (folder/'tables.bin').read_bytes()[56:]
    if hashlib.sha256(data).hexdigest() != meta['table_sha256']:
        raise ValueError('Unexpected rival table')
    put(int(meta['table_original_start'],16)-vehicles.BASE, data)
    rules = (native/'src/original_race_rules_data.inc').read_text()
    for key, addr, count in [('timeAttackInitialSeconds',0x27f3ec,90),
                             ('timeAttackBonusSeconds',0x27fa58,108)]:
        values = legend.table(rules, key, count)
        put(addr, struct.pack(f'<{count}i', *values))
    grid = (native/'src/original_start_grid_data.inc').read_text()
    values = [int(x,16) for x in re.findall(r'0x([A-Fa-f0-9]{8})u',grid)]
    put(0x27ea34, struct.pack('<216I', *values))
    actors = (native/'src/original_rival_initialization.cpp').read_text()
    put(0x2ffe9c, struct.pack('<32I', *legend.table(actors,'cars',32)))
    return tables


def build(native, output):
    from story.convert import duel
    data = Data(native)
    buf = native_tables(native)
    for part in ('power21','tune22','grip21','result34','duel22'):
        (output/part).mkdir(parents=True, exist_ok=True)
    (output/'grip21/data.h').write_text(vehicles.grip(vehicles.grip_tables(buf)), newline='\n')
    vehicles.gearbox(buf, output/'power21')
    vehicles.power(buf, output/'tune22')
    vehicles.write_shop(rows(native), output/'tune22')
    chassis.build(output)
    convert.race_tables(buf, output)
    convert.menus(data, buf, output)
    (output/'result34/tables.h').write_text(result_tables(native), newline='\n')
    (output/'arcade/legend.h').write_text(legend.generate(native/'src', output), newline='\n')
    (output/'duel22/data.h').write_bytes(duel(data,buf,output))
    rivals.build(data,buf,output)
    contact.build(data,output)
