"""Build vegetation edge and palette tables on a staged copy."""

from .shoulder82 import decode, ROW, OBJBYTES
import re, json
import numpy as np


def compact(stage):
    data = (stage / "build/tree58.h").read_text()
    values = np.fromstring(
        data.split("char seam58[]")[1].split("{")[1].split("}")[0].strip().rstrip(","),
        sep=",",
        dtype="i4",
    ).reshape(2, 65, 16, 8)
    short = values[:, :, 7, 0]
    # The terrain generator limits neighbouring bank samples to |slope|<=7.
    # Those weights cannot tie at .5 so integer rounding is exact.
    n = 0
    for a in range(65):
        for b in range(max(a - 7, 0), min(a + 8, 65)):
            for x in range(8):
                y = a + (((b - a) * (2 * x + 1) + 8) >> 4)
                assert np.array_equal(values[:, a, 7 + b - a, x], short[:, y])
                n += 2
    assert n == 14704, n
    return short


def quantize8(base, fog, fracs):
    # Preserve decreasing contrast after RGB555 rounding, especially
    # at night. Use a single sub-quantum rounding bias per channel and
    # ramp so that adjacent leaves cannot become speckled.
    from itertools import product

    offsets = np.array(list(product((0, -1, 1, -2, 2, -3, 3), repeat=3)))
    groups = []
    for f in fracs:
        target = base * (1 - f) + f * fog
        q = np.rint((target + offsets[:, None, :]) / 8).clip(0, 31).astype(int)
        rgb = q * 8
        luminance = rgb @ np.array([0.2126, 0.7152, 0.0722])
        sigma = luminance.std(1)
        span = np.ptp(luminance, axis=1)
        packed = q @ np.array([1, 32, 1024])
        unique = 1 + np.count_nonzero(np.diff(np.sort(packed, axis=1), axis=1), axis=1)
        error = np.square(rgb - target).sum((1, 2))
        groups.append((packed, sigma, span, unique, error))

    def allowed(a, b):
        return (
            (a[1][:, None] * 0.975 > b[1])
            & (a[2][:, None] >= b[2])
            & (a[3][:, None] >= 7)
            & (b[3] >= 7)
        )

    a, b, c = groups
    ab = allowed(a, b)
    bc = allowed(b, c)
    if ab[0, 0] and bc[0, 0]:
        choice = [0, 0, 0]
    else:
        left = np.where(ab, a[4][:, None], np.inf)
        right = np.where(bc, c[4], np.inf)
        costs = left.min(0) + b[4] + right.min(1)
        assert np.isfinite(costs.min()), [int(g[3].max()) for g in groups]
        j = int(costs.argmin())
        choice = [int(left[:, j].argmin()), j, int(right[j].argmin())]
    return [[0] + g[0][k].tolist() for g, k in zip(groups, choice)], dict(
        contrast=[round(float(g[1][k]), 3) for g, k in zip(groups, choice)],
        spans=[round(float(g[2][k]), 3) for g, k in zip(groups, choice)],
        bias=offsets[choice].tolist(),
    )


def palettes(stage):
    blob = (stage / "build/r17/world_actors.bin").read_bytes()
    ink = np.frombuffer((stage / "build/rain63.bin").read_bytes(), "<u2").reshape(16, 416)
    rgba = lambda x: ((x.astype(int)[:, None] >> [0, 5, 10]) & 31) * 8.0
    batch = []
    stats = []
    for bank in range(18):
        # Day & night per pair. Three 15-ink ramps, ordered highlight to shade.
        i = bank & ~1
        atlas = decode(blob, i, bank & 1)
        pal = np.frombuffer(atlas[OBJBYTES:], "<u2").reshape(-1, 16)
        sources = np.array([rgba(pal[k - 3, 1:]) for k in (3, 4, 11)])
        # Average in linear light to keep highlight detail. Preserve the
        # course's own mix of autumn, green and snow colours.
        base = np.sqrt(np.mean(sources * sources, axis=0))
        mean = base.mean(0)
        base = np.clip(mean + 1.09 * (base - mean), 0, 248)
        for wet in range(1 if i == 16 else 2):
            if wet:
                # Infer this course's rain colour from the existing dry/wet pair.
                wetpal = ink[bank, 208:].reshape(-1, 16)
                x = sources[:2].reshape(-1, 3)
                y = np.concatenate([rgba(wetpal[k, 1:]) for k in (0, 1)])
                a = np.clip(
                    np.sum((x - x.mean(0)) * (y - y.mean(0)))
                    / max(1, np.sum((x - x.mean(0)) ** 2)),
                    0.15,
                    0.93,
                )
                fog = np.clip((y.mean(0) - a * x.mean(0)) / (1 - a), 0, 248)
                fracs = [0.15, 0.305, 0.46] if not bank % 2 else [0.11, 0.25, 0.39]
            else:
                fog = np.array(
                    ([192, 206, 228] if i == 16 else [171, 190, 208])
                    if not bank % 2
                    else [52, 65, 90]
                )
                fracs = [0, 0.07, 0.17] if i != 16 else [0, 0.09, 0.20]
            ramps, metrics = quantize8(base, fog, fracs)
            batch.append(ramps)
            stats.append(
                dict(
                    bank=bank,
                    wet=wet,
                    farColor=fog.round().tolist(),
                    fractions=fracs,
                    inks=[len(set(t[1:])) for t in ramps],
                    **metrics,
                )
            )
    assert len(batch) == 34
    return batch, stats


def apply(stage):
    # The sampler checks the signed heights directly. All nonnegative
    # placements, including the previous 0x4000 marker, use ground contact.
    b = stage / "build"
    lines = [r for r in (b / "objects70/cards.h").read_text().splitlines() if r.startswith("{{")]
    cards = [[int(a) >> 12 for a in re.findall(r"\{\d+,\d+,(\d+)\}", r)] for r in lines]
    used = {3, 4, 11}
    stages = []
    for i in range(18):
        records = list(ROW.iter_unpack((b / ("objects70/obj%d.dat" % i)).read_bytes()))
        for m, s, t, h, y in records:
            if not h & 127:
                continue
            if t >= 170:
                assert set(cards[t]) <= used
            else:
                assert not used.intersection(cards[t]), (i, t)
        z = [y for m, s, t, h, y in records if t >= 170 and h & 127]
        stages.append(
            dict(
                course=i,
                count=len(z),
                verge=z.count(16384),
                raised=sum(0 < v < 16384 for v in z),
                level=z.count(0),
                below=sum(v < 0 for v in z),
            )
        )
    assert sum(s["raised"] for s in stages) == 4182
    assert sum(s["verge"] for s in stages) == 4562
    a = compact(stage)
    pal, stats = palettes(stage)

    def literal(x):
        return json.dumps(x, separators=(",", ":")).replace("[", "{").replace("]", "}")

    (b / "woods8.h").write_text(
        "static const u8 edge8[2][65]="
        + literal(a.tolist())
        + ";\nstatic const u16 forest8[34][3][16] __attribute__((aligned(4)))="
        + literal(pal)
        + ";\n"
    )
    (stage / "audit8.json").write_text(json.dumps(dict(placements=stages, ramps=stats), indent=2))
