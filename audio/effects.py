"""Read GDS-0033 DTPK banks, ICS layers and dry 16-bit effects."""
import math
import struct
import zlib

import numpy as np
from scipy.signal import resample


def require(test, what):
    if not test:
        raise ValueError(what)


def u32(data, pos):
    return struct.unpack_from("<I", data, pos)[0]


def u16(data, pos):
    return struct.unpack_from("<H", data, pos)[0]


class Bank:
    """DTPK layout from Native/src/original_menu_audio.cpp and original_ics_audio.cpp."""
    def __init__(self, path):
        self.path = path
        archive = path.read_bytes()
        require(archive.startswith(b"NMZIP") and len(archive) > 32, str(path))
        size = u32(archive, 28)
        require(0 < size <= 8 * 1024 * 1024, "DTPK byte count")
        decoder = zlib.decompressobj()
        d = self.data = decoder.decompress(archive[32:], size + 1)
        require(decoder.eof and len(d) == size, "DTPK decompression failed")
        self.read_table()

    @classmethod
    def from_dtpk(cls, path):
        bank = cls.__new__(cls)
        bank.path = path
        bank.data = path.read_bytes()
        bank.read_table()
        return bank

    def read_table(self):
        d, path = self.data, self.path
        require(d[:4] == b"DTPK" and u32(d, 8) == len(d), str(path))
        self.seq, self.pb, self.ics, _, self.st = struct.unpack_from("<5I", d, 0x2c)

    def sample(self, index, loop=False):
        require(0 <= index <= u32(self.data, self.st), "sample ID outside table")
        addr, lo, hi, flags, count = struct.unpack_from(
            "<IHHII", self.data, self.st + 4 + index * 16)
        require(addr >> 23 == (4 if loop else 0) and not flags and not count % 2,
                "expected mono PCM16")
        addr &= 0x7fffff
        require(addr + count <= len(self.data) and 0 <= lo < hi < count // 2,
                "invalid sample extent")
        return self.data[addr:addr + count], lo, hi

    def playback(self, pb):
        pos = self.pb + 80 + 64 * pb
        require(self.pb and pb <= u32(self.data, self.pb + 16)
                and pos + 64 <= self.st and self.data[pos] == pb, "playback ID")
        index = self.data[pos + 2]
        code = struct.unpack_from(">H", self.data, pos + 10)[0]
        rate = {0: 44100, 0xf400: 22050, 0xe800: 11025}[code]
        return index, rate, self.sample(index)[0]

    def sequence(self, bank, cue):
        # OriginalSfxSequence's DF events carry the delay until the next event.
        d, s = self.data, self.seq
        require(s and u32(d, s) < 256, "sequence table")
        for i in range(u32(d, s) + 1):
            p = s + 4 + i * 4
            if d[p + 2:p + 4] == bytes((bank, 0xa9)):
                group = s + u16(d, p)
                break
        else:
            raise ValueError("missing sound group")
        require(cue <= u32(d, group), "cue index")
        at = s + u32(d, group + 4 + 4 * cue)
        require(d[at] == 0xc0, "sequence header")
        at += 1
        tick = status = 0
        events = []
        for _ in range(256):
            if d[at] == 255 and events:
                return events
            if d[at] & 128:
                status = d[at]
                at += 1
            pb, volume, tail = d[at:at + 3]
            at += 3
            require(status == 0xdf and pb < 128 and volume < 128 and tail in (0, 128),
                    "unsupported sequence event")
            events.append((tick, pb, volume))
            if not tail:
                delay = d[at]
                at += 1
                if delay & 128:
                    delay = ((delay & 127) << 7) | d[at]
                    at += 1
                tick += delay
        raise ValueError("sequence not terminated")


def curve_value(d, pos, control, key):
    # OriginalIcsLayer::evaluate. Keys on a boundary belong to the previous segment.
    n, offset = d[pos + 12 + 2*control:pos + 14 + 2*control]
    pitch = control == 4
    stride = 6 if pitch else 4
    require(n and 12 + offset + n * stride <= d[pos], "ICS segment length")
    first = d[pos + 4]
    for i in range(n):
        p = pos + 12 + offset + stride*i
        end = d[p]
        if key <= end or i == n - 1:
            base = u16(d, p+2) if pitch else d[p+1]
            slope, = struct.unpack_from("<h", d, p + stride - 2)
            return base + ((slope * (key - first)) >> 8)
        first = end + 1


def engine_layers(root, image, write):
    # Stock Trueno, family 0. Program 0 is the RPM bed and 1 follows load.
    def word(addr):
        require(0x0c020000 <= addr <= 0x0c020000 + len(image) - 4, "control address")
        return u32(image, addr - 0x0c020000)

    a = word(0x0c2fba84) - 0x0c020000
    descriptor = word(0x0c2fb3d4)
    params = [word(descriptor + i*24 + 4) for i in range(2)]
    limits = [word(param + 20) for param in params]
    curves = [struct.unpack_from("<4i3f", image, a + i*28) for i in range(4)]
    max_rpm, = struct.unpack_from("<f", image, 0x23cd08)
    require(1200 < max_rpm <= 20000, "invalid RPM scale")
    driver = (root / "binary" / "AICADRV.bin").read_bytes()
    pitch_table = [u16(driver, 0x80b4 + j*4) for j in range(384)]

    bank = Bank(root / "sound" / "pack" / "PACK4.bin.nz")
    programs = [word(param) & 255 for param in params]
    stock_layers(write, curves, max_rpm, limits, programs, pitch_table, bank)


def stock_layers(write, curves, max_rpm, limits, programs, pitch_table, bank):
    def evaluate(i, x):
        scale, mode, _, _, a, b, c = curves[i]
        return int(scale * (a + b*x + c * (0, x*x, x*x*x, math.sqrt(x))[mode]))

    def stationary(channel, rpm):
        x = min(1., max(0., (rpm - 800) / (max_rpm - 1200)))
        key = int(evaluate(channel*2, x if channel else max(.1, x))
                  * (.97 if channel else .9))
        if channel and x < .05:
            key = 2
        return max(2, 255 if key >= limits[channel] else key)

    d = bank.data
    for channel in range(2):
        program = programs[channel]
        require(program == channel and program <= u32(d, bank.ics),
                "unexpected AE86 engine assignment")
        pos = bank.ics + u32(d, bank.ics + 4 + program*4)
        require(d[pos] + 1 == 6, "unexpected engine layer count")
        pos += 8
        for layer in range(6):
            index = u16(d, pos+2) - 256
            low, high = d[pos+4:pos+6]
            pcm, lo, hi = bank.sample(index, loop=True)
            # Choose an RPM inside the strongest portion of the layer. The first
            # bed layer is used by decay/transients only, not steady acceleration.
            steady = [(rpm, stationary(channel, rpm)) for rpm in range(800, int(max_rpm)+1, 10)]
            active = [(rpm, k) for rpm,k in steady if low <= k <= high]
            middle = (low + high) / 2
            rpm, key = min(active, key=lambda item: abs(item[1]-middle)) if active else (800, int(middle))

            def play_rate(k):
                pitch = min(6143, max(0, curve_value(d, pos, 4, k)))
                step = 1024 | pitch_table[pitch % 384]
                octv = pitch // 384 - 8
                step = step << octv if octv >= 0 else step >> -octv
                return round(44100 * step / 1024)

            rate = play_rate(key)
            if channel or layer:
                write(f"engine_{channel}_{layer}", pcm[lo*2:hi*2], rate,
                      bank, sample=index, rpm=rpm)
            pos += d[pos]


def extract(root):
    base = root / "sound" / "pack"
    image = (root.parent.parent / "idas3_main_0C020000.bin").read_bytes()
    require(len(image) == 4194304, "wrong program size")
    commands = [u32(image, 0x2fec7c + 12*i) for i in range(2)]
    return effect_sources(root, lambda pack: Bank(base / f"PACK{pack}.bin.nz"), commands,
                          lambda write: engine_layers(root, image, write))


def effect_sources(root, load_bank, commands, add_layers):
    files = {}

    def write(name, pcm, rate, bank, **meta):
        require(pcm and len(pcm)%2 == 0 and rate > 0, "invalid output")
        files[name] = (pcm, rate, dict(source=bank.path.relative_to(root).as_posix(), **meta))

    # Menu cue IDs, road wall touch, vehicle/body contact variants, start and refill.
    for pack, cues in (
        (21, {2:"change",3:"confirm",8:"back",5:"result_count"}),
        (22, {2:"impact",1:"impact_body",4:"impact_alt"}),
        (24, {2:"count",3:"go",1:"refill"}),
    ):
        bank = load_bank(pack)
        for cue,name in cues.items():
            events = bank.sequence(pack-20, cue)
            require(len(events)==1 and events[0][0]==0, "expected a one-shot")
            _, playback, volume = events[0]
            index, rate, pcm = bank.playback(playback)
            write(name, pcm, rate, bank, cue=cue, playback=playback, sample=index,
                  gain=round(volume/127,6))

    # Dry asphalt variants. At native 22050 Hz each 44-frame sequencer tick
    # is exactly 22 samples. All playback IDs are distinct in both cues.
    skid = load_bank(23)
    for cue, name in enumerate(("skid", "skid_alt")):
        command = commands[cue]
        require(command & 65535 == 0x3a9, "skid command")
        track = []
        records = []
        for tick, pb, volume in skid.sequence(3, command >> 16):
            index, rate, pcm = skid.playback(pb)
            require(rate==22050, "skid sample rate")
            frames = len(pcm)//2
            start = tick*22
            track.extend([0]*max(0, start+frames-len(track)))
            for j,(v,) in enumerate(struct.iter_unpack("<h",pcm)):
                track[start+j] += int(v*volume/127)
            records.append(dict(tick=tick, playback=pb, sample=index, volume=volume))
        # Preserve levels if possible. Keep headroom for overlapping tails.
        scale = max(1., max(map(abs,track))/32767.)
        data = struct.pack("<%dh"%len(track), *(round(x/scale) for x in track))
        write(name, data, 22050, skid, cue=cue, events=records, gain=scale)

    add_layers(write)
    return files


def engine_samples(root):
    return engine_pcm(lambda pack: Bank(root / "sound" / "pack" / f"PACK{pack}.bin.nz"))


def engine_pcm(load_bank):
    """Build R30 compact PCM with the slot order referenced by the R22 mixer."""
    # First/last slot per original bank. PACK11 was added after the R21 slots
    # and shares PCM with other banks. Keep silent slots to preserve indices.
    ranges = [(1,3,11), (2,2,11), (3,0,11), (4,1,11), (5,1,11), (6,0,11),
              (7,0,11), (8,2,10), (9,0,11), (12,1,11), (13,0,11), (14,0,11),
              (11,0,11)]
    unused = {(3,0), (9,0), (12,1), (11,0)}
    output = bytearray()
    loops, cache, meta = [], {}, {}
    for pack, start, stop in ranges:
        bank = load_bank(pack)
        for index in range(start, stop + 1):
            if pack in (8,11) and index == 7:
                continue
            pcm, lo, hi = bank.sample(index, loop=True)
            raw = pcm[lo*2:hi*2]
            if pack == 11:
                require(raw in cache, "unmatched PACK11 alias")
                offset, length, scale, rms = cache[raw]
            else:
                x = np.frombuffer(raw, "<i2").astype(float)
                require(len(x) > 1024, "unexpected short engine loop")
                y = resample(x - x.mean(), len(x)//2)
                data = np.clip(np.rint(y/256), -128, 127).astype("i1")
                scale, rms = len(data)/len(x), float(data.std())
                if (pack, index) in unused:
                    offset = length = 0
                else:
                    offset, length = len(output), len(data)
                    output.extend(data.tobytes())
                cache[raw] = offset, length, scale, rms
            meta[pack*256+index] = len(loops), scale, rms
            require((length == 0) == ((pack, index) in unused), "unexpected silent slot")
            loops.append((offset, length, pack*256+index))
    require(len(loops) == 143, "unexpected mixer slot count")
    header = ("// PACK11 aliases verified on decoded 16-bit source loops.\n"
              "static const struct {unsigned offset; u16 length, source;} loops21[]={\n"
              + "".join("    {%d,%d,%d},\n" % row for row in loops) + "};\n")
    return output, header.encode("ascii"), meta
