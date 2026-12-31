"""Sample rival marker paths for the 18 races and two alternate lines."""
import json
import struct

import numpy as np
from scipy.spatial import cKDTree

BASE = 0x0c020000
Q = 1 << 14
CODES = ('ez','nm','ag','df','vh','ir','sh','tu','as')


def markers(host, program, index, alternate=False):
    code = CODES[index//2] + 'io'[index%2]
    if hasattr(host, 'marker_data'):
        raw = host.marker_data(index, alternate)
    else:
        raw = (host/'binary'/f'PATH_{code}_{int(alternate)}.bin').read_bytes()
    count, = struct.unpack_from('<I', program, 0x263e88 + index*8)
    count += 1 + 7 * (index == 11)
    if not 1 < count <= 1000 or not 12 * count <= len(raw) <= 12000:
        raise ValueError('Invalid rival markers')
    return np.frombuffer(raw, '<f4', count=count*3).reshape(-1, 3)[:, ::2].astype(float)


def road(host, course):
    # Same XZ stationing, lap wrapping and reverse origin as tour.py.
    center = np.fromfile(host/'path'/(course['code']+'_path.bin'),
                         '<f4', offset=8).reshape(-1, 3)[:, ::2].astype(float)
    if course['id'] & 1:
        center = center[::-1]
    index = np.arange(course['start'], course['start'] + course['goal'] + 1)
    if course['goal'] > len(center)-1:
        index %= len(center)-1
    return center[index]


def match(index, pos, points):
    vec = np.diff(pos, axis=0)
    d2 = np.sum(vec*vec, axis=1)
    u = np.r_[0, np.cumsum(np.sqrt(d2))]
    if index < 4:
        # Repeated laps share identical world coordinates. Restrict candidates
        # by progress before solving for the nearest directed segment.
        centre = np.searchsorted(u, np.arange(len(points))*u[-1]/len(points))
        search = np.arange(-75, 76)
    else:
        centre = cKDTree(pos).query(points)[1]
        search = np.arange(-3, 4)
    k = np.clip(centre[:, None]+search, 0, len(vec)-1)
    dx = points[:, None, :]-pos[k]
    t = np.clip(np.sum(dx*vec[k], axis=2)/d2[k], 0, 1)
    delta = dx-t[:, :, None]*vec[k]
    j = np.argmin(np.sum(delta*delta, axis=2), axis=1)
    row = np.arange(len(k))
    q = k[row, j]
    residual = delta[row, j]
    stations = u[q]+t[row, j]*np.sqrt(d2[q])
    # Right vector (-dz, dx), consistent with collision.py and car.x.
    side = (residual[:, 1]*vec[q, 0]-residual[:, 0]*vec[q, 1])/np.sqrt(d2[q])
    keep = (stations > 0) & (stations < u[-1]) & (np.linalg.norm(residual, axis=1) < 9)
    s = stations[keep]
    assert np.all((np.diff(s) > 0) & (np.diff(s) < 22))
    assert s[0] < 52 and u[-1]-s[-1] < 11
    return s, side[keep], keep, int(round(u[-1]))


def pack(course, host, program, output):
    def pace(index, count):
        return np.frombuffer(program,'<i4',count=count,offset=0x2524a4+index*4000)

    i = course['id']
    points = markers(host,program,i)
    speed_id = i
    if i == 17:
        # The snow uphill slot duplicates all 520 Irohazaka reverse
        # targets and then holds 20 km/h for >2 km. Use the matching
        # dry Akina uphill geometry's pace before the game's snow factor.
        assert np.array_equal(pace(i, 520), pace(11, 520))
        assert np.all(pace(i, len(points))[520:] == 20)
        assert np.array_equal(points, markers(host,program,7))
        speed_id = 7
    s, side, mask, length = match(i, road(host,course), points)
    assert length == course['gates'][-1]
    meters = np.arange(length+1)
    grid = np.arange(0, length+5, 4)
    raw = np.interp(grid, s, side)
    speed = np.rint(np.interp(grid, s, pace(speed_id, len(points))[mask])).astype(int)
    assert speed.min() > 0 and speed.max() < 256
    # Respect each course's actual rendered cross section. Constrain
    # BOTH ends of each 4 m strip against the tightest edge within it,
    # so interpolation cannot move the car beyond the roadside.
    file = output/'build/space43'/f'path{i if i < 16 else i-10}p2.bin'
    widths = np.fromfile(file, '<i2').reshape(-1, 2).astype(float)/4096
    assert len(widths) == length+2
    envelope = widths[np.clip(grid[:, None]+np.arange(-3, 4), 0, length)].min(axis=1)
    limits = np.floor(envelope*100).astype(int)-100
    cm = np.rint(raw*100).astype(int).clip(-limits[:, 0], limits[:, 1])
    actual = np.interp(meters, grid, cm)/100
    margin = (widths[:length+1]+np.column_stack([actual, -actual])).min()
    assert margin >= 1.0-1e-6 and len(cm) == length//4+2
    mean = length/np.sum(1/np.interp(meters[:-1], grid, speed))
    stats = [i, course['name'], course['direction'], length, len(cm), speed_id,
             mask.sum(), round(s[0], 2), round(length-s[-1], 2), cm.min(), cm.max(),
             int((cm != np.rint(raw*100)).sum()), round(margin, 3),
             speed.min(), speed.max(), round(mean, 2)]
    return cm, speed, stats


def emit(output, kind, name, values):
    print(f'static const {kind} {name}[]={{', file=output)
    for at in range(0, len(values), 24):
        print('    '+','.join(map(str, values[at:at+24]))+',', file=output)
    print('};', file=output)



def generate(courses, host, program):
    def read(addr, fmt):
        return struct.unpack_from('<'+fmt, program, addr-BASE)

    def array(name, values):
        lines.append(f'static const unsigned short {name}[] = {{')
        for j in range(0, len(values), 20):
            lines.append('    ' + ','.join(map(str, values[j:j+20])) + ',')
        lines.append('};')

    lines = [
        '// Generated by arcade/genpace.py from Native/data/original_rival.',
        '// updateOriginalRivalPace, original_rival.cpp. Factors use Q14, scales returned in Q8.',
        '#ifndef TOUR_ARCADE_PACE_H', '#define TOUR_ARCADE_PACE_H',
        'typedef struct { unsigned short begin, end, factor; } PaceRegion;',
        'typedef struct {',
        '    unsigned short base, start;',
        '    signed char upper, lower;',
        '    PaceRegion region[2];',
        '} PaceProfile;',
        'static const PaceProfile paceProfiles[32] = {',
    ]
    for profile in range(32):
        start, normal = read(0x0C271CB0 + profile*12, 'ff')
        upper, lower = read(0x0C271E2C + profile*8, 'ii')
        assert 0 < upper < 128 and -128 <= lower < 0
        regions = []
        for i in range(2):
            begin, end, factor = read(0x0C271F2C + 24*profile + i*12, 'iif')
            assert 0 <= begin <= end <= 1000
            regions.append(f'{{{begin},{end},{round(Q*factor)}}}')
        lines.append('    {%d,%d,%d,%d,{%s}}, // %d' % (
            round(Q*normal), round(Q*start), upper, lower, ','.join(regions), profile))
    lines.append('};')
    array('paceLevel', [round(Q*v) for v in read(0x0C2723E4, '16f')])
    array('paceLoss', [round(Q*v) for v in read(0x0C27222C, '16f')])
    low, high = read(0x0C27230C, '18f'), read(0x0C272354, '18f')
    array('paceBunta', [round(Q*(a + (b-a)*star/15)) for a, b in zip(low, high) for star in range(16)])
    lines += [
        '// Midpoints between adjacent native markers projected onto GBA road progress.',
        'typedef struct { const unsigned short *cuts; unsigned short first, count; } PacePath;'
    ]

    paths = []
    for i in range(20):
        route = i if i < 18 else i-4
        course = courses[route]
        raw = markers(host, program, route, i>=18)
        stations,_,mask,_ = match(route, road(host, course), raw)
        first = int(np.flatnonzero(mask)[0])
        if np.any(np.diff(np.flatnonzero(mask)) != 1):
            raise ValueError("Non-contiguous rival path")
        cuts = np.rint((stations[1:] + stations[:-1])*2).astype(int)
        if not (0 < cuts[0] and cuts[-1] < 65536 and np.all(np.diff(cuts) > 0)):
            raise ValueError('Invalid marker range')
        if i in (16, 17):
            # Snow and dry Akina have identical paths.
            ref, origin, prev = paths[i-10]
            assert first == origin and np.array_equal(cuts, prev)
        else:
            ref = 'paceCuts%d' % i
            array(ref, cuts)
        paths.append((ref, first, cuts))
    lines.append('static const PacePath pacePaths[] = {')
    lines.extend('    {%s,%d,%d},' % (ref, first, len(cuts)) for ref, first, cuts in paths)
    lines.extend(['};', HELPERS])
    return '\n'.join(lines)


HELPERS = """
static inline int paceMarker(int path, int positionQ12) {
    const PacePath *p = &pacePaths[path];
    int lo = 0, hi = p->count;
    while (lo < hi) {
        int mid = (lo + hi) >> 1;
        if (positionQ12 > ((int)p->cuts[mid] << 10)) lo = mid + 1;
        else hi = mid;
    }
    return p->first + lo;
}

static inline int paceBandAt(int profile, int delta) {
    const PaceProfile *p = &paceProfiles[profile];
    return delta >= p->upper ? 1 : delta <= p->lower ? -1 : 0;
}

// Profile 26 follows the alternate Tsuchisaka path. Player uses the normal path.
static inline int paceRivalMarker(int profile, int route, int positionQ12) {
    return paceMarker(profile == 26 && (route == 14 || route == 15) ? route+4 : route, positionQ12);
}

static inline int paceBand(int profile, int route, int rivalQ12, int playerQ12) {
    if ((unsigned)profile >= 32 || (unsigned)route >= 18) return 0;
    return paceBandAt(profile, paceRivalMarker(profile, route, rivalQ12) - paceMarker(route, playerQ12));
}

static inline int paceMul(int a, int b) { return (a*b + 8192) >> 14; }

// level = completed Legend cycles, or Bunta stars before this race.
// losses = saved loss nibble for this opponent. frame starts at 1 on GO.
// roadQ8 = 256 for native scaling, or the game's per-road handling adjustment.
// Native out-of-band recovery overrides all modifiers except AI difficulty.
static inline int paceScaleRoad(int profile, int route, int rivalQ12, int playerQ12,
                                int frame, int level, int losses, int wet, int difficulty, int roadQ8) {
    if ((unsigned)profile >= 32 || (unsigned)route >= 18) return 256;
    const PaceProfile *p = &paceProfiles[profile];
    int nearest = paceRivalMarker(profile, route, rivalQ12);
    int band = paceBandAt(profile, nearest - paceMarker(route, playerQ12));
    int scale;
    if (band) scale = band > 0 ? 11469 : 19661; // 0.7 or 1.2 in Q14
    else {
        if (route <= 2 && level > 5 && profile != 31) level = 5;
        scale = profile == 31 ? paceBunta[route*16+(level&15)] : paceMul(p->base,paceLevel[level&15]);
        if (wet || route >= 16) scale = paceMul(scale,15892); // 0.97
        if (route >= 16) scale = paceMul(scale,15237); // 0.93 in addition to wet
        if (frame <= 779) scale = paceMul(scale,p->start);
        for (int i = 0; i < 2; i++) {
            const PaceRegion *r = &p->region[i];
            if (nearest > r->begin && nearest < r->end) scale = paceMul(scale,r->factor);
        }
        scale = paceMul(scale,paceLoss[losses&15]);
        scale = (scale*roadQ8+128)>>8;
    }
    if (difficulty > 0) scale = paceMul(scale, difficulty == 1 ? 17203 : 18022);
    return (scale + 32) >> 6;
}

static inline int paceScale(int profile, int route, int rivalQ12, int playerQ12,
                            int frame, int level, int losses, int wet, int difficulty) {
    return paceScaleRoad(profile,route,rivalQ12,playerQ12,frame,level,losses,wet,difficulty,256);
}
#endif
"""


def build(host, program, output):
    courses = json.loads((output/'course.json').read_text())
    if [c['id'] for c in courses] != list(range(18)):
        raise ValueError("Expected 18 routes")
    (output/'arcade').mkdir(parents=True, exist_ok=True)
    (output/'rival').mkdir(parents=True, exist_ok=True)
    (output/'arcade/pace.h').write_text(generate(courses,host,program), newline='\n')
    with (output/'rival/line18.h').open('w', newline='\n') as out:
        print('// Generated by rival/path18.py. 4 m pitch, right-positive cm and km/h.', file=out)
        for course in courses:
            offset, speed, _ = pack(course,host,program,output)
            emit(out, 'short', f"rivalLine{course['id']}", offset)
            emit(out, 'unsigned char', f"rivalSpeed{course['id']}", speed)
        for kind, base in [('short', 'rivalLine'), ('unsigned char', 'rivalSpeed')]:
            print(f'static const {kind} *const {base}s[18]={{'+','.join(base+str(i) for i in range(18))+'};', file=out)
