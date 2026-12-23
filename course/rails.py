"""Generate GBA 4bpp windows for the four renderer-defined guardrail styles."""
import numpy as np


def store(folder):
    # The renderer reads one 8-pixel word starting at any horizontal pixel.
    # Leave 8 transparent pixels on either end to cover both clipped edges.
    profiles = (
        (4, 4, 3, 3, 2, 1, 2, 3, 4, 4, 3, 2, 2, 2, 1, 1),
        (4, 4, 8, 8, 7, 7, 6, 6, 7, 7, 8, 8, 3, 2, 1, 1),
        (10, 10, 11, 11, 9, 10, 10, 11, 9, 10, 11, 11, 11, 9, 4, 3),
        (2, 3, 2, 3, 2, 3, 2, 3, 2, 3, 2, 3, 2, 3, 1, 1),
    )
    ids, words = [], []
    for profile in profiles:
        for side in (-1, 1):
            for width in range(65):
                stripe = [profile[i*16//width] for i in range(width)]
                pixels = [0]*8 + stripe[::side] + [0]*8
                ids.append(len(words))
                for k in range(width + 8):
                    words.append(sum(px << (4*i) for i, px in enumerate(pixels[k:k+8])))
    (folder/'railMask.bin').write_bytes(np.asarray(words, '<u4').tobytes())
    (folder/'railIndex23.bin').write_bytes(np.asarray(ids, '<u2').tobytes())
