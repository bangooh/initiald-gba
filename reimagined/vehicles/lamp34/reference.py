"""Reproject the stock assemblies with the same 4x renderer as the R20 body bank.

Run from Tour. The reference file is a temporary build product, never a ROM asset.
"""
import json
import tempfile
import re
import struct
import sys
from pathlib import Path

sys.dont_write_bytecode = True
import numpy as np

ART = Path('garage/render')
sys.path.insert(0, str(ART.resolve()))
import make

LIT = (29, 30, 39)
SLOTS = ((1,), (1, 2), (3, 79), (3, 4, 79))


def lamps(native):
    # The metadata and runtime selectors must agree. Fail closed on incompatible sources.
    text = (native/'car_lamp_catalog.h').read_text()
    rows = re.findall(r'\{\{([0-9,]+)\}\},\s*// (\d+) (\w+)', text)
    assert len(rows) == 35
    pose = ''.join((native/'original_car_assembly.cpp').read_text().split())
    assert 'if(in.lights){draw(3);draw(187+front);if(in.braking){draw(4);draw(193+upper);}draw(79);}' in pose
    assert 'else{draw(1);if(in.braking){draw(2);draw(193+upper);}}' in pose
    assert 'lightingStates_[unsigned(braking)+2*unsigned(lightsOn)]' in ''.join(
        (native/'car_presentation.cpp').read_text().split())
    return rows


def inspect(read, car, chunks, state, upper):
    prefix = 'original_models/'+car['folder']+'/appearance_v2/color_00/state_'+str(state)
    spec = json.loads(read(prefix+'.json'))
    asm = read(prefix+'.idasasm')
    draws = spec['draws']
    assert struct.unpack_from('<8sII', asm) == (b'IDAS3A1\0', 1, len(draws))
    assert len(asm) == 16+68*len(draws) and spec['draw_count'] == len(draws)
    observed = []
    high = []
    for j, d in enumerate(draws):
        slot = d['slot']
        assert struct.unpack_from('<I', asm, 16+68*j)[0] == d['chunk']
        if slot in chunks:
            assert d['chunk'] == chunks[slot]
            observed.append(slot)
        if 193 <= slot <= 198:
            assert slot == 193
            high.append(j)
    assert tuple(observed) == SLOTS[state]
    assert len(high) == int(upper and (state & 1))
    if not high:
        return None
    # Re-render once with only the upper stop-lamp instance omitted. This isolates
    # its entire footprint, including contour and paint that the light occludes.
    j = high[0]
    del draws[j]
    spec['draw_count'] -= 1
    removed = {
        prefix+'.json': json.dumps(spec),
        prefix+'.idasasm': asm[:12]+struct.pack('<I', len(draws))+asm[16:16+68*j]+asm[84+68*j:],
    }
    return lambda key: removed[key] if key in removed else read(key)


def render(native_root, native, tmp, reference):
    catalog = lamps(native)
    read, cars = make.source(native_root)
    assert len(cars) == 35
    refs = [list(map(int, row.split(','))) for row in
            re.findall(r'\{([0-9,]+)\}', (ART/'player.h').read_text())]
    assert len(refs) == 35 and all(len(row) == 53 for row in refs)
    lib, lookup = make.tools(tmp)
    with (ART/'player.bin').open('rb') as bank, reference.open('wb') as out:
        for i, car in enumerate(cars):
            values, ident, folder = catalog[i]
            assert i == int(ident) == car['car_index'] and folder == car['folder']
            chunks = dict(zip((1, 2, 3, 4, 79), map(int, values.split(','))))
            assert len(chunks) == 5
            state = 'original_models/'+folder+'/appearance_v2/color_00/state_1.json'
            high = any(d['slot']==193 for d in json.loads(read(state))['draws'])
            other = [inspect(read, car, chunks, k, high) for k in range(4)]
            images = np.empty((4, 53, 10240), 'u1')
            upper = np.zeros((53, 10240), bool)
            for k in (1, 0, 2, 3):
                model = make.assemble(read, car, state_id=k)
                if k == 1:
                    camera = make.fit(model[0][:, :3],i)
                for pose in range(53):
                    f = make.draw_car(lib, model, camera, pose-26, lookup)
                    assert int(f.max()) < 48
                    images[k, pose] = make.compact(f).view('u1')
                    if k == 1:
                        b = make.spans(f)
                        bank.seek(refs[i][pose])
                        assert bank.read(len(b)) == b, (i, pose, 'body mismatch')
                del model
                if other[k] is not None:
                    model = make.assemble(other[k], car, state_id=k)
                    footprint = np.empty_like(upper)
                    for pose in range(53):
                        f = make.draw_car(lib, model, camera, pose-26, lookup)
                        footprint[pose] = make.compact(f).view('u1') != images[k, pose]
                    if k == 1:
                        upper[:] = footprint
                    else:
                        assert np.array_equal(upper, footprint)
                    del model
            assert bool(upper.any()) == high
            for a, b in ((0, 2), (1, 3)):
                assert np.array_equal(images[a][upper], images[b][upper])
            lit = np.isin(images, LIT)
            changed = (images != images[1]).any(axis=0)
            supported = changed if i == 0 else changed & (lit.any(axis=0) | upper)
            # Four exact indices per changed position. Keep generic body, plate and
            # front-light differences outside this support in the stock R33 raster.
            out.write(struct.pack('<III', int(upper.sum()), int(changed.sum()), int(supported.sum())))
            for pose in range(53):
                addresses = np.flatnonzero(supported[pose]).astype('<u2')
                out.write(struct.pack('<H', len(addresses)))
                out.write(addresses.tobytes())
                out.write(images[:, pose, addresses].T.tobytes())
            print(i, folder, 'upper', int(upper.sum()), 'selected', int(supported.sum()), flush=True)


if __name__ == '__main__':
    if not __debug__:
        raise RuntimeError('Enable Python assertions')
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=sys.platform=='win32') as temp:
        render(Path(sys.argv[1]), Path(sys.argv[2]), Path(temp), Path(sys.argv[3]))
