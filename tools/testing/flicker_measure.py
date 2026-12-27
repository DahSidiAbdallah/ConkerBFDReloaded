# flicker_measure.py OUT PICTURE PICTURE...: how much really flickers from each picture to the next. Each small square is first lined up
# with where it went (to a quarter of a pixel), so that something moving smoothly counts for nothing. Prints the share of pixels that
# are still off by more than 20 and 60 of 255; OUT.png (or - for none) shows where.
import os
import sys
import numpy as np
from PIL import Image

def load(name):
    return np.asarray(Image.open(name).convert('RGB'), dtype=np.float32)

def moved(p, dx, dy):
    x, y = int(np.floor(dx)), int(np.floor(dy)); fx, fy = dx - x, dy - y
    q = np.roll(p, (-y, -x), (0, 1))
    if fx: q = q * (1 - fx) + np.roll(q, -1, 1) * fx
    if fy: q = q * (1 - fy) + np.roll(q, -1, 0) * fy
    return q

def left_over(a, b, reach, size=24):
    h, w = a.shape[0] // size * size, a.shape[1] // size * size
    best = None
    def attempt(offsets, base=None):
        nonlocal best
        for dx, dy in offsets:
            d = np.abs(moved(b, dx, dy)[:h, :w] - a[:h, :w]).max(2)
            cost = d.reshape(h // size, size, w // size, size).sum((1, 3))
            if best is None: best = [cost, d.copy()]
            else:
                better = cost < best[0]
                best[0] = np.where(better, cost, best[0])
                mask = np.kron(better, np.ones((size, size), bool)); best[1][mask] = d[mask]
    # (Where all of it went, to a pixel, on a quarter of the size; each square then looks near that.)
    p, q = [x[::2, ::2].mean(2) for x in (a, b)]; m = int(reach) // 2 + 1; middle = (0, 0)
    if reach > 1.5:
        inner = (slice(m, -m), slice(m, -m))
        middle = min(((np.abs(np.roll(q, (-y, -x), (0, 1)) - p)[inner].mean(), x * 2, y * 2) for x in range(-m, m + 1) for y in range(-2, 3)))[1:]
    more = 1.5 if reach <= 1.5 else 2.5; n = int(more / 0.25)
    attempt([(middle[0] + i * 0.25, middle[1] + j * 0.25) for i in range(-n, n + 1) for j in range(-2, 3)])
    return best[1]

def measure(names, reach=1.5):
    pictures = [load(n) for n in names]
    if reach > 1.5: # (moving fast: the middle of the picture will do)
        h, w = pictures[0].shape[:2]; pictures = [x[h // 6:-h // 6, w // 6:-w // 6] for x in pictures]
    worst = None
    for a, b in zip(pictures, pictures[1:]):
        d = left_over(a, b, reach)
        worst = d if worst is None else np.maximum(worst, d)
    return worst

if __name__ == '__main__':
    m = measure(sys.argv[2:], float(os.environ.get('REACH', 1.5)))
    print(f'{100 * (m > 20).mean():.3f}% flickers, {100 * (m > 60).mean():.3f}% a lot, mean {m.mean():.3f}')
    if sys.argv[1] != '-': Image.fromarray(np.clip(m * 4, 0, 255).astype(np.uint8)).save(sys.argv[1] + '.png')
