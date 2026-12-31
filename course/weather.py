"""Reproject rain and snow from GD alpha maps and the course centrelines."""
import struct
import numpy as np
from PIL import Image
from mesh import unpack


def alpha_maps(host):
    folder = host/'model/effect/rain'
    data = unpack(folder/'rain_tex.bin.nz')
    table = (folder/'rain_tex.tbl').read_bytes()
    textures = {}
    for key in (1, 4, 6, 7):
        w, h, fmt, start = struct.unpack_from('<HHB3xI4x', table, key*16)
        side = min(w, h)
        if fmt != 2 or side<1 or max(w, h)>64 or side & (side-1):
            raise ValueError('Unknown weather texture format')
        pixels = np.frombuffer(data, '<u2', w*h, start)
        y, x = np.indices((h, w))
        # Interleave Y and X bits within each square of the rectangular map.
        index = (x//side)*side**2+(y//side)*side*w
        for bit in range(side.bit_length()-1):
            index |= ((y>>bit)&1)<<(2*bit)
            index |= ((x>>bit)&1)<<(2*bit+1)
        textures[key] = Image.fromarray(((pixels[index]>>12)*17).astype('u1'))
    return textures


def hash01(x):
    x ^= x>>16
    x = x*0x7feb352d&0xffffffff
    x ^= x>>15
    x = x*0x846ca68b&0xffffffff
    x ^= x>>16
    return (x&0xffffff)/16777216.


def store(host, build, info, path):
    D = build/"world"
    tex = alpha_maps(host)
    particles = []
    for i in range(0, 256, 4):
        # Q16 winding for each axis and Q24 vertical speed in 10 m periods per tick
        particles.append([round(hash01(3*i+j)*65536)&65535 for j in [1, 2, 3]]+
        [round(hash01(i+1001)*256)%256, round((1.1+.7*hash01(i+2001))*2**24/600), round((.025+.035*hash01(i+3001))*4096)])
    np.array(particles, '<u2').tofile(D/'snowSeeds.bin')
    q = path(host, 'k_df')
    cam = []
    for r in info[16:]:
        p = (q if r['id'] == 16 else q[::-1])[r['start']:r['start']+r['goal']+1]
        u = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p[:, ::2], axis=0), axis=1))]
        def at(m):
            return np.array([np.interp(m, u, v) for v in p.T]).T
        m = np.arange(0, 7560, 2)
        xyz = at(m)
        c = m.clip(0, u[-1])
        v = at(c+4)-at(c-4)
        v /= np.linalg.norm(v[:, ::2], axis=1)[:, None]
        cam.append(np.c_[np.rint(xyz*65536/[20, 10, 24])%65536, np.rint(v*1024)])
    np.array(cam).astype('<u2').tofile(D/'snowCam.bin')
    np.rint(128*256/(np.arange(513)/32).clip(.75)).clip(0, 32767).astype('<u2').tofile(D/'snowInv.bin')
    tiles = []
    for k in (1, 7):
        for a in range(4):
            for w in range(1, 9):
                pix = np.asarray(tex[k].resize((w, w), Image.Resampling.BOX)).astype(float)
                pix /= pix.max()
                y, x = np.indices((w, w))
                stipple = (np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]])[y%4, x%4]+.5)/16
                cut = pix*((a+1)/4)>(.12+stipple*.78 if k == 1 else .04+stipple*1.65)
                if k == 1:
                    cut[w//2, w//2] = True
                mask = np.zeros((8, 8), 'u1')
                mask[4-w//2:4-w//2+w, 4-w//2:4-w//2+w] = cut*4
                tiles.append(mask[:, ::2]+16*mask[:, 1::2])
    np.array(tiles, 'u1').tofile(D/'snowTiles.bin')

    tiles = []
    for h in (8, 16, 24, 32):
        for tilt in range(-3, 4):
            mask = np.zeros((32, 8), 'u1')
            alpha = np.asarray(tex[6].resize((1, h), Image.Resampling.BOX))[:, 0].astype(float)
            for y in range(h):
                v = alpha[y]/alpha.max()
                if v>.11:
                    mask[(32-h)//2+y, round(3.5+tilt*(2*y/(h-1)-1))] = 12+int(v*2.99)
            tiles.append(mask)
    for k in (4, 7):
        for w in range(1, 9):
            mask = np.zeros((8, 8), 'u1')
            h = w if k == 7 else max(1, w//3)
            a = np.asarray(tex[k].resize((w, h), Image.Resampling.BOX)).astype(float)
            y, x = np.indices((h, w))
            v = a/a.max()
            mask[4-h//2:4-h//2+h, 4-w//2:4-w//2+w] = np.where(v>.22+((x+3*y)%4)/6, 12+(v*2).astype(int), 0)
            tiles.append(mask)
    atlas = np.concatenate(tiles)
    (atlas[:, ::2]+16*atlas[:, 1::2]).tofile(D/'rainTiles.bin')
    center = path(host, 'k_ez')
    origin = [320, 77, -703]
    u = np.r_[0, np.cumsum(np.linalg.norm(np.diff(center[:, ::2], axis=0), axis=1))]
    def at(s):
        return np.array([np.interp(s, u, c) for c in center.T]).T
    s = np.arange(800, 1233, 2)
    a = at(s)
    d = (at(s+6)-at(s-6))
    d = d/np.linalg.norm(d[:, ::2], axis=1)[:, None]
    cam = np.rint(np.c_[(a-origin)*64, d*1024])
    assert np.abs(cam).max()<32767
    cam.astype('<i2').tofile(D/'flockCam.bin')
    # Q6 metres. Transverse offset times reciprocal maps to display pixels.
    np.rint(128*256/(np.arange(481)/4).clip(8)).astype('<i2').tofile(D/'flockScale.bin')
    (build/'tour/flock_period.h').write_text('#define FLOCK_LAP '+str(round(u[1068]*4096))+'\n', newline='\n')
    (build.parent/'qa69').mkdir(exist_ok=True)
    a = np.fromfile(build/'tour/lens.dat', '<i2').reshape(112, 3, 4)[:, 2, 2].astype('i8')
    q = (57*256*4096*256*64+8502*a)//(17004*a)
    q[:3] = 0 # rows 0..2 are reserved for scenery
    assert q.max()<65536 and np.all(q[3:]>0)
    s = '// Generated by python3 qa69/lens.py. Bumper texels per screen pixel, Q14.\n'
    s += 'static const unsigned short fineStep69[112] __attribute__((aligned(4),used))={\n'
    for i in range(0, len(q), 8):
        s += '    '+','.join(map(str, q[i:i+8]))+',\n'
    s += '};\n'
    (build.parent/'qa69/step.h').write_text(s, newline='\n')
