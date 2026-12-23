"""GBA BIOS type 0x10, little endian, independent aligned WRAM blocks."""
from collections import defaultdict, deque
import struct


def encode(b):
    assert 0<len(b) <= 4096 and len(b)%4 == 0
    out = bytearray(struct.pack('<I', 16+256*len(b)))
    index = defaultdict(lambda:deque(maxlen=32))
    i = 0
    while i<len(b):
        tag = len(out)
        out.append(0)
        for j in range(7, -1, -1):
            if i >= len(b):
                break
            n = 1
            end = min(len(b)-i, 18)
            for p in reversed(index[b[i:i+3]]):
                if n == end:
                    break
                if b[p+n] != b[i+n]:
                    continue
                k = 3
                while k<end and b[p+k] == b[i+k]:
                    k += 1
                if k>n:
                    n = k
                    dist = i-p
            if n >= 3:
                out[tag] |= 1<<j
                out.extend(struct.pack('>H', ((n-3)<<12)|(dist-1)))
            else:
                out.append(b[i])
            for a in range(i, i+n):
                index[b[a:a+3]].append(a)
            i += n
    out.extend(bytes(-len(out)%4))
    return bytes(out)


def decode(b):
    assert b[0] == 16
    size = int.from_bytes(b[1:4], 'little')
    i = 4
    o = bytearray()
    while len(o)<size:
        bits = b[i]
        i += 1
        for j in range(7, -1, -1):
            if len(o) >= size:
                break
            if bits>>j&1:
                x = (b[i]<<8)+b[i+1]
                i += 2
                for _ in range((x>>12)+3):
                    o.append(o[-1-(x&4095)])
            else:
                o.append(b[i])
                i += 1
    return bytes(o)


def pack(b, size):
    assert len(b)%size == 0
    chunks = [b[base+j:base+min(j+4096, size)] for base in range(0, len(b), size) for j in range(0, size, 4096)]
    offsets = []
    buf = bytearray(4*len(chunks))
    d = {}
    for raw in chunks:
        if raw not in d:
            d[raw] = len(buf)
            enc = encode(raw)
            assert decode(enc) == raw
            buf += enc
        offsets.append(d[raw])
    struct.pack_into('<%dI'%len(offsets), buf, 0, *offsets)
    return buf
