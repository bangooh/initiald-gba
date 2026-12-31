"""Build and verify the player 1..34 steering overlays from Native/data."""
from pathlib import Path
import argparse, csv, multiprocessing as mp, re, struct, sys, tempfile, os
import numpy as np

HERE = Path(__file__).resolve().parent
BODIES = HERE.parent/'render'
sys.path.insert(0, str(BODIES))
from make import source, assemble, fit, tools, draw_car, compact, spans
from trueno import turned

LOCKS = tuple(k for k in range(-8,9) if k)
ANGLES = range(-26,27)


def start(folder):
    global read, catalog, offsets
    read, catalog = source(folder)
    offsets = [list(map(int, s.split(','))) for s in re.findall(
        r'\{([0-9,]+)\}', (BODIES/'player.h').read_text())]
    assert len(offsets)==35 and all(len(row)==53 for row in offsets)


def render(i):
    car = catalog[i]
    assert i == car['car_index'] and car['mapped_index'] >= 0
    axles = []
    model = assemble(read, car, 1, axles)
    assert len({1 if p[0]>0 else -1 for _,p in axles if p[2]>0}) == 2
    camera = fit(model[0][:,:3],i)
    variants = [turned(model, axles, k) for k in LOCKS]
    patches = []
    with (BODIES/'player.bin').open('rb') as old:
        for j, angle in enumerate(ANGLES):
            base = draw_car(lib, model, camera, angle, lut)
            neutral = spans(base)
            old.seek(offsets[i][j])
            assert old.read(len(neutral)) == neutral, (i, angle, 'neutral mismatch')
            before = compact(base).view('u1')
            for k, variant in zip(LOCKS, variants):
                frame = draw_car(lib, variant, camera, angle, lut)
                after = compact(frame).view('u1')
                dst = np.flatnonzero(before!=after).astype('<u2')
                assert frame.max()<48 and frame.shape == (80,128)
                # Keep cleared pixels. Offsets use the GBA tile layout, not rows.
                patches.append((dst, after[dst]))
    print(i,car['folder'],sum(len(d) for d,v in patches),max(len(d) for d,v in patches),flush=True)
    return patches


def bake(folder,workers):
    global lib,lut
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=os.name=='nt') as tmp:
        lib,lut = tools(tmp)
        if 'fork' in mp.get_all_start_methods():
            with mp.get_context('fork').Pool(workers, initializer=start, initargs=(folder,)) as pool:
                return pool.map(render, range(1,35), chunksize=1)
        start(folder)
        return [render(i) for i in range(1,35)]


def unpack(stream, pos):
    dst = bytearray(10240)
    while True:
        address, n = struct.unpack_from('<HH', stream, pos)
        pos += 4
        if not n:
            return np.frombuffer(dst,'u1')
        assert address + 4*n <= len(dst)
        dst[address:address+4*n] = stream[pos:pos+4*n]
        pos += 4*n


def reference_rows(patches):
    stream = (BODIES/'player.bin').read_bytes()
    for i, frames in enumerate(patches,1):
        for j,(dst,values) in enumerate(frames):
            pose,lock = divmod(j,16)
            if lock == 0:
                body = unpack(stream, offsets[i][pose])
            frame = body.copy()
            frame[dst] = values
            yield i,pose,LOCKS[lock],body,frame,dst


def verify(patches, blob):
    import ctypes as ct
    import subprocess
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=os.name=='nt') as tmp:
        root = Path(tmp)
        (root/'turn.bin').write_bytes(blob)
        note = '' if os.name == 'nt' else '.section .note.GNU-stack,"",%progbits\n'
        (root/'embed.s').write_text('.section .rodata\n.balign 4\n.global turnArt22\n'
                                    'turnArt22: .incbin "turn.bin"\n' + note)
        pic = [] if os.name == 'nt' else ['-fPIC']
        subprocess.run([os.environ.get('CC','cc'),'-O2','-shared',*pic,'-Wall','-Wextra','-Werror',
                        str(HERE/'test.c'),'embed.s','-o','test.so'],check=True,cwd=root)
        apply = ct.CDLL(str(root/'test.so')).testTurn22
        apply.argtypes = [ct.c_uint,ct.c_uint,ct.c_int,ct.c_void_p]
        apply.restype = None
        for car,pose,lock,body,frame,dst in reference_rows(patches):
            for steering in ([0,lock] if lock == -8 else [lock]):
                buf = np.pad(body,16,constant_values=255)
                apply(car,pose,steering,buf.ctypes.data+16)
                assert np.all(buf[:16]==255) and np.all(buf[-16:]==255)
                assert np.array_equal(buf[16:-16],frame if steering else body),(car,pose,steering)


def encode(patches):
    from collections import Counter
    # Pixel pairs are aligned in the actual OBJ canvas. Restore both bytes
    # together, including any unchanged neighbour or transparent pixel.
    frames = []
    for car, pose, lock, body, after, dst in reference_rows(patches):
        ix = np.unique(dst//2)
        moves = np.diff(ix.astype('<u4'), prepend=np.uint32(0))
        assert int(after.max()) < 48  # ARM byte displacement requires bit 15 clear.
        key = tuple(((moves << 16) | after.view('<u2')[ix]).tolist())
        frames.append(key)
    seen = dict.fromkeys(frames)
    pairs = Counter(pair for key in seen for pair in zip(key,key[1:]))
    common = dict(pairs.most_common(4096))
    grouped = {}
    freq = Counter()
    for key in seen:
        i, ops = 0, []
        while i < len(key):
            part = key[i:i+2]
            if part not in common:
                part = part[:1]
            ops.append(part)
            i += len(part)
        grouped[key] = ops
        freq.update(ops)
    # A common single is padded with a repeat at the same address to keep
    # the ARM hot path to a single pair lookup. An empty stream is byte 0.
    table = bytearray(4288 * 8)
    words = {}
    dual, single = 192,4288
    for rank,(op,n) in enumerate(freq.most_common(),1):
        if rank < 192:
            k = rank
        elif len(op) == 2:
            k = dual
            dual += 1
        else:
            k = single
            single += 1
        if k < 4288:
            struct.pack_into('<II',table,k*8,op[0],op[-1] if len(op)==2 else op[0]&65535)
        else:
            assert len(op)==1 and k < 192+64*256
            table.extend(struct.pack('<I',op[0]))
        words[op] = bytes([k]) if k<192 else (k-192 + 192*256).to_bytes(2,'big')
    assert dual <= 4288
    data = bytearray(34*4) + table
    report = []
    for i in range(34):
        base = 16*53
        area = bytearray(base*2)
        cache = {}
        for j,key in enumerate(frames[i*base:(i+1)*base]):
            ops = grouped[key]
            if key not in cache:
                cache[key] = len(area)
                area.extend(b''.join(words[op] for op in ops))
                area.append(0)
            struct.pack_into('<H',area,2*j,cache[key])
            report.append((i+1,j//16+166,LOCKS[j%16],len(patches[i][j][0]),
                           len(key),len(ops),sum(len(words[op]) for op in ops)))
        assert len(area) <= 65536
        struct.pack_into('<I',data,i*4,len(data))
        data.extend(area)
        data.extend(bytes(-len(data)%4))
    return data,report


def save(patches):
    blob,report = encode(patches)
    print('turn22',len(blob),'bytes',len(report),'patches',flush=True)
    verify(patches,blob)
    (HERE/'turn.bin').write_bytes(blob)
    with (HERE/'turn.csv').open('w',newline='') as f:
        w = csv.writer(f)
        w.writerow(['car','angle','lock','changed_pixels','halfwords','tokens','encoded_bytes'])
        w.writerows(report)
    print('C decoder verified all',len(report)+34*53,'frames')


if __name__=='__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder',type=Path)
    parser.add_argument('workers', type=int, nargs='?', default=2)
    args = parser.parse_args()
    start(args.folder)
    save(bake(args.folder,args.workers))
