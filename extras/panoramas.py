"""Three looping 512px strips along the descent, all looking at the same sky."""
from math import sin
from random import Random

from .panorama import W, H, panorama


def _colour(s):
    return tuple(round(round(c * 31 / 255) * 255 / 31) for c in bytes.fromhex(s))


def _horizon(knots):
    """Periodic polyline across the full 512px camera rotation."""
    assert knots[0][0] == 0 and knots[-1] == (W, knots[0][1])
    return [round(y + (z - y) * (i - x) / (u - x))
            for (x, y), (u, z) in zip(knots, knots[1:]) for i in range(x, u)]


def _sunward(x):
    return 1 if (158 - x) % W < W // 2 else -1


class _Valley:
    def __init__(self, upper, seed):
        self.im = upper.copy()
        self.p = self.im.load()
        self.rng = Random(seed)

    def bar(self, x, y, width, colour):
        for k in range(x, x + width):
            self.p[k % W, y] = colour

    def ridge(self, knots, dark, light, roughness=0.18):
        rng = self.rng
        base = _horizon(knots)
        shade, rim = _colour(dark), _colour(light)
        for x, level in enumerate(base):
            y = level + (rng.choice((-1, 1)) if rng.random() < roughness else 0)
            d = _sunward(x)
            slope = base[(x + d * 5) % W] - base[(x - d * 4) % W]
            edge = min(5, round(slope * .7 + rng.uniform(-1.5, 1)))
            for j in range(y, H):
                self.p[x, j] = rim if j - y < edge else shade
        return base

    def mist(self, x, y, w, h, colour):
        """Thin wind-swept layers of valley fog, broken into a few pixel clusters."""
        shade = _colour(colour)
        phase = self.rng.uniform(0, 6)
        for i in range(w):
            height = round((1 - abs(i * 2 / w - 1)**2) * h *
                           (.65 + .19 * sin(i * .16 + phase) + .15 * sin(i * .4)))
            for j in range(height):
                self.p[(x + i) % W, y - j] = shade
        self.bar(x + w // 2, y + 1, w // 3, shade)
        self.bar(x + w - 4, y - 1, 9, shade)
        self.bar(x - 5, y, 7, shade)

    def firs(self, base, max_height, dark, highlight):
        """Thin conifers on a ridge. Branch tips catch the sun on only one side."""
        rng = self.rng
        trunk, edge = _colour(dark), _colour(highlight)
        for x in range(0, W, max(2, max_height // 4)):
            d = _sunward(x)
            h = rng.randint(max_height // 3, max_height)
            y = base[x] - h
            for j in range(h + 2):
                r = max(0, (j + (2 if j % 3 == 0 else 0)) // 5)
                self.bar(x - r, y + j, r * 2 + 1, trunk)
                if r and j % 3 == 0 and rng.randrange(3):
                    self.p[(x + d * r) % W, y + j] = edge

    def lights(self, x, y, count):
        lamps = [_colour(c) for c in ('ffbd73', 'ff965a', 'bf6074', 'ed7a63', 'ffec9d')]
        for i in range(count):
            if self.rng.random() < .8:
                self.p[(x + i * 2) % W, y + round(1.5 * sin(i * .4))] = self.rng.choice(lamps)

    def steam(self, x, y):
        """Faint plumes curling up from the hot springs, then blowing to the right."""
        purple, peach, rose = map(_colour, ('99557c', 'ffaf84', 'd27b88'))
        for j, (drift, width) in enumerate(((0, 1), (0, 2), (-1, 2), (-1, 3),
                                            (0, 3), (2, 2), (2, 3), (1, 5),
                                            (1, 7), (3, 5), (6, 5), (7, 8))):
            self.bar(x + drift, y - j, width, purple if j < 5 else rose)
            if j in (2, 3, 4, 5):
                self.p[(x + drift) % W, y - j] = rose
            if j in (8, 9, 11):
                self.bar(x + drift + width // 3, y - j, width // 2, peach)

    def inn(self, x, y, rooms, floors, tiled_roof=False):
        """A stepped onsen inn. y is the top of the uppermost occupied floor."""
        rng = self.rng
        dark, eaves, timber, wall, side, trim, dim, amber, gold, white = map(
            _colour, '211d38 34304c 4c3250 915465 603859 c3746b a94746 ff873e ffc05a ffe895'.split())
        span = rooms * 3 + 1
        end = x + span
        for k in range(y, y + floors * 4 + 6):
            self.bar(x, k, span + 4, dark)
        self.bar(x + 1, y - 2, span + 2, eaves)
        self.bar(x - 1, y - 1, span + 6, dark)
        self.bar(x, y - 2, span + 2, trim)
        if tiled_roof:
            # Curved eaves with a lit ridge.
            for j in range(4):
                self.bar(x + j - 2, y - 2 - j, span + 8 - j * 2, eaves if j else dark)
            self.bar(x + 2, y - 6, span, trim)
            self.bar(x + 2, y - 5, span, timber)
            for tip in (x - 2, end + 4):
                self.bar(tip, y - 3, 2, trim)
            if rooms >= 6:
                centre = x + span // 2 + 1
                for j in range(5):
                    self.bar(centre - j, y - 6 + j, 2 * j + 1, trim)
                    if j:
                        self.bar(centre - j + 1, y - 6 + j, 2 * j - 1, timber)
                self.bar(centre - 1, y - 3, 3, gold)
        else:
            self.bar(x + 1, y - 4, 5, eaves)
            self.bar(x + 2, y - 3, 5, timber)
            self.bar(x + 2, y - 4, 3, trim)
        for j in range(floors):
            k = y + j * 4
            self.bar(x, k, span, wall)
            self.bar(x, k + 1, span, timber)
            self.bar(x, k + 2, span, side)
            self.bar(end, k, 4, side)
            self.bar(end, k + 1, 4, timber)
            self.bar(end + 1, k, 1, rng.choice((amber, dim, eaves)))
            self.bar(x - 1, k + 2, span + 2, trim)
            for u in range(rooms):
                a = x + 1 + 3 * u
                tint = rng.choice((dim, amber, amber, gold, white, dark))
                self.bar(a, k, 2, tint)
                self.bar(a, k + 1, 2, amber if tint in (white, gold) else tint)
            self.bar(x - 1, k + 3, span + 6, dark)
        if not tiled_roof and floors >= 3:
            for k in range(y - 2, y + 8):
                self.bar(end + 1, k, 3, dim)
                if k % 2 == 0:
                    self.p[end + 2, k] = white


def _middle(upper):
    scene = _Valley(upper, 0xA165)
    # Use the same sun, silhouettes of the distant peaks and cloud coordinates.
    # Warmer haze below the cloud deck separates the next two spurs.
    warmer = {_colour(k): _colour(v) for k, v in (
        ('804a93', '804686'), ('9c4e91', 'a94777'), ('b9548a', 'c7506d'),
        ('d85d80', 'e7595a'), ('ee7078', 'f56c55'), ('f78574', 'ff805a'),
        ('ca6578', 'dd6862'), ('e77d70', 'ee805e'), ('9c5278', 'b85461'),
        ('b95c73', 'd96261'), ('875080', '9c4a6a'), ('99527b', 'b05470'),
        ('9e4a6b', 'bf545a'), ('b6556c', 'ce656b'))}
    for x in range(W):
        for y in range(45):
            tone = scene.p[x, y]
            # The original hilltop trees are now seen through red valley haze.
            scene.p[x, y] = _colour('713d68') if tone[0] < 78 and y > 23 else warmer.get(tone, tone)

    scene.ridge([(0, 23), (16, 29), (33, 24), (39, 24), (58, 33), (64, 30),
                 (72, 32), (85, 27), (104, 32), (128, 39), (134, 37), (146, 40),
                 (161, 42), (174, 40), (188, 36), (198, 32), (216, 35),
                 (228, 32), (250, 24), (261, 29), (275, 27), (289, 32),
                 (308, 30), (329, 36), (351, 32), (359, 28), (368, 30),
                 (385, 37), (406, 39), (423, 34), (441, 36), (456, 30),
                 (470, 31), (493, 23), (502, 21), (512, 23)], '884264', 'ae5063')
    for x, y, w, h in ((18, 38, 53, 3), (83, 42, 54, 3), (140, 45, 100, 4),
                        (241, 36, 74, 4), (323, 39, 47, 4), (358, 43, 99, 4),
                        (487, 31, 42, 2)):
        scene.mist(x, y, w, h, 'b55463')
    scene.ridge([(0, 28), (21, 33), (41, 32), (47, 35), (63, 38), (85, 42),
                 (100, 40), (113, 43), (140, 46), (151, 45), (177, 49),
                 (191, 45), (202, 44), (223, 39), (250, 34), (265, 31),
                 (280, 33), (293, 36), (307, 38), (319, 37), (333, 40),
                 (347, 37), (363, 41), (396, 46), (408, 44), (426, 46),
                 (437, 41), (452, 40), (469, 34), (482, 30), (499, 31),
                 (512, 28)], '603863', '82435f')
    for x, y, w, h in ((39, 43, 55, 3), (86, 49, 91, 4), (147, 51, 72, 3),
                        (263, 43, 55, 4), (343, 49, 107, 4), (467, 39, 50, 3)):
        scene.mist(x, y, w, h, '8f4c70')
    for x, y, n in ((74, 45, 23), (103, 48, 24), (134, 53, 47), (193, 48, 13),
                     (295, 43, 16), (341, 45, 15), (372, 50, 42), (396, 54, 14)):
        scene.lights(x, y, n)
    high = scene.ridge([(0, 33), (20, 39), (39, 36), (63, 45), (81, 51),
                        (110, 53), (120, 56), (149, 55), (178, 59), (205, 54),
                        (223, 46), (244, 43), (264, 40), (281, 34), (302, 46),
                        (320, 50), (349, 48), (364, 54), (389, 59), (410, 56),
                        (427, 52), (441, 49), (454, 43), (466, 42), (484, 37),
                        (496, 32), (512, 33)], '392857', '4c305b', .35)
    scene.firs(high, 4, '392857', '4c305b')
    low = scene.ridge([(0, 38), (39, 43), (76, 53), (107, 57), (120, 56),
                       (161, 66), (197, 61), (220, 55), (244, 46), (266, 40),
                       (300, 52), (322, 58), (355, 57), (390, 65), (428, 61),
                       (454, 53), (489, 42), (512, 38)], '191b36', '292343', .3)
    scene.firs(low, 10, '191b36', '292343')
    return scene.im


def _foothills(upper):
    scene = _Valley(upper, 0x86A1)
    backdrop = scene.ridge([(0, 26), (15, 30), (32, 27), (43, 31), (54, 28),
                             (70, 33), (87, 37), (100, 35), (119, 39), (135, 40),
                             (152, 44), (168, 41), (187, 37), (211, 30),
                             (239, 26), (253, 28), (268, 24), (289, 28),
                             (302, 25), (314, 24), (332, 30), (353, 35),
                             (369, 30), (399, 35), (413, 37), (444, 34),
                             (455, 35), (468, 31), (483, 26), (497, 30),
                             (512, 26)], '573564', '76406b', .23)
    scene.firs(backdrop, 3, '573564', '76406b')
    for x, y, n in ((47, 35, 20), (76, 41, 26), (119, 46, 25), (196, 37, 12),
                     (295, 32, 28), (339, 37, 34), (400, 40, 33), (478, 33, 23)):
        scene.lights(x, y, n)
    terraces = scene.ridge([(0, 33), (25, 37), (49, 34), (69, 40), (100, 43),
                            (113, 48), (141, 54), (156, 51), (183, 42),
                            (200, 40), (218, 34), (238, 33), (260, 34),
                            (281, 37), (296, 33), (314, 38), (343, 42),
                            (361, 47), (389, 46), (405, 49), (430, 44),
                            (463, 37), (480, 32), (499, 35), (512, 33)],
                            '332a50', '492e56', .28)
    scene.firs(terraces, 5, '332a50', '492e56')
    for x, y in ((60, 39), (129, 44), (224, 37), (360, 40), (435, 41)):
        scene.steam(x, y)
    # Tiers of inns and lodges on the hillside. Eaves follow the terrain.
    for spec in ((28, 32, 5, 3, False), (81, 39, 5, 3, False),
                 (110, 45, 4, 3, True), (146, 49, 4, 2, False), (175, 39, 6, 3, True),
                 (203, 34, 5, 3, False), (227, 31, 7, 3, True),
                 (307, 36, 3, 2, True), (338, 40, 6, 3, False), (367, 43, 4, 3, True),
                 (405, 37, 8, 4, False), (443, 34, 6, 4, True), (464, 32, 3, 2, False),
                 (36, 44, 6, 3, True), (68, 46, 6, 3, True), (92, 52, 4, 2, False),
                 (129, 55, 5, 2, False), (156, 52, 6, 3, True), (192, 46, 7, 3, True),
                 (220, 43, 4, 3, False), (320, 45, 4, 3, True), (353, 51, 7, 2, True),
                 (384, 46, 6, 4, True), (434, 46, 5, 2, False)):
        scene.inn(*spec)
    base = scene.ridge([(0, 35), (19, 40), (32, 46), (47, 54), (73, 56),
                        (100, 60), (121, 59), (156, 63), (178, 59), (205, 57),
                        (225, 51), (240, 44), (261, 43), (283, 36), (301, 40),
                        (321, 51), (339, 53), (358, 58), (380, 61), (405, 63),
                        (420, 60), (446, 56), (466, 48), (486, 43), (498, 37),
                        (512, 35)], '171931', '292447', .23)
    scene.firs(base, 8, '171931', '292447')
    return scene.im


def panoramas():
    """Return the summit, middle valley and resort approach as three RGB images."""
    upper = panorama()
    return upper, _middle(upper), _foothills(upper)
