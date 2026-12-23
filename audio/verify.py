"""Check an existing conversion. Optional private reference is read only for QA."""
import argparse
import hashlib
import json
from pathlib import Path
import re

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
}
SONGS = 'build/title_v3/audio/streams.bin'
STREAM_SHA = '10c5a8915c2205b8cb91583d44a9e13aead755f5daf6ea06f555e746be9b013c'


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
        for path in EXACT:
            if not path.endswith('effects.bin'):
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
