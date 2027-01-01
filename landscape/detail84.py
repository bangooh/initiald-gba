"""Sample 64-row foliage from the local course converter's RGBA cards."""
import numpy as np
from PIL import Image

from . import shoulder82


# Match the crown clearance used by shoulder82.restore at native resolution.
_IROHA = {206: .20, 207: .16, 209: .205, 210: .19, 211: .135, 212: .17}
_SIZES = {(32, 16), (32, 32), (64, 32), (64, 64)}


def _align(image, old, kind, bank):
    """Repeat the converter's integer stem alignment before increasing detail."""
    h, w = old.shape
    native = np.asarray(image.resize((w, h), Image.Resampling.LANCZOS))
    mask = native[:, :, 3] >= 92
    y, x = np.nonzero(mask)
    if not len(y):
        raise ValueError('Empty foliage card')
    dy = h - 1 - int(y[-1])
    dx = int(np.clip(np.rint((w-1)/2 - np.median(x[y == y[-1]])), -w//8, w//8))
    mask = np.roll(mask, (dy, dx), axis=(0, 1))
    mask[:dy] = False
    if dx > 0:
        mask[:, :dx] = False
    if dx < 0:
        mask[:, dx:] = False
    for row in range(1, 1 + h//3):
        if row <= max(2, h//16) or mask[-row].sum() < 3:
            mask[-row, w//2] = True
    top = int(np.nonzero(mask)[0][0])

    # Drawing on a unit mask distinguishes the unmodified leaves (1) from
    # the port's bark brush strokes (indices 6..15) and blank space (0).
    geometry = mask.astype('u1')
    length = inset = 0
    if bank == 10 and kind in _IROHA:
        geometry = shoulder82.restore(geometry, kind)
        length = max(2, round(h * _IROHA[kind]))
        inset = w//12 if w >= 32 else 0
    elif kind in shoulder82.TARGETS.get(bank, {}):
        percent = shoulder82.TARGETS[bank][kind]
        geometry = shoulder82.stem(geometry, kind, percent)
        length = max(1, round(h * percent / 100))
    if not np.array_equal(geometry != 0, old != 0):
        raise ValueError(f'Foliage silhouette differs for type {kind}, bank {bank}')
    return dx, dy, top, length, inset, geometry


def _crown(image, dx, dy, top, length, inset, width):
    """Apply the native alignment in the 32 by 64 close-up coordinate system."""
    sx = 32 // width
    frame = Image.new('RGBA', (32, 64))
    frame.paste(image.resize(frame.size, Image.Resampling.LANCZOS), (dx*sx, dy*2))
    if length:
        crop = frame.crop((0, top*2, 32, 64))
        size = (32 - 2*inset*sx, (32 - top - length)*2)
        frame = Image.new('RGBA', (32, 64))
        frame.paste(crop.resize(size, Image.Resampling.LANCZOS), (inset*sx, top*2))
    return np.asarray(frame)


def _shade(samples, reference):
    """Match the original ink distribution with one rank per luminance value."""
    luminance = samples.astype(np.int32) @ np.array([2126, 7152, 722], np.int32)
    unique, inverse, counts = np.unique(luminance, return_inverse=True, return_counts=True)
    if len(unique) < 2:
        return reference.copy()
    # The darkest ink has the highest index. Equal samples share a rank so
    # a flat surface won't acquire a gradient from scan order.
    ordered = np.sort(reference).astype(np.float64)
    offsets = np.cumsum(counts) - counts
    ranked = np.add.reduceat(ordered[::-1], offsets) / counts
    linear = ordered.mean() - (unique-luminance.mean()) * (ordered.std()/luminance.std())
    mapped = (.76*ranked + .24*np.clip(linear, 1, 15))[inverse.ravel()]
    return np.rint(.83*mapped + .17*reference).clip(1, 15).astype('u1')


def high(raw, old, kind, bank):
    """Preserve contact pixels and bark while adding detail to a 4 bpp card."""
    old = np.asarray(old)
    if (old.shape not in _SIZES or old.dtype.kind not in 'ui'
            or old.min() < 0 or old.max() > 15):
        raise ValueError('Invalid native indexed foliage')
    if not 170 <= kind <= 244 or bank not in range(0, 18, 2):
        raise ValueError('Expected a foliage type and even course bank')
    if len(raw) != 64*64*4:
        raise ValueError('Expected a 64 by 64 RGBA card')
    image = Image.frombytes('RGBA', (64, 64), bytes(raw))
    dx, dy, top, length, inset, geometry = _align(image, old, kind, bank)
    h, w = old.shape
    if h == 64:
        return old.astype('u1', copy=True)
    rgba = _crown(image, dx, dy, top, length, inset, w)

    def expand(array):
        return np.repeat(np.repeat(array, 2, axis=0), 32//w, axis=1)

    out = expand(old.astype('u1', copy=False))
    use = (expand(geometry) == 1) & (rgba[:, :, 3] >= 92)
    use[-2:] = False
    if not np.any(use):
        raise ValueError(f'No leaf samples for type {kind}')
    out[use] = _shade(rgba[:, :, :3][use], out[use])
    return out
