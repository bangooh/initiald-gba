"""Trace the two loudest steady-state ICS engine layers for the Tour mixer."""
from functools import lru_cache
import re
import struct

import numpy as np

if __package__:
    from .effects import Bank, curve_value, require, u16, u32
else:
    from effects import Bank, curve_value, require, u16, u32


def profiles():
    """The profile table order is tuning level, option package, original car."""
    rows, index = {}, bytearray()
    for level in range(5):
        for option in range(5):
            for car in range(35):
                family = 35 if car == 0 and option <= 2 and level == 4 else car
                extra = (6 <= car <= 9 or 11 <= car <= 14 or 19 <= car <= 24 or 27 <= car <= 33
                         or (car == 0 and option == 3 and level == 4)
                         or (car == 1 and option == 0 and level >= 3)
                         or (car == 1 and option == 3 and level == 4)
                         or (car in (2, 17) and option == 0 and level == 4))
                index.append(rows.setdefault((family, level, extra), len(rows)))
    return rows, index


def control(curves, maximum, limits, family, level, extra, load):
    """Evaluate frame 10 at constant RPM. At rest the decay envelope is latched at 30/30."""
    f = np.float32
    rpm = np.arange(800, 12001, 32, dtype=f)
    x = np.clip((rpm-800)/(maximum-1200), 0, 1)

    def evaluate(i, t):
        scale, mode, _, _, a, b, c = curves[i]
        # Single rounding for each multiply-add, as in the controller's FMAC.
        value = (a + b*t.astype('f8')).astype(f)
        if mode:
            factor = (None, t*t, t*t*t, np.sqrt(t))[mode]
            value = (value.astype('f8') + c*factor.astype('f8')).astype(f)
        return (scale*value).astype(np.int32)

    v0 = evaluate(1, x)
    v1 = evaluate(3, np.full_like(x, load))
    if load:
        p0 = evaluate(0, np.maximum(x, .1))
        p1 = evaluate(2, x)
    else:
        v0 -= 15
        v1 += 18
        z = (np.maximum(maximum - (maximum - rpm)*1.2, 1000) - 800)/(maximum-1200)
        p0, p1 = evaluate(0, z), evaluate(2, z)
    if 15 <= family <= 18:
        p0 += 4*(x > .6)
        p1 += 4*(x > .6)

    # The auxiliary channel consumes a second random number per unloaded tick.
    seed = 1
    for _ in range(10):
        seed = (seed*1103515245 + 12345) & 0xffffffff
        idle = 2 + ((seed >> 16) & 1)
        if extra and not load:
            seed = (seed*1103515245 + 12345) & 0xffffffff
    mask = x < .05
    ratio = p0[mask].astype(f)/evaluate(0, np.full_like(x[mask], .1)).astype(f)
    v1[mask] += (np.sqrt(np.maximum(0, 1-ratio))*15).astype(np.int32)
    p1[mask] = idle
    pitch = [.90, .94, .94, .97, 1][level]
    volume = [.96, .97, .97, .99, 1.02][level]
    shared = [.97, 1, 1, 1.02, 1.06][level]
    for i, (p, v, a, b) in enumerate(((p0, v0, pitch, volume), (p1, v1, shared, shared))):
        p = (p.astype(f)*a).astype(np.int32)
        p = np.where(p >= limits[i], 255, np.maximum(p, 2))
        v = np.clip(v.astype(f)*b, 0, 120).astype(np.int32)
        yield p.tolist(), v.tolist()


def generate(root, meta):
    image = (root.parent.parent / 'idas3_main_0C020000.bin').read_bytes()
    driver = (root/'binary/AICADRV.bin').read_bytes()
    pitch = [u16(driver, 0x80b4 + 4*i) for i in range(384)]
    base = 0x0c020000

    def word(address):
        require(0 <= address - base <= len(image)-4, 'engine program pointer')
        return u32(image, address-base)

    def family_source(family):
        curve = word(0x0c2fba84 + family*4) - base
        curves = [struct.unpack_from('<4i3f', image, curve+i*28) for i in range(4)]
        maximum, = struct.unpack_from('<f', image, 0x23cd08 + 24*family)
        require(1200 < maximum <= 20000, 'invalid maximum RPM')
        descriptor = word(0x0c2fb3d4 + family*4)
        limits, channels = [], []
        for i in range(2):
            ptr = descriptor + 24*i
            name_at = word(ptr) - base
            match = re.match(rb'PACK([0-9]{1,2})\.bin\x00', image[name_at:name_at+16])
            require(match is not None, 'engine bank name')
            param = word(ptr + 4)
            channels.append((int(match[1]), word(param) & 255))
            limits.append(word(param+20))
        return curves, maximum, limits, channels

    return voice_map(meta, pitch, family_source, lambda p: Bank(root/'sound/pack'/f'PACK{p}.bin.nz'))


def voice_map(meta, pitch, family_source, load_bank):
    @lru_cache(None)
    def program(pack, instrument):
        bank = load_bank(pack)
        d = bank.data
        pos = u32(d, 0x28)
        table = pos + 4 + 128*bool(u32(d, pos))
        require(instrument <= u32(d, bank.ics), 'invalid ICS instrument')
        pos = bank.ics + u32(d, bank.ics + 4 + instrument*4)
        layers = d[pos]+1
        require(layers <= 16, 'invalid layer count')
        pos += 8
        voices = [[] for _ in range(256)]
        for _ in range(layers):
            sample = pack*256 + u16(d, pos+2) - 256
            low, high = d[pos+4:pos+6]
            attenuation = (15-(d[pos+8]&15))*8 if d[pos+8] else 255
            for key in range(low, high+1):
                v = curve_value(d, pos, 0, key)
                require(0 <= v < 128, 'bad ICS volume')
                note = max(0, min(6143, curve_value(d, pos, 4, key)))
                step = 1024 | pitch[note % 384]
                octave = note//384 - 8
                rate = step << octave if octave >= 0 else step >> (-octave)
                voices[key].append((sample, d[table+v], attenuation, rate))
            pos += d[pos]
        return voices

    @lru_cache(None)
    def family_data(family):
        curves, maximum, limits, pairs = family_source(family)
        return curves, maximum, limits, [program(*pair) for pair in pairs]

    rows, index = profiles()
    tones, gains, curves = {}, {}, {}
    bounds, points = bytearray(), bytearray()
    for family, level, extra in rows:
        controls, maximum, limits, channels = family_data(family)
        for load in (0, 1):
            active = [[] for _ in range(351)]
            values = control(controls, maximum, limits, family, level, extra, load)
            for channel, (keys, volumes) in zip(channels, values):
                for target, key, volume in zip(active, keys, volumes):
                    for sid, gain, atten, rate in channel[key]:
                        n, ratio, rms = meta[sid]
                        amp = (gain*volume*2) >> 8
                        amp = ((amp + bool(amp))*254) >> 8
                        tl = ((amp+1)^255) >> 1 if amp else 255
                        vol = round(256*2**(-min(255, tl+atten)/16))
                        step = round(16384*rate/1024*44100*ratio*1064/16777216)
                        target.append((vol*rms, n, vol, step))
            curve = []
            for layers in active:
                layers.sort(reverse=True)
                require(layers and layers[0][0] > 0, 'silent RPM bin')
                if len(layers) == 1:
                    layers.append((0, 0, 0, 16384))
                (_, a, va, sa), (_, b, vb, sb) = layers[:2]
                t = tones.setdefault((sa, sb, a, b), len(tones))
                g = gains.setdefault((va, vb), len(gains))
                require(t < 16384 and g < 1024, 'mixer map overflow')
                curve.append(t | (g << 14))
            while len(curve) > 1 and curve[-1] == curve[-2]:
                curve.pop()
            key = tuple(curve)
            if key not in curves:
                curves[key] = len(points)//3
                for entry in key:
                    points.extend(entry.to_bytes(3, 'little'))
            bounds.extend(struct.pack('<HH', curves[key], len(key)-1))
    data = (bounds + b''.join(struct.pack('<HHBB', *t) for t in tones)
            + b''.join(bytes(g) for g in gains) + points + index)
    layout = ('// Generated by sound22/make.py. Multibyte fields are little-endian.\n'
              f'enum {{ ROWS22={len(rows)}, TONES22={len(tones)}, GAINS22={len(gains)}, '
              f'POINTS22={len(points)//3} }};\n')
    return data, layout.encode('ascii')


def boost(root):
    """Generate the GBA turbo channel and its half-rate PCM from PACK10."""
    original = (root.parent.parent/'idas3_main_0C020000.bin').read_bytes()
    driver = (root/'binary/AICADRV.bin').read_bytes()
    bank = Bank(root/'sound/pack/PACK10.bin.nz')
    pitch_table = [u16(driver, 0x80b4 + 4*i) for i in range(384)]
    instrument = u32(original, 0x23d37c) & 255
    maxima = [struct.unpack_from('<f', original, 0x23cd08+24*i)[0] for i in range(36)]
    return boost_channel(bank, instrument, pitch_table, maxima)


def boost_channel(bank, instrument, pitch_table, maxima):
    from scipy.signal import resample

    d = bank.data
    pos = u32(d, 0x28)
    velocities = pos + 4 + 128*bool(u32(d, pos))
    require(instrument <= u32(d, bank.ics), 'auxiliary instrument')
    layer = bank.ics + u32(d, bank.ics + 4 + instrument*4)
    require(d[layer] == 0, 'expected a single auxiliary layer')
    layer += 8
    low, high = d[layer+4:layer+6]
    attenuation = (15 - (d[layer+8] & 15))*8
    pcm, start, end = bank.sample(u16(d, layer+2)-256, loop=True)
    require(0 < start < end and start % 2 == end % 2 == 0, 'auxiliary loop bounds')

    modes = []
    for family, tuning, active in profiles()[0]:
        rpm = maxima[family]
        threshold = 800+(int(rpm)-1200)//20
        modes.append(4*threshold+(0, 1, 1, 2, 3)[tuning] if active else 0)

    f = np.float32
    rows = []
    for n in range(101):
        level = f(n)/f(100)
        note = int(level*level*f(255))
        # The controller caches the unscaled base volume on note changes.
        cache = 75+int(np.sqrt(level)*f(30)) if note else 0
        step = 0
        gains = [0]*4
        if note and low <= note <= high:
            value = curve_value(d, layer, 0, note)
            require(0 <= value < 128, 'invalid auxiliary velocity')
            gain = d[velocities+value]
            pitch = min(6143, max(0, curve_value(d, layer, 4, note)))
            multiplier = 1024 | pitch_table[pitch%384]
            octave = pitch//384 - 8
            hz = multiplier << octave if octave >= 0 else multiplier >> -octave
            step = round(16384*hz/1024*44100*.5*1064/16777216)
            for i, (vol, tune) in enumerate(((.96,.90), (.97,.94), (.99,.97), (1.02,1))):
                volume = int(f(cache)*f(vol)*f(tune))
                amp = gain*volume*2 >> 8
                amp = (amp + bool(amp))*254 >> 8
                total = ((amp+1)^255) >> 1 if amp else 255
                gains[i] = round(256*2**(-min(255, total+attenuation)/16))
        rows.append((step, note, cache, *gains))

    raw = np.frombuffer(pcm, '<i2').astype(float)
    attack = resample(raw[:start], start//2)
    loop = resample(raw[start:end], (end-start)//2)
    guard = (max(row[0] for row in rows)*264+16383)//16384
    require(0 < guard <= len(loop), 'invalid auxiliary guard')
    samples = np.clip(np.rint(np.r_[attack, loop, loop[:guard]]/256), -128, 127).astype('i1')

    def vector(decl, values):
        body = ''.join('    '+','.join(map(str, values[i:i+24]))+',\n'
                       for i in range(0, len(values), 24))
        return 'static const '+decl+'={\n'+body+'};\n'

    header = ('// Generated from PACK10, channel 3 and sound22/families.csv.\n'
              + vector('u16 boostMode23[ROWS22]', modes)
              + 'static const struct {u16 step; u8 note,cache,gain[4];} boostData23[101]={\n'
              + ''.join('    {%d,%d,%d,{%d,%d,%d,%d}},\n' % row for row in rows)
              + '};\n'
              + 'enum { BOOST_END23=%d, BOOST_LOOP23=%d };\n' % (end//2, len(loop))
              + vector('pcm8 boostPCM23[]', samples))
    return header.encode('ascii')
