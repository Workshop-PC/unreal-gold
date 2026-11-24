# Horizontal disparity between the two halves of a side-by-side stereo picture, per horizontal band.
# usage: disparity.py IMG [y0 y1 x0 x1 ...] in fractions of one eye; prints the best shift (right eye vs left) in pixels.
import sys
import numpy as np
from PIL import Image
im = np.asarray(Image.open(sys.argv[1]).convert('L'), dtype=np.float32)
h, w = im.shape; half = w // 2
L, R = im[:, :half], im[:, half:2*half]
MAX_SHIFT = half // 4
def best(y0, y1, x0, x1):
    a = L[int(y0*h):int(y1*h), int(x0*half):int(x1*half)]
    scores = []
    for s in range(-MAX_SHIFT, MAX_SHIFT + 1):
        xa, xb = int(x0*half) + s, int(x1*half) + s
        if xa < 0 or xb > half: continue
        b = R[int(y0*h):int(y1*h), xa:xb]
        a0, b0 = a - a.mean(), b - b.mean()
        scores.append((float((a0*b0).sum() / (np.sqrt((a0*a0).sum()*(b0*b0).sum()) + 1e-6)), s))
    return max(scores)
args = [float(x) for x in sys.argv[2:]]
for i in range(0, len(args), 4):
    c, s = best(*args[i:i+4])
    print('band y %.2f-%.2f x %.2f-%.2f: shift %+d px of %d (corr %.2f)' % (*args[i:i+4], s, half, c))
