#!/usr/bin/env python3
# Christmas in the game (host/src/christmas.cpp): makes host/assets/christmas.bin, the models of the snow on the opening's Rareware sign
# and of the bar's decorations.
import math, random, sys
import cv2, numpy as np
from scipy.spatial import Delaunay
R = __file__.rsplit('/', 3)[0] if '/' in __file__ else '../..'
random.seed(7); S = 8  # mask pixels to a unit
class Mesh:
    def __init__(s): s.v = []; s.t = []
    def add(s, verts, tris):
        b = len(s.v); s.v += verts; s.t += [(a + b, c + b, d + b) for a, c, d in tris]
def grow(m, u): k = cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (int(2 * u * S) | 1,) * 2); return cv2.dilate(m.astype(np.uint8), k) > 0
def shade(c, n, y, span):
    """baked light: a warm lamp up front, a cool sky above, brighter towards the top"""
    n = np.array((n[0], n[1], abs(n[2])), float); n /= np.linalg.norm(n) + 1e-9; L = np.array((-.35, .55, .76)); L /= np.linalg.norm(L)
    d = max(0, float(n @ L)); k = .34 + .78 * d; t = (y - span[0]) / max(1e-3, span[1] - span[0]); k *= .80 + .32 * t
    sky = max(0, n[1]) * 26 + max(0, -n[2]) * 6
    r = [c[0] * k + sky * .5, c[1] * k + sky * .6, c[2] * k + sky]; over = max(0, max(r) - 255) * .55  # what's past white goes to the other channels
    return tuple(int(min(255, max(0, v + over)) // 4 * 4 + 2) for v in r)
def extrude(mesh, mask, z0, z1, front, side, ox, oy, step=1.1, back=True, bevel=0.9):
    """mask: rows down; ox, oy: the mask's units taken to the model's 0,0. y is up. bevel: how far the front (and back) edges are cut."""
    mask = mask.astype(np.uint8); n, lab = cv2.connectedComponents(mask); rows = np.nonzero(mask.any(1))[0]; span = (oy - rows[-1] / S, oy - rows[0] / S)
    V = lambda p, z, nrm, c: (p[0] / S - ox, oy - p[1] / S, z, *nrm, shade(c, nrm, oy - p[1] / S, span))
    for c in range(1, n):
        m = (lab == c).astype(np.uint8)
        if m.sum() < S * S * 2: continue
        cs, _ = cv2.findContours(cv2.copyMakeBorder(m, 1, 1, 1, 1, cv2.BORDER_CONSTANT), cv2.RETR_CCOMP, cv2.CHAIN_APPROX_NONE); inset = []; polys = []
        for k in cs:
            k = k[:, 0, :].astype(np.float32) - 1
            if len(k) < 12: continue
            ap = cv2.approxPolyDP(k.reshape(-1, 1, 2), S * 0.22, True)[:, 0, :]; loop = []
            for i in range(len(ap)):
                a, b = ap[i], ap[(i + 1) % len(ap)]; q = max(1, int(np.linalg.norm(b - a) / (step * S * 2))); loop += [a + (b - a) * j / q for j in range(q)]
            loop = np.array(loop, float); N = len(loop); e = np.roll(loop, -1, 0) - loop; en = np.stack([e[:, 1], -e[:, 0]], 1); en /= np.linalg.norm(en, axis=1, keepdims=True) + 1e-9
            vote = 0
            for i in range(N):
                mid = loop[i] + e[i] / 2 + en[i] * 3; x, y = np.clip(mid.astype(int), 0, (m.shape[1] - 1, m.shape[0] - 1)); vote += 1 if m[y, x] else -1
            if vote > 0: en = -en
            vn = en + np.roll(en, 1, 0); ln = np.linalg.norm(vn, axis=1, keepdims=True); vn = vn / (ln + 1e-9); mit = np.clip(2 / (ln + 1e-9), 1, 1.6); ins = loop - vn * mit * bevel * S; inset.append(ins); polys.append(ins)
            for i in range(N):
                j = (i + 1) % N; nn = (en[i][0], -en[i][1], 0); bn = lambda s_: (en[i][0], -en[i][1], s_ * 1.0); zb0 = z0 + (bevel if back else 0); zb1 = z1 - bevel
                mesh.add([V(loop[i], zb0, nn, side), V(loop[j], zb0, nn, side), V(loop[j], zb1, nn, side), V(loop[i], zb1, nn, side)], [(0, 1, 2), (0, 2, 3)])
                mesh.add([V(loop[i], zb1, bn(1), front), V(loop[j], zb1, bn(1), front), V(ins[j], z1, bn(1), front), V(ins[i], z1, bn(1), front)], [(0, 1, 2), (0, 2, 3)])
                if back: mesh.add([V(loop[i], zb0, bn(-1), front), V(loop[j], zb0, bn(-1), front), V(ins[j], z0, bn(-1), front), V(ins[i], z0, bn(-1), front)], [(0, 1, 2), (0, 2, 3)])
        if not inset: continue
        face = np.zeros((m.shape[0], m.shape[1]), np.uint8); cv2.fillPoly(face, [np.round(p).astype(np.int32) for p in polys], 1)
        allp = np.concatenate(inset); ys, xs = np.nonzero(face); g = 7 * S; er = cv2.erode(face, np.ones((int(S * 2),) * 2, np.uint8))
        inner = [(x, y) for y in np.arange(ys.min(), ys.max(), g) for x in np.arange(xs.min(), xs.max(), g) if er[int(y), int(x)]]
        Q = np.concatenate([allp, np.array(inner, float)]) if inner else allp; Q = Q + np.random.RandomState(1).rand(*Q.shape) * 0.01; tri = []
        for t in Delaunay(Q).simplices:
            q = Q[t].mean(0); x, y = np.clip(q.astype(int), 0, (m.shape[1] - 1, m.shape[0] - 1))
            if face[y, x]: tri.append(tuple(int(j) for j in t))
        for z, nz in ((z1, 1), (z0, -1)):
            if nz < 0 and not back: continue
            mesh.add([V(p, z, (0, 0, nz), front) for p in Q], tri)
WHITE, ICE = (255, 255, 255), (214, 228, 255)
def snowcap(mask, thick, seed):
    """what lies on a shape's upper edges, with a lumpy lower side"""
    rs = np.random.RandomState(seed); H, W = mask.shape; out = np.zeros_like(mask); drop = cv2.GaussianBlur(np.repeat(rs.rand(W // 40 + 2), 40)[:W].reshape(1, -1).astype(np.float32), (0, 0), 12)[0] if W > 80 else np.ones(W)
    for x in range(W):
        col = np.nonzero(mask[:, x])[0]
        if len(col): t = col[0]; out[max(0, t - int(thick * S)):t + int((0.6 + 2.0 * drop[x]) * thick * S), x] = True
    out = cv2.GaussianBlur(out.astype(np.float32), (0, 0), S * 0.9) > 0.5
    return out
def plaque_snow():  # on the top of the Rareware sign: 132 wide, 178 high, its corners cut in three
    W, H = 150, 200; m = Mesh(); yy, xx = np.mgrid[0:H * S, 0:W * S]; x0, y0, x1, y1, r = 9, 12, 141, 190, 20; o = np.zeros((H * S, W * S), np.uint8); q = []
    for X, Y, a0 in ((x1 - r, y0 + r, -90), (x1 - r, y1 - r, 0), (x0 + r, y1 - r, 90), (x0 + r, y0 + r, 180)): q += [((X + r * math.cos(math.radians(a0 + d))) * S, (Y + r * math.sin(math.radians(a0 + d))) * S) for d in (0, 30, 60, 90)]
    cv2.fillPoly(o, [np.array(q, np.int32)], 1); extrude(m, snowcap(o > 0, 3.6, 9) & (yy < 60 * S), -8, 15, WHITE, ICE, 75, 190, bevel=1.6); return m
def clean(mesh, scale=1):
    seen = {}; v = []; idx = []
    for p in mesh.v:
        n = p[3:6]; L = math.sqrt(sum(c * c for c in n)) or 1; m = p[7] if len(p) > 7 else (0, 0, 0)
        key = tuple(int(round(c * scale)) for c in p[:3]) + tuple(int(round(c / L * 120)) for c in n) + tuple(p[6]) + (int(round(m[1] * 32)), int(round(m[2] * 32)), m[0])
        if key not in seen: seen[key] = len(v); v.append(key)
        idx.append(seen[key])
    t = [(idx[a], idx[b], idx[c]) for a, b, c in mesh.t]; t = [q for q in t if len(set(q)) == 3 and len({v[i][:3] for i in q}) == 3]
    return v, t
def out(f, name, mesh, scale=1):
    v, t = clean(mesh, scale); data = []; nb = 0   # for each texture (a negative number: which), batches of up to 32 vertices
    for mat in sorted({p[-1] for p in v}):
        batches = []; cur = {}; tris = []; data.append(-1 - mat)
        for q in t:
            if v[q[0]][-1] != mat: continue
            new = [i for i in q if i not in cur]
            if len(cur) + len(set(new)) > 32: batches.append((list(cur), tris)); cur = {}; tris = []
            for i in q: cur.setdefault(i, len(cur))
            tris.append(tuple(cur[i] for i in q))
        batches.append((list(cur), tris)); nb += len(batches)
        for vs, ts in batches:
            if not ts: continue
            data += [len(vs), len(ts)]
            for i in vs: data += list(v[i][:-1])
            for q in ts: data += list(q)
    assert max(abs(x) for x in data) < 32768; data.append(0); f.append((name, np.array(data, '<i2'))); print(name, len(v), 'vertices', len(t), 'triangles', nb, 'batches')
# ---- the bar (room 0x1D, its own units: Conker is some 95 high): what hangs and stands there, where its beams, mantelpiece, counters are
GREENS = ((26, 92, 34), (62, 140, 50), (14, 58, 26)); BERRY = (214, 26, 22); SHINE = (250, 196, 60); CLOTH = (190, 22, 20); FUR = (232, 224, 210)
def warm(c, n, k=1.0):  # the room's own light: firelight, from the middle and a little above
    n = np.array(n, float); n /= np.linalg.norm(n) + 1e-9; d = max(0, float(n @ (0, .75, .66))) if len(n) == 3 else 0; q = k * (.50 + .45 * d + .12 * max(0, n[1])); return tuple(int(min(255, max(0, c[i] * q * w)) // 4 * 4 + 2) for i, w in enumerate((1.0, .93, .80)))
unit = lambda v: np.array(v, float) / (np.linalg.norm(v) + 1e-9)
class Deco(Mesh):
    def put(s, pts, nrm, col, tris, glow=False): s.add([(*(np.array(p) * 4), *n, c if glow else warm(c, n)) for p, n, c in zip(pts, nrm, col)], tris)
    def tube(s, path, radius, n, colour, twist=0.0, jag=0.0, close=False):
        path = [np.array(p, float) for p in path]; P, N, C, T = [], [], [], []; m = len(path)
        for i, p in enumerate(path):
            a, b = (path[(i - 1) % m], path[(i + 1) % m]) if close else (path[max(0, i - 1)], path[min(m - 1, i + 1)]); d = unit(b - a); u = unit(np.cross(d, (0, 1, 0)) if abs(d[1]) < .95 else np.cross(d, (1, 0, 0))); w = np.cross(u, d)
            for k in range(n):
                t = 2 * math.pi * k / n + i * twist; o = u * math.cos(t) + w * math.sin(t); rr = radius * (1 + (jag if (k + i) % 2 else -jag)); P.append(p + o * rr); N.append(o); C.append(colour(i, k))
        for i in range(m if close else m - 1):
            for k in range(n): q, r_, s_, t = i * n + k, i * n + (k + 1) % n, ((i + 1) % m) * n + k, ((i + 1) % m) * n + (k + 1) % n; T += [(q, r_, s_), (r_, t, s_)]
        s.put(P, N, C, T)
    def ball(s, at, r, colour, glow=False, stretch=1.0, n=8, rows=5):
        P, N, C, T = [], [], [], []; at = np.array(at, float)
        for j in range(rows + 1):
            for k in range(n):
                e = math.pi * j / rows; t = 2 * math.pi * k / n; o = np.array((math.sin(e) * math.cos(t), math.cos(e) * stretch, math.sin(e) * math.sin(t))); P.append(at + o * r); N.append(o)
                hot = max(0, float(unit(o) @ unit((.3, .8, .5)))) ** 6; C.append(tuple(min(255, int(c + (255 - c) * hot * (.7 if not glow else .8))) for c in colour))
        for j in range(rows):
            for k in range(n): q, r_, s_, t = j * n + k, j * n + (k + 1) % n, (j + 1) * n + k, (j + 1) * n + (k + 1) % n; T += [(q, r_, s_), (r_, t, s_)]
        s.put(P, N, C, T, glow)
    def slab(s, shape, at, ux, uy, th, colour):
        """a flat shape (points; the first is its middle, from which it's a fan) standing th thick, its face along ux x uy"""
        ux, uy = unit(ux), unit(uy); uz = np.cross(ux, uy); at = np.array(at, float); W = lambda p, z: at + ux * p[0] + uy * p[1] + uz * z; c, ring = shape[0], shape[1:]; n = len(ring)
        for sg in (1, -1):
            s.put([W(c, sg * th)] + [W((c[0] + (p[0] - c[0]) * .8, c[1] + (p[1] - c[1]) * .8), sg * th * .92) for p in ring] + [W(p, sg * th * .35) for p in ring], [uz * sg] * (n + 1) + [unit(uz * sg * .4 + ux * (p[0] - c[0]) + uy * (p[1] - c[1])) if 1 else 0 for p in ring], [colour(c)] + [colour(p) for p in ring] * 2,
                [(0, 1 + i, 1 + (i + 1) % n) for i in range(n)] + [t for i in range(n) for t in ((1 + i, 1 + n + i, 1 + (i + 1) % n), (1 + (i + 1) % n, 1 + n + i, 1 + n + (i + 1) % n))])
        s.put([W(p, z) for p in ring for z in (th * .35, -th * .35)], [unit(ux * (p[0] - c[0]) + uy * (p[1] - c[1])) for p in ring for z in (0, 0)], [colour(p) for p in ring for z in (0, 0)], [t for i in range(n) for a in (2 * i,) for b in (2 * ((i + 1) % n),) for t in ((a, a + 1, b), (a + 1, b + 1, b))])
def swag(a, b, sag, step):  # from a to b, hanging
    a, b = np.array(a, float), np.array(b, float); n = max(3, int(np.linalg.norm(b - a) / step)); return [a + (b - a) * i / n - np.array((0, 1, 0)) * sag * 4 * (i / n) * (1 - i / n) for i in range(n + 1)]
def bow(m, at, ux, k=1.0, c=CLOTH):
    ux = unit(ux); uy = np.array((0, 1, 0))
    for sg in (1, -1):
        m.slab([(12 * sg * k, 2 * k)] + [(x * sg * k, y * k) for x, y in ((0, 0), (10, 9), (22, 11), (24, 1), (20, -8), (9, -5))], at, ux, uy, 3 * k, lambda p: c)
        m.slab([(8 * sg * k, -14 * k)] + [(x * sg * k, y * k) for x, y in ((0, 0), (6, -3), (17, -25), (11, -23), (8, -29), (-1, -5))], at, ux, uy, 2 * k, lambda p: tuple(int(q * .8) for q in c))
    m.ball(at + np.cross(ux, uy) * 2, 5 * k, c, n=6, rows=4)
def garland(m, pts, sag, thick=8, berries=True):
    for a, b in zip(pts, pts[1:]):
        path = swag(a, b, sag, 6); m.tube(path, thick, 6, lambda i, k: GREENS[(i * 2 + k) % 3], .5, .38)
        if berries:
            for i in range(3, len(path) - 2, 5): t = i * 2.4; m.ball(path[i] + np.array((math.cos(t) * thick * .5, math.sin(t) * thick * .7, 0)) + IN(path[i]) * thick * .9, 3.4, BERRY if i % 2 else SHINE, n=6, rows=4)
IN = lambda p: unit((-p[0], 0, -p[2]))  # towards the middle of the room
BULBS = ((255, 60, 40), (70, 255, 80), (255, 210, 60), (70, 130, 255), (255, 90, 220))
def lights(wires, sets, pts, sag=26, gap=21, dim=.30):
    k = 0
    for a, b in zip(pts, pts[1:]):
        path = swag(a, b, sag * min(1, np.linalg.norm(np.array(a) - b) / 190), 9); wires.tube(path, 1.5, 3, lambda i, k: (24, 52, 28)); L = np.linalg.norm(np.array(a, float) - b); n = max(2, int(L / gap)); full = swag(a, b, sag * min(1, L / 190), L / n - 1e-6)
        for i in range(n):
            f = (i + .5) / n; j = f * (len(path) - 1); q = path[int(j)] + (path[min(int(j) + 1, len(path) - 1)] - path[int(j)]) * (j % 1); c = BULBS[k % 5]; low = tuple(int(x * dim) for x in c); wires.ball(q - (0, 2.6, 0), 2.6, (30, 60, 34), n=5, rows=2)
            for s_, lit in ((0, k % 2 == 0), (1, k % 2 == 1)): sets[s_].ball(q - (0, 9.5, 0), 5.0, c if lit else low, True, 1.5, n=6, rows=4)
            k += 1
def stocking(m, at, ux, c, k=1.0):
    foot = [(-1, -22), (-10, 0), (10, 0), (10, -26), (17, -33), (27, -36), (30, -43), (26, -50), (10, -51), (-6, -49), (-12, -40), (-10, -24)]; m.slab([(x * k, y * k) for x, y in foot], at, ux, (0, 1, 0), 7 * k, lambda p: c)
    for part in ([(23, -43), (18, -33.5), (27, -35.5), (30.6, -43), (26.5, -50.6), (17, -51.4)], [(-7, -44), (-12.4, -36), (-5, -40), (-2, -50), (-6.4, -49.6), (-12.6, -41)]): m.slab([(x * k, y * k) for x, y in part], at, ux, (0, 1, 0), 7.8 * k, lambda p: FUR)
    m.slab([(x * k, y * k) for x, y in ((0, 2), (-13, -7), (13, -7), (14, 2), (13, 10), (-13, 10), (-14, 2))], at, ux, (0, 1, 0), 9.5 * k, lambda p: FUR)
def wreath(m, at, nrm, r, thick=9):
    ux = unit(np.cross((0, 1, 0), nrm)); at = np.array(at, float) + unit(nrm) * thick * .8; n = max(20, int(2 * math.pi * r / 6)) // 2 * 2; ring = [at + ux * r * math.sin(2 * math.pi * i / n) + np.array((0, 1, 0)) * r * math.cos(2 * math.pi * i / n) for i in range(n)]
    m.tube(ring, thick, 6, lambda i, k: GREENS[(i * 2 + k) % 3], .5236 * 2, .36, True)
    for i in range(1, n, 3): m.ball(ring[i] + unit(nrm) * thick * .8 + (0, 0, 0), 3.8, BERRY if i % 2 else SHINE, n=6, rows=4)
    bow(m, at + unit(nrm) * thick - np.array((0, 1, 0)) * r, ux, r / 38)
def tree(m, sets, at, h, w, seed):
    rs = random.Random(seed); at = np.array(at, float); m.tube([at, at + (0, h * .16, 0)], w * .14, 6, lambda i, k: (92, 58, 30)); tiers = 5
    for j in range(tiers):
        y0 = h * (.10 + .155 * j); y1 = y0 + h * (.30 if j < 4 else .24); rr = w * (1 - j * .175); n = 14; tw = rs.random() * 6; P, N, C, T = [], [], [], []
        for i in range(n):
            t = 2 * math.pi * i / n + tw; o = np.array((math.sin(t), 0, math.cos(t))); out = rr * (1.0 if i % 2 else .74); g = GREENS[1] if i % 2 else GREENS[2]
            P += [at + o * out + (0, y0 - (h * .028 if i % 2 else 0), 0), at + o * out * .55 + (0, y0 + (y1 - y0) * .42, 0)]; N += [unit(o + (0, .5, 0))] * 2; C += [g, GREENS[0]]
            if i % 2:
                tip = at + o * (out * .97) + (0, y0 - h * .028 - 4, 0)
                if (i // 2 + j) % 2: m.ball(tip, 6.2 - j * .5, ((214, 26, 22), (250, 196, 60), (60, 110, 230), (220, 220, 235))[(i // 2 + j * 2) % 4])
                else:
                    c = BULBS[(i + j) % 5]; q = at + o * out * .84 + (0, y0 + h * .02, 0)
                    for s_ in (0, 1): sets[s_].ball(q, 4.6, c if (i // 2 + j) // 2 % 2 == s_ else tuple(int(x * .3) for x in c), True, 1.4, n=6, rows=4)
        top = len(P); P.append(at + (0, y1, 0)); N.append((0, 1, 0)); C.append(GREENS[0]); under = len(P); P.append(at + (0, y0 + 6, 0)); N.append((0, -1, 0)); C.append(GREENS[2])
        for i in range(n): b = (i + 1) % n; T += [(2 * i, 2 * b, 2 * i + 1), (2 * b, 2 * b + 1, 2 * i + 1), (2 * i + 1, 2 * b + 1, top), (2 * i, under, 2 * b)]
        m.put(P, N, C, T)
        # tinsel round each tier
        m.tube([at + np.array((math.sin(a), 0, math.cos(a))) * rr * .74 + (0, y0 + (y1 - y0) * .20 + 3 * math.sin(a * 3), 0) for a in (2 * math.pi * i / 26 for i in range(26))], 2.3, 4, lambda i, k: (250, 200, 70) if (i + k) % 2 else (176, 120, 30), .4, .3, True)
    face = unit((-at[0], 0, -at[2])); ux = unit(np.cross((0, 1, 0), face)); q = [(0, 0)] + [((1 if i % 2 == 0 else .42) * h * .058 * math.sin(i * math.pi / 5), (1 if i % 2 == 0 else .42) * h * .058 * math.cos(i * math.pi / 5)) for i in range(10)]; m.slab(q, at + (0, h * .985, 0), ux, (0, 1, 0), 5, lambda p: (255, 226, 96))
def present(m, at, size, c, ribbon, turn):
    w, h, d = size; ux = np.array((math.cos(turn), 0, math.sin(turn))); uz = np.array((-math.sin(turn), 0, math.cos(turn))); at = np.array(at, float)
    def box(x0, x1, y0, y1, z0, z1, col):
        for n, u, v, o in (((1, 0, 0), (0, 0, 1), (0, 1, 0), (x1, y0, z0)), ((-1, 0, 0), (0, 0, 1), (0, 1, 0), (x0, y0, z0)), ((0, 0, 1), (1, 0, 0), (0, 1, 0), (x0, y0, z1)), ((0, 0, -1), (1, 0, 0), (0, 1, 0), (x0, y0, z0)), ((0, 1, 0), (1, 0, 0), (0, 0, 1), (x0, y1, z0))):
            e = np.array((x1 - x0, y1 - y0, z1 - z0)); u, v, o = np.array(u) * e, np.array(v) * e, np.array(o, float); W = lambda p: at + ux * p[0] + np.array((0, 1, 0)) * p[1] + uz * p[2]; nn = ux * n[0] + np.array((0, 1, 0)) * n[1] + uz * n[2]; m.put([W(o), W(o + u), W(o + u + v), W(o + v)], [nn] * 4, [tuple(int(x * .8) for x in col)] * 2 + [col] * 2, [(0, 1, 2), (0, 2, 3)])
    box(-w, w, 0, h, -d, d, c); box(-w - .8, w + .8, 0, h + .8, -d * .16, d * .16, ribbon); box(-w * .16, w * .16, 0, h + .9, -d - .8, d + .8, ribbon); bow(m, at + (0, h + 5, 0), unit(ux + uz), .55 * w / 20, ribbon)
def bar():
    still, a, b = Deco(), Deco(), Deco(); sets = (a, b); L = lambda pts, **k: lights(still, sets, [np.array(p, float) + IN(p) * 16 - (0, 3, 0) for p in pts], **k)
    L([(-822, 455, 109), (-745, 439, -20), (-735, 438, -146), (-711, 441, -341), (-655, 437, -520), (-613, 433, -702), (-494, 465, -757), (-346, 499, -790), (-157, 500, -779), (102, 499, -782), (309, 488, -775), (535, 478, -780), (735, 466, -790)])
    L([(723, 464, 248), (718, 457, 408), (600, 456, 575), (497, 466, 785), (325, 464, 905)]); L([(205, 330, 804), (28, 326, 804), (-140, 322, 804)], sag=18); L([(-172, 454, 808), (-326, 482, 706), (-463, 475, 566), (-602, 482, 440), (-682, 468, 352)])
    mantel = lambda z, y, out=7: np.array((746 - (z + 350) * .1365 - out, y, z), float)
    garland(still, [mantel(z, 286) for z in (-352, -217, -82, 53, 186)], 20, 9)
    for z in (-352, -217, -82, 53, 186): bow(still, mantel(z, 288, 14), unit((.135, 0, -1)), .9)
    along = unit((.135, 0, -1))
    for z, c in ((-285, CLOTH), (-150, (30, 104, 44)), (-15, CLOTH), (120, (30, 104, 44))): stocking(still, mantel(z, 246, 9), along, c, 1.05)
    for p, q, n in (((-365, 160, -608), (110, 160, -543), 4), ((390, 158, -513), (700, 158, -568), 3)):
        e = [np.array(p, float) + (np.array(q, float) - p) * i / n for i in range(n + 1)]; garland(still, e, 24, 8)
        for x in e: bow(still, x + (0, 2, 7), (1, 0, .14), .8)
    wreath(still, (-816, 387, -191), (.95, 0, .30), 33, 8); wreath(still, (-544, 262, 663), (.63, 0, -.78), 56, 12); wreath(still, (742, 352, -20), (-.98, 0, -.12), 34, 8)
    tree(still, sets, (-628, 0, 420), 330, 92, 3); tree(still, sets, (385, 0, 800), 285, 74, 8)
    for at, size, c, rb, t in (((-545, 0, 385), (20, 26, 17), (176, 24, 28), SHINE, .5), ((-560, 0, 445), (15, 18, 19), (34, 70, 170), (236, 236, 240), 1.1), ((-600, 0, 330), (24, 17, 17), (30, 110, 52), (220, 30, 30), .2), ((318, 0, 742), (17, 22, 16), (30, 110, 52), SHINE, .7), ((372, 0, 712), (21, 15, 15), (176, 24, 28), (236, 236, 240), 2.2)): present(still, at, size, c, rb, t)
    return still, a, b
if __name__ == '__main__':
    f = []; out(f, 'plaque_snow', plaque_snow())
    for n, m in zip(('bar', 'bar_lights_a', 'bar_lights_b'), bar()): out(f, n, m)
    with open(R + '/host/assets/christmas.bin', 'wb') as o:  # how many, each one's length in 16 bit numbers, then all of them
        o.write(np.array([len(f)] + [len(d) for _, d in f], '<u4').tobytes()); [o.write(d.tobytes()) for _, d in f]; print(o.tell(), 'bytes')
