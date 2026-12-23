"""Read staff text from the PC artwork. No transcript or font image is stored."""
import numpy as np


def segment(file, sources):
    """Return white-space breaks and normalized ink per printed glyph."""
    ink = file.max(axis=2)
    samples, lines = {}, []
    for top, bottom in sources:
        strip = ink[top:bottom]
        # A lower cutoff keeps stems intact in the small caption font.
        threshold = 164 if len(strip) >= 14 else 150
        occupied = (strip > threshold).any(axis=0)
        runs = np.flatnonzero(np.diff(np.r_[False, occupied, False])).reshape(-1, 2)
        line = []
        last = None
        for start, end in runs:
            if last is not None and start-last >= 5:
                line.append(None)
            last = end
            bitmap = strip[:, start:end]
            bitmap = bitmap[(bitmap>85).any(axis=1)]
            h, w = bitmap.shape
            key = int(top), int(start)
            y = (np.arange(20)+.5)*h/20-.5
            x = (np.arange(16)+.5)*w/16-.5
            scaled = np.array([np.interp(x,np.arange(w),row) for row in bitmap])
            image = np.array([np.interp(y,np.arange(h),col) for col in scaled.T])
            samples[key] = np.r_[image.ravel()/255, h*.75, w*.7]
            line.append(key)
        lines.append(line)
    return samples, lines

# One or more in-image calibration points per character, addressed by
# line top and ink left. Each sample is read from the local PC rendering.
REFERENCE = {
    "'": [(2297, 136)],
    ',': [(4638, 402)],
    '-': [(1889, 108)],
    '.': [(4614, 557)],
    '/': [(4614, 255)],
    '0': [(4638, 420)],
    '2': [(4638, 408)],
    '4': [(4638, 445)],
    'A': [(1553, 131)],
    'B': [(1505, 152)],
    'C': [(138, 80), (3843, 201)],
    'D': [(402, 200)],
    'E': [(1793, 137)],
    'F': [(2009, 97)],
    'G': [(2681, 191), (4638, 375)],
    'H': [(235, 98)],
    'I': [(643, 167), (2445, 133), (1697, 141)],
    'J': [(2009, 119)],
    'K': [(331, 179)],
    'L': [(2345, 120)],
    'M': [(163, 177)],
    'N': [(283, 98)],
    'O': [(2153, 111), (4614, 282), (4638, 316)],
    'P': [(210, 81)],
    'R': [(1697, 97)],
    'S': [(10, 80), (4638, 208)],
    'T': [(10, 91)],
    'U': [(1553, 108)],
    'V': [(2345, 96)],
    'W': [(787, 175), (2105, 175)],
    'X': [(1793, 147)],
    'Y': [(355, 169)],
    'Z': [(1577, 120)],
    'a': [(210, 126), (3843, 231)],
    'b': [(259, 223), (4227, 266)],
    'c': [(474, 135)],
    'd': [(571, 211), (3843, 265)],
    'e': [(2537, 133), (4227, 236), (4614, 216)],
    'f': [(138, 117)],
    'g': [(402, 236)],
    'h': [(427, 109)],
    'i': [(138, 103), (4614, 139), (2445, 180), (4614, 166)],
    'j': [(763, 122)],
    'k': [(259, 156)],
    'm': [(138, 185)],
    'n': [(474, 198)],
    'o': [(331, 207), (4614, 238)],
    'p': [(474, 110)],
    'r': [(138, 141)],
    's': [(235, 220), (4227, 191), (4614, 496)],
    't': [(547, 168)],
    'u': [(163, 128)],
    'v': [(2490, 106), (4614, 523)],
    'w': [(331, 236)],
    'x': [(2490, 124)],
    'y': [(2889, 188), (4227, 278)],
    'z': [(283, 120)],
    '©': [(4614, 81)],
}


def staff_lines(file, sources):
    """Read each row using the rendered alphabet as its own calibration chart."""
    samples, lines = segment(file, sources)
    alphabet = [(letter, samples[point]) for letter, points in REFERENCE.items()
                for point in points]
    letters, patterns = zip(*alphabet)
    patterns = np.stack(patterns)
    text = []
    for (top, _), line in zip(sources, lines):
        row = ''
        for point in line:
            if point is None:
                row += ' '
            else:
                errors = np.sum((patterns-samples[point])**2,axis=1)
                row += letters[int(np.argmin(errors))]
        # Upper-case I and lower-case l are the same ink in this font.
        # Respect all-caps branding and the initial in title-case names.
        words = []
        for word in row.split(' '):
            if not word.isupper() or word == 'AII':
                word = word[:1]+word[1:].replace('I','l')
            words.append(word)
        text.append((int(top),'text',' '.join(words)))
    return text
