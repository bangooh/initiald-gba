"""Generate lens-dependent ARM tables inside the private link directory."""
import hashlib
import struct


def _braces(values):
    return '{' + ','.join(map(str, values)) + '}'


def _emit(path, sections, expected):
    text = '// Generated for the two stock lenses. See bake.py.\n'
    for declaration, values in sections:
        text += 'static const ' + declaration + '=' + _braces(values) + ';\n'
    data = text.encode('ascii')
    if hashlib.sha256(data).hexdigest() != expected:
        raise ValueError('Projection table mismatch for ' + path.parent.name)
    with path.open('xb') as output:
        output.write(data)


def generate(work):
    """Read the two inputs already verified against r75.csv by rom.stage."""
    lens = (work / 'build/tour/lens.dat').read_bytes()
    depth = (work / 'build/race16/beamDepth.dat').read_bytes()
    if len(lens) != 112 * 24 or len(depth) != 2048:
        raise ValueError('Invalid lens or headlight table length')

    def sample(front, row):
        return struct.unpack_from('<4h', lens, 24 * row + 16 * front)

    rays, ends = [], []
    for view in range(6):
        mode, front = divmod(view, 2)

        # Per lens depth in Q8 metres and vertical focal length / Z in Q9.
        # The first transform is indexed by r=0 for horizon+1.
        end = 3 if mode == 1 else (44 if front else 40)
        table = ['{0}'] * 3
        for row in range(3, end + 1):
            _, tex, scale, _ = sample(front, row)
            table.append(_braces(((tex * 32 + 2) // 5,
                                  round((row+1)*512/(0.98 if front else 1.68)))))
        rays.append(_braces(table))
        ends.append(end)
    if ends != [40, 44, 3, 3, 40, 44]:
        raise ValueError('Unexpected projection range')

    beams, skies = [], []
    for front in (0, 1):
        table = ['{0}'] * 3
        for row in range(3, 96):
            _, tex, scale, fade = sample(front, row)
            d = tex + 40 * front
            beam = depth[1024 * front + d] + 1 if 0 <= d < 1024 else 0
            table.append(_braces((beam, scale * 19 >> 10, 256 if front else fade)))
        beams.append(_braces(table))
        step = 65536 // (84 if front else 80)
        bands = []
        for drop in range(19):
            def sky(y):
                level_y = max(0, y - drop)
                return (min(level_y * step >> 10, 21 + (level_y >> 1), 63) - y) & 255
            bands.append(_braces(sky(y) for y in range(160)))
        skies.append(_braces(bands))

    inv = [0] + [4096 // i for i in range(1, 64)]
    _emit(work / 'hill1/optics.h',
          [('HillRay bakedRay[6][48]', rays), ('u8 bakedEnd[6]', ends),
           ('u16 hillInv[64]', inv)],
          'b7ac1f54fd0152fc90479dacd0f0270281736e7fe4e4c7a11db302c356abfb83')
    _emit(work / 'race16/optics.h',
          [('i16 beamLookup[2][96][3]', beams), ('u8 skyLookup[2][19][160]', skies)],
          '1ea37439bbbde1228b400f39f6f2d013a3da8475f74c5db25959c097277113e5')

