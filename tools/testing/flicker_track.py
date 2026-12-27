# flicker_track.py RUN...: finds what flickers in recordings of flicker_run.sh. Each spot of the picture is followed to where it is in the
# frame before and the one after (optical flow, there and back, so what's hidden or can't be followed is left out). It flickers when it's
# unlike both of them and they're alike: whatever only moves, or gets steadily brighter, counts for nothing. Patches that change all at once
# and stay so are pops. --prove RUN plants flickers of known strength in a recording first, and says how many are found.
import glob, os, sys
from concurrent.futures import ProcessPoolExecutor
import cv2, numpy as np
A = os.environ.get('CONKER_WIN_DIR', '/mnt/c/ConkerRecompWin') + '/snaps/ab/'; cv2.setNumThreads(2)
BAR = 22  # rows of the window's title, and the frame rate in the corner

def load(files):
    v = [cv2.cvtColor(cv2.imread(f), cv2.COLOR_BGR2GRAY).astype(np.float32) for f in files]
    for i in v: i[:BAR + 30, -190:] = 0; i[:BAR] = 0
    return v

def follow(v):
    h, w = v[0].shape; s = [cv2.resize(i, (w // 2, h // 2), interpolation=cv2.INTER_AREA).astype(np.uint8) for i in v]
    dis = cv2.DISOpticalFlow_create(cv2.DISOPTICAL_FLOW_PRESET_MEDIUM); gx, gy = np.meshgrid(np.arange(w // 2, dtype=np.float32), np.arange(h // 2, dtype=np.float32))
    ahead = [dis.calc(a, b, None) for a, b in zip(s, s[1:])]; back = [dis.calc(b, a, None) for a, b in zip(s, s[1:])]
    # (A strong flash looks like movement: each spot moves as what's around it does, unless a good part of that moves otherwise.)
    def around(f):
        q = cv2.resize(f, (w // 16, h // 16), interpolation=cv2.INTER_AREA); q = np.dstack([cv2.medianBlur(q[..., k], 5) for k in (0, 1)])
        return cv2.resize(q, (w // 2, h // 2), interpolation=cv2.INTER_LINEAR)
    ahead, back = [around(f) for f in ahead], [around(f) for f in back]
    def sure(f, g):  # there and back again
        r = cv2.remap(g, gx + f[..., 0], gy + f[..., 1], cv2.INTER_LINEAR, borderValue=(99, 99)); return np.abs(f + r).sum(2) < 1.0
    return ahead, back, [sure(f, g) for f, g in zip(ahead, back)], [sure(g, f) for f, g in zip(ahead, back)]

def measure(v):
    h, w = v[0].shape; H, W = h // 2 * 2, w // 2 * 2; ahead, back, sa, sb = follow(v)
    gx, gy = np.meshgrid(np.arange(w, dtype=np.float32), np.arange(h, dtype=np.float32)); flick = []; pop = []; known = []
    def warp(i, f):
        F = cv2.resize(f, (w, h)) * 2; return cv2.remap(i, gx + F[..., 0], gy + F[..., 1], cv2.INTER_CUBIC, borderMode=cv2.BORDER_REPLICATE)
    for t in range(1, len(v) - 1):
        c = cv2.GaussianBlur(v[t], (3, 3), 0.7); P = cv2.GaussianBlur(warp(v[t - 1], back[t - 1]), (3, 3), 0.7); N = cv2.GaussianBlur(warp(v[t + 1], ahead[t]), (3, 3), 0.7)
        ok = cv2.resize((sb[t - 1] & sa[t]).astype(np.uint8), (w, h), interpolation=cv2.INTER_NEAREST) > 0
        a, b = c - P, c - N; d = np.where(a * b > 0, np.minimum(np.abs(a), np.abs(b)) - 0.5 * np.abs(P - N), 0)
        # (An edge that's followed half a pixel off isn't a flicker: less counts where the picture itself is steep.)
        steep = np.abs(cv2.Sobel(c, cv2.CV_32F, 1, 0, ksize=3)) + np.abs(cv2.Sobel(c, cv2.CV_32F, 0, 1, ksize=3))
        flick.append(np.where(ok, np.clip(d - 0.035 * steep, 0, None), 0)); known.append(ok.mean())
        pop.append(cv2.resize(np.where(ok, a, 0), (w // 32, h // 32), interpolation=cv2.INTER_AREA))
    pop = np.abs(np.stack(pop)); usual = np.median(pop, 0); return np.stack(flick), pop - usual, float(np.mean(known))

def one(job):
    run, part, prove = job; f = sorted(glob.glob(f'{A}{run}/Conker_burst_{part}*.png'))
    if len(f) < 5: return run, part, None
    v = load(f); extra = ''
    if prove:
        base = measure(v)[0]; h, w = v[0].shape; r = np.random.default_rng(3); found = {}
        for strength in (4, 8, 16):
            u = [i.copy() for i in v]; spots = [(int(r.uniform(.1, .85) * w), int(r.uniform(.15, .85) * h)) for _ in range(12)]; ahead = follow(v)[0]; at = [list(map(float, s)) for s in spots]; marks = []
            for t in range(len(u)):
                m = np.zeros((h, w), np.float32)
                for p in at:
                    x, y = int(p[0]), int(p[1])
                    if 20 < x < w - 20 and 20 < y < h - 20: cv2.circle(m, (x, y), 14, 1, -1)
                marks.append(m > 0); u[t] = np.clip(u[t] + cv2.GaussianBlur(m, (5, 5), 1) * strength * (1 if t % 2 else -1), 0, 255)
                if t < len(ahead):
                    for p in at:
                        x, y = min(max(int(p[0]) // 2, 0), w // 2 - 1), min(max(int(p[1]) // 2, 0), h // 2 - 1); p[0] += 2 * ahead[t][y, x, 0]; p[1] += 2 * ahead[t][y, x, 1]
            q = measure(u)[0]; inside = np.stack(marks[1:-1]); found[strength] = (100 * (q[inside] > 4).mean(), 100 * (base[inside] > 4).mean())
        extra = '  planted, share of it found (there before): ' + ', '.join('+-%d: %.0f%% (%.1f%%)' % (k, *x) for k, x in found.items())
    m, pop, known = measure(v); heat = (m > 4).mean(0); np.save(f'{A}{run}/track_{part or "one"}.npy', heat.astype(np.float16))
    h, w = heat.shape; cells = cv2.resize(heat.astype(np.float32), (w // 48, h // 48), interpolation=cv2.INTER_AREA); k = np.argsort(-cells.ravel())[:3]
    worst = ' '.join('%d,%d:%.0f%%' % (i % cells.shape[1] * 48 + 24, i // cells.shape[1] * 48 + 24, 100 * cells.ravel()[i]) for i in k)
    s = cv2.imread(f[len(f) // 2]); red = np.clip(heat * 6, 0, 1)[..., None]; cv2.imwrite(f'{A}{run}/track_{part or "one"}.jpg', cv2.resize((s * (1 - red) * .6 + np.array([0, 0, 255]) * red).astype(np.uint8), (w // 2, h // 2)))
    j = np.unravel_index(pop.argmax(), pop.shape)
    return run, part, 'flickers %.3f%% (more than 10: %.3f%%), worst %s | biggest pop %.0f at %d,%d frame %d | followed %.0f%%%s' % (100 * (m > 4).mean(), 100 * (m > 10).mean(), worst, pop.max(), j[2] * 32, j[1] * 32, j[0] + 1, 100 * known, extra)

if __name__ == '__main__':
    a = sys.argv[1:]; prove = '--prove' in a; jobs = []
    for run in [x for x in a if x != '--prove']:
        parts = sorted({os.path.basename(f).split('_')[2] + '_' for f in glob.glob(f'{A}{run}/Conker_burst_[A-Z]_*.png')}) or ['']
        rooms = open(f'{A}{run}/rooms.txt').read().split() if os.path.exists(f'{A}{run}/rooms.txt') else []
        jobs += [(run, p, prove) for p in parts]; names = dict((chr(65 + i) + '_', r) for i, r in enumerate(rooms)); 
        globals().setdefault('N', {})[run] = names
    with ProcessPoolExecutor(int(os.environ.get('JOBS', 4))) as e:
        for run, part, text in e.map(one, jobs): print(run, N[run].get(part, part), text)
