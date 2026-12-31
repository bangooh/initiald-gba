"""Build timed route tables and ROM-ready course banks from the GD export."""
from pathlib import Path
import argparse, hashlib, json, math, struct
import numpy as np
from PIL import Image, ImageDraw
import mesh as meshgd
import rails, navigation, lz, lighting, weather

STEP, AHEAD, TRAIL = 16, 200, 24
names = 'MYOGI USUI AKAGI AKINA HAPPOGAHARA IROHAZAKA SHOMARU TSUCHISAKA'.split()+['AKINA SNOW']
codes = 'k_ez s_nm h_hd k_df s_vh s_uh n_sy k_tu k_df'.split()
# ELAN material ids for the guardrail faces in each course bank.
materials = [[24], [28, 70, 94], [25, 30], [26, 29, 28], [24], [35], [17, 18, 19], [106], [26, 29]]


def timing(program):
    if program.stat().st_size != 4194304:
        raise ValueError("Unexpected GD program size")
    data = program.read_bytes()
    if hashlib.sha256(data).hexdigest() != 'efda831f1212db54cc2e4ba53424fe390f91b2daabb07e93c1e389c3736d0335':
        raise ValueError('Unexpected GD program revision or size')
    def table(offset, rows, cols):
        return np.frombuffer(data, '<i4', rows*cols, offset).reshape(rows, cols)
    races = np.column_stack([table(offset, 27, n) for offset, n in (
        (0x27e254, 1), (0x27e2c0, 1), (0x27e32c, 6), (0x27e5b4, 6), (0x27e83c, 4))])
    return races.tolist(), table(0x27f3ec, 5, 18)[2].tolist(), table(0x27fa58, 18, 6).tolist()


def path(host, code):
    f = host/'path'/(code+'_path.bin')
    if not 8 <= f.stat().st_size <= 1<<20:
        raise ValueError(f"Unexpected path length {f}")
    data = f.read_bytes()
    n, c = struct.unpack_from('<II', data)
    if c != 3 or len(data) != 8+12*n or n<2:
        raise ValueError(f'Invalid path header {f}')
    a = np.frombuffer(data, '<f4', offset=8).reshape(n, c).astype(float)
    if not np.isfinite(a).all():
        raise ValueError(f'Invalid coordinates {f}')
    return a


def camera(build):
    # Calibrate the three view profiles on a horizontal road.
    profiles = []
    views = []
    far = 80/math.tan(1.23336589/2)
    bumper = 80/math.tan(1.07046854/2)
    for back, focal, eye in ((4.6, far, 1.68), (4.60, far, 1.68), (0, bumper, .98)):
        distance = np.arange(-3.25 if back else .75, 80.01, .125)
        apparent = focal*eye/(distance+back)
        dx = np.interp(np.arange(1, 113), apparent[::-1], distance[::-1])
        scale = focal/(dx+back)*(1.125 if back else 1.)
        profiles.append(np.stack([(57*256*4096/17004)/scale, dx*40, scale*256, (1-back/(dx+back))*256], axis=1))
        views.append(np.clip(256*np.interp(np.arange(-12, 321)/4, distance, apparent), 0, 65534))
    lens = np.rint(np.hstack(profiles)).astype('<i2')
    (build/'tour/lens.dat').write_bytes(lens.tobytes())
    (build/'tour/depth.dat').write_bytes(np.rint(np.stack(views, axis=-1)).astype('<u2').tobytes())
    (build/'race16/sines.dat').write_bytes(np.rint(np.sin(np.arange(256)*math.pi/128)*256).astype('<i2').tobytes())
    rails.store(build/'p23')
    return lens.reshape(112, 3, 4)[:40, [0, 2], :]


def smooth(v, sigma):
    q = np.arange(-4*sigma, 4*sigma+1)
    w = np.exp(-.5*(q/sigma)**2)
    return np.convolve(np.pad(v, 4*sigma, mode='edge'), w/w.sum(), mode='valid')


def segments(curve, end):
    # Separate sustained left and right turns. Merge adjacent shoulders of the
    # same bend, retaining the peak for the braking marker and direction.
    runs = []
    for m, v in enumerate(curve[:end]):
        sign = 1 if v >= 24 else -1 if v <= -24 else 0
        if not sign:
            continue
        if runs and runs[-1][2] == sign and m-runs[-1][1]<36:
            runs[-1][1] = m
        else:
            runs.append([m, m, sign])
    out = []
    for a, b, sign in runs:
        vals = curve[a:b+1]*sign
        apex = a+int(np.argmax(vals))
        turn = int(round(np.sum(vals)*180/(math.pi*24*256)))
        peak = int(vals.max())
        if turn<19 and peak<75:
            continue
        kind = 3 if turn >= 122 else 2 if peak >= 118 or turn >= 73 else 1
        out.append((a, apex, b, sign*kind, turn, peak))
    return out


def _views(track):
    end, _, _, _, theta, *_ = track
    # Integrate the smoothed game heading, not the raw transit polyline's
    # sharp vertices. Treat forward as real, driver's right as imaginary.
    direction = .5 * (theta[1:end+1] + theta[:end])
    centre = np.r_[0j, np.exp(1j * direction).cumsum()]
    at = np.arange(0, end+1, STEP)
    samples = np.clip(at[:, None] + np.arange(-TRAIL, AHEAD+1), 0, end)
    delta = (centre[samples] - centre[at, None]) * np.exp(-1j * theta[at, None])
    points = np.stack((delta.imag, -delta.real), axis=2)
    # The current pointer needs 4 px of clearance. Accommodate a returning
    # leg below it or a sharp turn to either side without clipping the map.
    future = points[:, TRAIL:]
    lo, hi = future.min(axis=1), future.max(axis=1)
    span = np.maximum(1, hi-lo).max(axis=1)
    zoom = np.minimum(.207, 23.0/span)
    low, high = 4 - lo * zoom[:, None], 27 - hi * zoom[:, None]
    origin = np.clip([15.5, 24], low, high)
    # Ease shifts in framing across neighbouring previews.
    smooth = (np.pad(origin, ((1, 1), (0, 0)), mode='edge')[:-2] +
        2 * origin + np.pad(origin, ((1, 1), (0, 0)), mode='edge')[2:]) * .25
    origin = np.rint(np.clip(smooth, np.maximum(4, low-1), np.minimum([27, 26], high+1)))
    positions = points*zoom[:, None, None] + origin[:, None, :]
    for pos, remaining in zip(positions, end-at):
        yield pos, int(remaining)


def nav(track):
    data = []
    for xy, _ in _views(track):
        im = Image.new('L', (40, 40), 0)
        d = ImageDraw.Draw(im)
        d.rectangle((4, 3, 35, 34), 1)
        pts = [(round(x)+4, round(y)+3) for x, y in xy]
        d.line(pts, 0, width=3)
        d.line(pts, 2, width=1)
        x, y = pts[24]
        d.ellipse((x-2, y-2, x+2, y+2), 0)
        d.ellipse((x-1, y-1, x+1, y+1), 3)
        a = np.array(im).reshape(5, 8, 5, 8).transpose(0, 2, 1, 3).reshape(-1, 4)
        data.append(a@np.array([1, 4, 16, 64], dtype='u1'))
    return np.array(data).tobytes()


def road_delta(raw):
    # Work modulo 65536, including signed headings that wrap around a bend.
    assert len(raw)%8 == 0 and len(raw) <= 77824
    out = bytearray()
    for start in range(0, len(raw), 4096):
        prev = [0]*4
        first = [0]*4
        for row in struct.iter_unpack('<4H', raw[start:start+4096].ljust(4096, b'\0')):
            for k, t in enumerate(row):
                delta = t-prev[k]
                out += struct.pack('<H', (delta-first[k])&65535)
                prev[k], first[k] = t, delta
    return lz.pack(bytes(out), len(out))


def routes(host, build, program):
    T = build/'tour'
    race, budget, bonus = timing(program)
    info = []
    decl = ''
    tables = []
    lines = []
    lens = camera(build)
    all_routes = []
    for i in range(18):
        idx = i//2
        code = codes[idx]
        rev = i%2
        rule = race[3*idx+rev]
        start, size = rule[:2]
        # Both directions reference the same source, with timed limits taken from the program.
        center = path(host, code)
        scene = 'k_df3' if idx == 8 else code
        if not rev:
            steel = meshgd.steel(host, scene, center, materials[idx])
        period = len(center)-1
        if rev:
            center = center[::-1]
        a = np.arange(start, start+size+1)
        if size>period:
            if np.linalg.norm(center[0]-center[-1]) >= 1:
                raise ValueError("Circuit endpoints do not join")
            a %= period
        elif a[-1] > period:
            raise ValueError("Route extends past the centreline")
        pos = center[a]
        xy = pos[:, [0, 2]]
        step = np.diff(xy, axis=0)
        u = np.r_[0, np.cumsum(np.linalg.norm(step, axis=1))]
        cp = [round(float(u[k])) for k in rule[-4:] if k>0]+[round(float(u[-1]))]
        end = cp[-1]
        if len(cp) not in (3, 4) or max(np.diff(u)) >= 10:
            raise ValueError("Unexpected checkpoint count or path spacing")
        grid = np.arange(end+102)
        m = grid[:end+2]
        theta = smooth(np.interp(grid, (u[1:]+u[:-1])/2, np.unwrap(np.arctan2(step[:, 1], step[:, 0]))), 2)
        theta -= theta[0]
        curve = np.clip(np.rint(np.gradient(theta)*6144), -720, 720).astype(int)
        height = np.interp(grid, u, pos[:, 1])
        grade = np.clip(-np.gradient(smooth(height, 3)), -.25, .25)
        track = (end, xy, u, grid, theta, curve, height, grade)
        road = np.stack([curve[m], np.rint(theta[m]*8192/(2*np.pi)), np.clip(54+(grade[m]-.064)*65, 50, 59), grade[m]*1000], 1)
        if np.abs(road[:, 1]).max() >= 32767:
            raise ValueError("Course angle out of range")
        mesh = np.empty((len(m), 4), '<i2')
        mesh.view('<i4')[:, 0] = np.rint((height[m]-height[end])*4096)
        mesh[:, 2] = np.clip(curve[m]*1.5, -480, 480)
        mesh[:, 3] = np.rint((abs(np.sin(theta[m]))+abs(np.cos(theta[m])))*4096)
        w = np.rint(meshgd.widths(host, code, rev, pos, m).T*4096)
        edges = np.stack([*w, np.rint(17004*32768/(w[0]+w[1])), *[np.rint(16384/(1+(np.diff(x, append=x[-1])/4096)**2)) for x in w]], 1)
        if edges.max() >= 32768:
            raise ValueError("Course width out of range")
        cues = np.zeros((end+104, 4), '<i2')
        bends = segments(curve, end)
        for k, (b, peak, e, kind, *_) in enumerate(bends):
            st = max(0, b-110, bends[k-1][2]+1 if k else 0)
            cues[st:e+1, 0] = kind
            cues[st:e+1, 1] = b-np.arange(st, e+1)
            if abs(kind)>1:
                cues[max(b-8, 0):e+1, 2] = np.sign(kind)
            if abs(kind) == 3:
                for line in (b-15, b-36):
                    if line>13:
                        cues[line-13:line+1, 3] = line
        # Grade-independent steering displacement at four-metre stations.
        arc = np.r_[0, np.cumsum((theta[1:]+theta[:-1])*.5)]
        stations = np.arange(0, end+5, 4)[:, None, None]
        dz = lens[:, :, 1]/40
        offset = np.interp(stations+dz, grid, arc)-arc[stations]-theta[stations]*dz
        sweep = np.rint(np.tanh(offset*lens[:, :, 2]/256/162)*2592).astype('<i2')
        outline = (xy-xy.min(0))*min(78/max(1, np.ptp(xy[:, 0])), 48/max(1, np.ptp(xy[:, 1])))
        outline += np.array([44, 28])-outline.max(0)/2
        outline[:, 1] = (outline[:, 1]-28)*min(1, 48/max(1, np.ptp(outline[:, 1])))+28
        preview = np.rint(outline[np.linspace(0, len(xy)-1, 150).astype(int)]).astype('u1')
        # Convert metres of the timed course back to the source centreline.
        master = np.r_[0, np.cumsum(np.linalg.norm(np.diff(center[:, ::2], axis=0), axis=1))]
        station = np.interp(m, u, np.arange(len(u)))
        rel = start+station
        if size>period:
            rel %= period
        meters = np.interp(rel, np.arange(len(master)), master)
        if rev:
            meters = master[-1]-meters
        bits = steel[np.rint(meters).astype(int).clip(0, len(steel)-1)]
        if rev:
            bits = bits[:, ::-1]
        rails = bits[:, 0]+2*bits[:, 1]
        data = [np.rint(road).astype('<i2'), mesh, edges.astype('<i2'), cues, sweep, nav(track), preview, None, rails]
        refs = []
        raw = {}
        for k, value in enumerate(data):
            if k == 7:
                continue
            sym = f'path{i}p{k}'
            blob = value if isinstance(value, bytes) else value.tobytes()
            if idx == 8:
                if all_routes[i-10][k] != blob:
                    raise ValueError('Snow route alias mismatch')
                sym = f'path{i-10}p{k}'
            else:
                raw[k] = blob
                if k == 6:
                    (T/(sym+'.dat')).write_bytes(blob)
            decl += f'extern const u8 {sym}[];\n'
            refs.append('(const void*)'+sym)
        direction = (['FORWARD', 'REVERSE'] if idx in [0, 1, 4, 6, 7] else ['DOWNHILL', 'UPHILL'])[rev]
        gates = ([0]+cp+[end])[:5]
        limits = np.cumsum([budget[i]]+[max(0, n) for n in bonus[i][:3]]).tolist()
        best = max(bends, key=lambda b:b[5])
        def brace(v):
            return '{'+','.join(map(str, v))+'}'
        tables.append(brace([f'"{names[idx]}"', f'"{direction}"', f'"{names[idx]} / {"REV" if rev else "FWD"}"', len(cp), brace(gates), brace(limits), *best[:3], *refs]))
        if raw:
            all_routes.append(raw)
        ext = [int(round(u[n]*4096)) for n in rule[8:14] if n>0]
        lines.append('    {'+','.join(map(str, ext+[2147483647]*(3-len(ext))))+'},')
        info.append(dict(id=i, name=names[idx], code=code, direction=direction, start=start, goal=size, gates=cp, bends=len(bends), limits=limits, rail_m=bits.sum(0).tolist(), scene=scene))
        print(i, code, cp, flush=True)
    (T/'routes.h').write_text(decl+'static const Course tour[]={\n'+',\n'.join(tables, newline='\n')+'\n};\n', newline='\n')
    (T/'extensions.h').write_text('// Q12 station. Source extensionIndices, independent of sectionIndices.\nstatic const int addAt[18][3]={\n'+'\n'.join(lines, newline='\n')+'\n};\n', newline='\n')
    return all_routes, info


def intern(data, stride, dictionary):
    if len(data)%stride:
        raise ValueError("Incomplete dictionary block")
    indices = [dictionary.setdefault(data[i:i+stride], len(dictionary))
        for i in range(0, len(data), stride)]
    if len(dictionary)>65536:
        raise ValueError("Course dictionary overflow")
    return np.asarray(indices, '<u2').tobytes()


def pack(build, routes):
    cues = {}
    bends = {}
    words = {}
    tiles = {}
    pages = {}
    origins = []
    maxdiff = 0
    scale = np.asarray([round(17004*32768/i) for i in range(20476, 65127)], '<u2')
    for i, data in enumerate(routes):
        prefix = f'path{i}p'
        def emit(bank, field, blob):
            (build/bank/(prefix+str(field)+'.bin')).write_bytes(blob)
        emit('r17', 0, road_delta(data[0]))
        rows = np.frombuffer(data[1], dtype=[('height', '<i4'), ('bank', '<i2'), ('k', '<i2')])
        ys = rows['height'].astype(np.int64)
        y0 = int(ys.min())
        origins.append(y0)
        k = rows['k']-4096
        if np.ptp(ys) >= (1<<21) or k.min()<0 or k.max() >= 2048:
            raise ValueError("Surface exceeds packed height or rotation range")
        emit('space43', 1, (((ys-y0)<<11)|k).astype('<u4').tobytes())
        edges = np.frombuffer(data[2], '<i2').reshape(-1, 5)
        widths = edges[:, :2]
        index = widths.sum(axis=1)-20476
        if index.min()<0 or index.max() >= len(scale) or not np.array_equal(scale[index], edges[:, 2]):
            raise ValueError("Unexpected edge scale")
        delta = abs(np.diff(widths.astype(np.int64), axis=0, append=widths[-1:]))
        normals = np.rint((1<<38)/((1<<24)+delta**2))
        if not np.array_equal(normals, edges[:, 3:]):
            raise ValueError("Edge normal round-trip failed")
        maxdiff = max(maxdiff, int(delta.max()))
        emit('space43', 2, widths.tobytes())

        ids = intern(data[3], 8, cues)
        ids += bytes(-len(ids)%4)
        emit('r17', 3, lz.pack(ids, len(ids)))
        a = np.frombuffer(data[4], '<i2').astype(int)
        code = np.rint(np.sqrt(abs(a)/2592)*127).astype(int)+(a<0)*128
        emit('r17', 4, intern(code.astype('u1').tobytes(), 16, bends))
        pages[prefix+'5'] = list(struct.iter_unpack('<25H', intern(data[5], 16, tiles)))
        stripes = np.frombuffer(data[8]+bytes(-len(data[8])%4), 'u1').reshape(-1, 4)
        if stripes.max()>3:
            raise ValueError('Guardrail mask overflow')
        emit('r17', 8, (stripes@np.array([1, 4, 16, 64], 'u1')).tobytes())

    (build/'space43/scale43.bin').write_bytes(scale.tobytes())
    (build/'space43/origin43.bin').write_bytes(np.asarray(origins+origins[6:8], '<i4').tobytes())
    normals = [round((1<<38)/((1<<24)+d*d)) for d in range(maxdiff+1)]
    (build/'p28/edgeNormal28.bin').write_bytes(np.asarray(normals, '<u2').tobytes())
    lut = np.rint(np.arange(128)**2*2592/127**2).astype(int)
    (build/'world/decode.dat').write_bytes(np.r_[lut, 0, -lut[1:]].astype('<i2').tobytes())
    (build/'r17/cueDict.bin').write_bytes(b''.join(cues))
    (build/'p23/bendDict.bin').write_bytes(intern(b''.join(bends), 4, words))
    (build/'p23/bendWord23.bin').write_bytes(b''.join(words))
    navigation.store(build/'nav28', pages, b''.join(tiles))


def build(host, output, program=None):
    if program is None:
        program = host.parent.parent/'idas3_main_0C020000.bin'
    root = output/'build'
    for directory in ('tour', 'race16', 'p23', 'space43', 'r17', 'p28', 'world', 'nav28'):
        (root/directory).mkdir(parents=True, exist_ok=True)
    data, info = routes(host, root, program)
    pack(root, data)
    lighting.seams(root)
    lighting.headlights(root, intern)
    weather.store(host, root, info, path)
    (output/'course.json').write_text(json.dumps(info, indent=2)+'\n', encoding='utf-8')
    return info


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('host', type=Path, help='Original driveA/HOSTFS folder')
    parser.add_argument('output', type=Path, help='Root of generated output')
    parser.add_argument('--program', type=Path, help='Path to idas3_main_0C020000.bin')
    args = parser.parse_args()
    build(args.host.resolve(), args.output, args.program)
