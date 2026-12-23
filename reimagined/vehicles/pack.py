"""Compress the player and preview banks, verifying all 1,855 poses."""
import struct
from pathlib import Path
from player32.pack import player


def blocks(b,n):
    assert len(b)%n==0
    return [b[i:i+n] for i in range(0,len(b),n)]


class Pack:
    paths={'playerWords20':'build/player20.tiles', 'playerArt20':'build/player20.ids',
           'preview20':'garage/preview/preview.bin'}

    def __init__(self):
        self.root = Path.cwd()
        self.target = self.root/'build/p23'
        self.target.mkdir(parents=True, exist_ok=True)
        self.stats = []

    def take(self, key):
        return (self.root/self.paths[key]).read_bytes()

    def emit(self, key, data):
        (self.target/(key+'.bin')).write_bytes(data)

    def preview(self):
        src=self.take('preview20')
        start=36;end=start+35*144*80
        assert len(src)==end+181*512
        packed=bytearray(src[:start]+src[end:])
        offsets=[];pixels=bytearray()
        for row in blocks(src[start:end],144):
            first=len(row)-len(row.lstrip(b'\x00'))
            live=row.strip(b'\x00')
            assert len(live)<=144
            offsets.append((len(pixels),first,first+len(live)))
            pixels.extend(live)
        check=bytearray()
        for pos,lo,hi in offsets:
            packed+=struct.pack('<IBBxx',pos,lo,hi)
        rows=packed[start+181*512:]
        for pos,lo,hi in struct.iter_unpack('<IBBxx',rows):
            check+=bytes(lo)+pixels[pos:pos+hi-lo]+bytes(144-hi)
        assert packed[:36]+check+packed[36:36+181*512]==src
        packed+=pixels
        self.emit('preview20',packed)
        self.stats.append(['preview',len(src),len(packed)])


if __name__=='__main__':
    p=Pack()
    player(p)
    p.preview()
