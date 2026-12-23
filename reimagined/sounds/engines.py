"""Read the PC resources consumed by original_engine_{control,playback}.cpp."""
import struct

from audio import convert, effects, voices
from audio.effects import require


class Engines:
    def __init__(self, root):
        self.root = root
        directory = root/'continuous'
        self.controls = (directory/'control.bin').read_bytes()
        self.groups = (directory/'selections.bin').read_bytes()
        self.pitch = struct.unpack('<384H', (directory/'pitch_table.bin').read_bytes())
        require(self.controls[:12] == struct.pack('<8sI', b'IDEC0001', 36)
                and len(self.controls) == 12+36*124+12, 'Unexpected PC engine controls')
        require(self.groups[:12] == struct.pack('<8sI', b'IDES0001', 36)
                and len(self.groups) == 12+36*24+8, 'Unexpected PC engine selections')
        self.backfire = struct.unpack_from('<3I', self.controls, -12)
        require(max(self.backfire)<65536, 'Invalid backfire pattern')
        self.auxiliary, self.instrument = struct.unpack_from('<2I', self.groups, -8)
        require(self.auxiliary == 10, 'Unexpected boost bank')

    def bank(self, pack):
        folder = 'continuous' if pack < 20 else 'menu' if pack == 21 else 'race'
        return effects.Bank.from_dtpk(self.root/folder/f'PACK{pack}.dtpk')

    def family(self, i):
        offset = 12+124*i
        curves = [struct.unpack_from('<4i3f', self.controls, offset+j*28) for j in range(4)]
        maximum, a, b = struct.unpack_from('<fii', self.controls, offset+112)
        require(1200 < maximum <= 20000, 'Invalid maximum RPM')
        channels = []
        for j in range(2):
            bank, instrument, _ = struct.unpack_from('<3I', self.groups, 12+24*i+j*12)
            channels.append((bank, instrument & 255))
        return curves, maximum, (a,b), channels

    def produce(self):
        pcm, loops, meta = effects.engine_pcm(self.bank)
        engine_map, layout = voices.voice_map(meta, self.pitch, self.family, self.bank)
        boost = voices.boost_channel(self.bank(self.auxiliary), self.instrument & 255,
                                    self.pitch, [self.family(i)[1] for i in range(36)])
        return {
            'build/s30/engineSamples21.bin': pcm, 'build/s30/loops.h': loops,
            'sound22/voices.bin': engine_map, 'sound22/layout.h': layout,
            'boost23/data.h': boost,
        }

    def stock_layers(self, write):
        curves, maximum, limits, channels = self.family(0)
        require(all(bank == 4 for bank, _ in channels), 'Unexpected stock engine')
        effects.stock_layers(write, curves, maximum, limits, [n for _, n in channels],
                             self.pitch, self.bank(4))

    def sound_effects(self):
        skid = (self.root/'race/skid_cues.bin').read_bytes()
        require(skid[:12] == struct.pack('<8sI', b'IDSK0001', 6), 'Unexpected skid data')
        commands = struct.unpack_from('<6I', skid, 12)
        sources = effects.effect_sources(self.root, self.bank, commands, self.stock_layers)
        return convert.pack_effects(sources)
