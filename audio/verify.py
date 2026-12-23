"""Check an existing conversion. Optional private reference is read only for QA."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct

import numpy as np


def check(ok, error):
    if not ok:
        raise ValueError(error)


def digest(data):
    return hashlib.sha256(data).hexdigest()


# Checksums only. No audio supplied here is used to generate any output.
EXACT = {
    'build/s30/engineSamples21.bin': 'bbabdbc00de2c59d163efca4d0225a76db04bd822354ff18c151c1d9458f1366',
    'build/s30/loops.h': '56a40c9ee4ec1208c8dfc460ea07673abd5992e2fdcf5c6529d1a8f298f733ae',
    'sound22/voices.bin': '98cea24d0e734edbbfa5e6824cf8da38122968bce4f09de32cd46d076f18a33d',
    'sound22/layout.h': 'c0238395e6c640ecd5d70eb8a1da17ef5bf9eea71bb04124fc6d4b75c5538285',
    'build/title_v3/audio/effects.bin': '0ab3d3fba2f1b466fb22a6e5e137c1de18d2afef1fdc5a1c5b17e8f1c44211c6',
    'boost23/data.h': '01e7bb95a2010353e9211120af5b3979b109179cf20cbb2e3d639beb2753cba2',
    'audio27/result.bin': '5f4293ebe3422d987c6d345b5846add9b7ff9b685710de80e5eddc5a32263255',
    'audio27/data.h': '4b09e058f4bdb784901411b6c2fa8751f4bf7f677d42a772e83f9ecafd7142b5',
    'clear25/music.bin': '2c8811e7179224a0a14587612230504833844c92ec2a340f3c55e90999753e65',
    'clear25/music.h': '5b62742a3b5b37229db6091701127170a833e489ccd7282b6da56468b9e07455',
    'chime53/chime.bin': '5aff43409a0762254c30d1369434172733882766a85917ff3b0a0597eb8dde08',
    'chime53/length.h': '80c28a831018398643dfc3df61d418eb733cb999cabb9cfe1be837775511722d',
    'build/title_v3/audio/LOSE.dpcm': '8c28340934e46f396019f7417b4756ebf7dff40f0283943af4d3b8f0829829c9',
    'build/title_v3/audio/TIMEUP.dpcm': 'b0e69c73999d8e2af877c13d90e1cbb1eeb160d0cd4d8f6419c6a0e0ffcd86a9',
    'build/title_v3/audio/cues24.pcm': '710cb2025a0d19b824fc9cb870476286df547df386e66d8142e4b13346f283c2',
}
SONGS = 'build/title_v3/audio/streams.bin'
STREAM_SHA = '10c5a8915c2205b8cb91583d44a9e13aead755f5daf6ea06f555e746be9b013c'


def check_cues(folder, reference):
    """Decode the reference only in memory for comparison. Write no game files."""
    data = (reference/'cues24/data.bin').read_bytes()
    with (reference/'build/s31/audioBank.bin').open('rb') as f:
        table = struct.unpack('<14336I', f.read(7*2048*4))
    at = 0
    for label in ('LOSE', 'TIMEUP'):
        raw = (folder/(label+'.dpcm')).read_bytes()
        check(len(raw) % 24 == 0, 'cue packet alignment')
        at += -at % 4
        state, = struct.unpack_from('<I', data, at)
        at += 4
        carry = 0
        for packet in range(0, len(raw), 24):
            context = 4
            for j in range(24):
                entry = table[context*2048+(state&2047)]
                state = (state>>11)*(entry&4095) + ((entry>>12)&4095)
                while state < 1<<23:
                    check(at < len(data), 'truncated reference cue')
                    state = (state << 8) | data[at]
                    at += 1
                value = entry >> 24
                if j == 1:
                    value = carry = (value+carry)&255
                check(value == raw[packet+j], 'decoded reference cue mismatch')
                context = 5 if j == 0 else 0 if j == 1 else value>>6
        check(state == 1<<23, 'invalid final cue state')
    check(data[at:] == (folder/'cues24.pcm').read_bytes(), 'reference cue effects')
    print('LOSE, TIMEUP and dry cue effects identical to decoded R75')


def verify(output, reference=None):
    folder = output/'build/title_v3/audio'
    index = json.loads((folder/'components.json').read_text(encoding='utf-8'))
    for name in [*EXACT, SONGS]:
        data = (output/name).read_bytes()
        computed = digest(data)
        check(index['files'][name] == dict(bytes=len(data), sha256=computed), name + ' damaged')
        if name in EXACT:
            check(computed == EXACT[name], name + ' differs from R75')
        print(name, computed)
    scores, fx = index['streams'], index['effects']
    check(len(scores) == 13 and len(fx) == 23, 'wrong entry counts')
    streams = (folder/'streams.bin').read_bytes()
    effects = (folder/'effects.bin').read_bytes()
    check(len(streams) == 15073728 and len(effects) == 410960, 'incorrect audio span')
    for payload, items in ((streams, scores), (effects, fx)):
        at = 0
        for item in items:
            n = item.get('samples', item.get('bytes'))
            check(item['offset'] == at and n > 0 and at+n <= len(payload), 'clip extent')
            check(digest(payload[at:at+n]) == item['sha256'], 'clip digest')
            if 'packets' in item:
                check(item['packets']*24 == n and 0 <= item['loop'] <= item['packets'], 'music span')
                check(all(payload[at+1:at+n:24]), 'zero ADPCM step')
            at += n
            check(not any(payload[at:at+(-at % 4)]), 'bad padding')
            at += -at % 4
        check(at == len(payload), 'trailing bytes')
    matched = digest(streams) == STREAM_SHA
    print('R75 stream bank byte-identical:', matched)
    if reference:
        src = reference/'build/title_v3/audio'
        raw = (src/'audio.bin').read_bytes()
        table = [tuple(map(int, triple)) for triple in
                 re.findall(r'\{(\d+),(\d+),(\d+)\}', (src/'bank.h').read_text())]
        check(len(table) == 39, 'wrong reference bank')
        first, last = table[3][0], table[16][0]
        check(digest(raw[first:last]) == STREAM_SHA and raw[last:] == effects,
              'incorrect reference or effect mismatch')
        check([(s['offset']+first, s['packets'], s['loop']) for s in scores] == table[3:16],
              'stream offsets or loop points changed')
        check([(f['offset']+last, f['samples'], f.get('rpm', 0)) for f in fx] == table[16:],
              'effect metadata changed')
        check_cues(folder, reference)
        for path in EXACT:
            if not path.startswith('build/title_v3/audio/'):
                check((output/path).read_bytes() == (reference/path).read_bytes(), path)
        changes = np.frombuffer(streams, 'u1') != np.frombuffer(raw[first:last], 'u1')
        exact = 0
        for s in scores:
            pos = s['offset']
            diff = int(changes[pos:pos+s['bytes']].sum())
            exact += diff == 0
            print(s['source'], diff, 'different bytes')
        print(exact, 'exact streams of 13,', int(changes.sum()), 'different bytes in',
              int(changes.reshape(-1, 24).any(axis=1).sum()), 'packets')
    return matched


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('output', type=Path)
    cli.add_argument('--reference', type=Path, help='Optional original Tour tree, QA only')
    cli.add_argument('--strict', action='store_true', help='Fail on any stream byte difference')
    args = cli.parse_args()
    same = verify(args.output, args.reference)
    if args.strict and not same:
        raise SystemExit('R75 stream bytes differ')
