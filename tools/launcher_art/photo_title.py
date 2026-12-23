# Photo Mode's title in the letters of the game's PAUSED: host/assets/menu/photo_mode.png.
# P, D and E are PAUSED's own (the HD Icons pack's pieces: textures by GameBeast92, modified, CC BY 4.0, see README);
# H, O, T and M, which it doesn't have, are drawn to match: the same strokes, gold bevel and dark metal.
#   .venv/bin/python tools/launcher_art/photo_title.py PIECES_DIR      (icons_work/all/mixed)
import glob, os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
from scipy import ndimage as nd

pieces = Image.new('RGBA', (768, 256))
for i, name in enumerate(('99779e63', 'a895d558', 'd8a40d5d')):
    pieces.paste(Image.open(glob.glob(os.path.join(sys.argv[1], name + '*.png'))[0]).convert('RGBA'), (i * 256, 0))
labels, _ = nd.label(np.asarray(pieces)[..., 3] > 100)

def cut(x, y):
    mask = nd.binary_dilation(labels == labels[y, x], iterations=2)
    ys, xs = np.where(mask)
    out = np.asarray(pieces).copy(); out[..., 3] = np.where(mask, out[..., 3], 0)
    return Image.fromarray(out).crop((xs.min(), ys.min(), xs.max() + 1, ys.max() + 1))

FINE = 4
def smooth(edges, x):  # colours at x between (position, colour) stops
    at = [e[0] for e in edges]
    return np.stack([np.interp(x, at, [e[1][c] for e in edges]) for c in range(3)], -1)

def make(size, draw, seed):
    w, h = size; pad = 6
    m = Image.new('L', ((w + pad * 2) * FINE, (h + pad * 2) * FINE), 0)
    draw(ImageDraw.Draw(m), lambda pts: [((x + pad) * FINE, (y + pad) * FINE) for x, y in pts])
    inside = np.asarray(m.filter(ImageFilter.GaussianBlur(FINE * 0.8))) > 127
    depth = nd.distance_transform_edt(inside) / FINE
    soft = nd.gaussian_filter(depth, FINE * 0.7)
    gy, gx = np.gradient(soft); n = np.hypot(gx, gy) + 1e-6
    lit = (-gx / n) * 0.85 + (gy / n) * 0.35            # the bevel's outward side: bright to the right, dark to the left
    lit = np.clip(0.5 + 0.55 * lit, 0, 1)
    rng = np.random.default_rng(seed)
    brush = nd.gaussian_filter(rng.normal(size=inside.shape), (FINE * 0.35, FINE * 5)); brush /= brush.std()
    gold = smooth([(0, (44, 30, 6)), (0.3, (120, 88, 24)), (0.6, (196, 158, 56)), (0.85, (248, 214, 92)), (1, (255, 246, 170))], np.clip(lit + 0.05 * brush, 0, 1))
    yy = (np.arange(inside.shape[0])[:, None] / FINE - pad) / h * np.ones(inside.shape)
    metal = smooth([(0, (84, 62, 108)), (0.16, (104, 80, 128)), (0.34, (34, 20, 40)), (0.5, (10, 5, 14)), (0.62, (60, 40, 74)),
                    (0.74, (134, 100, 160)), (0.86, (74, 52, 92)), (1, (28, 16, 36))], yy)
    # White glints where the metal meets the lit bevel, high and low.
    glint = np.clip(1 - np.abs(depth - 13.5) / 3.5, 0, 1) * np.clip((lit - 0.80) * 6, 0, 1) * (np.exp(-((yy - 0.16) / 0.08) ** 2) + np.exp(-((yy - 0.72) / 0.08) ** 2))
    metal = metal + (255 - metal) * np.clip(glint * 1.4, 0, 1)[..., None]
    rim = np.clip((11.0 - depth) * 1.5, 0, 1)[..., None]
    colour = metal * (1 - rim) + gold * rim
    groove = np.clip(1 - np.abs(depth - 11) / 1.2, 0, 1)[..., None] * 0.55
    edge = np.clip(1 - depth / 1.6, 0, 1)[..., None] * 0.75
    colour = colour * (1 - groove) * (1 - edge)
    out = np.dstack([np.clip(colour, 0, 255), inside * 255.0]).astype(np.uint8)
    big = Image.fromarray(out, 'RGBA')
    pre = np.asarray(big).astype(float); pre[..., :3] *= pre[..., 3:] / 255
    small = np.asarray([np.asarray(Image.fromarray(pre[..., c].astype(np.uint8)).resize((w + pad * 2, h + pad * 2), Image.BOX), float) for c in range(4)]).transpose(1, 2, 0)
    small[..., :3] = np.where(small[..., 3:] > 0, small[..., :3] * 255 / np.maximum(small[..., 3:], 1), 0)
    im = Image.fromarray(np.clip(small, 0, 255).astype(np.uint8), 'RGBA')
    return im.crop(im.getbbox())

def H(d, p):
    d.polygon(p([(2, 2), (42, 0), (43, 56), (82, 54), (81, 0), (121, -2), (124, 152), (84, 154), (83, 92), (43, 94), (44, 154), (0, 156)]), fill=255)
def T(d, p):
    d.polygon(p([(0, 6), (124, 0), (126, 40), (84, 41), (88, 156), (44, 158), (45, 43), (1, 46)]), fill=255)
def M(d, p):
    d.polygon(p([(28, 2), (62, 0), (91, 66), (117, -2), (152, 0), (178, 150), (136, 154), (125, 82), (102, 136), (80, 137), (55, 84), (45, 156), (0, 152)]), fill=255)
def O(tilt):
    def draw(d, p):
        t = np.linspace(0, 2 * np.pi, 160)
        def ring(rx, ry, power=1.0):
            x, y = rx * np.cos(t), ry * np.sin(t)
            return [(76 + a * np.cos(tilt) - b * np.sin(tilt), 79 + a * np.sin(tilt) + b * np.cos(tilt)) for a, b in zip(x, y)]
        d.polygon(p(ring(70, 78)), fill=255); d.polygon(p(ring(28, 36)), fill=0)
    return draw

P, D, E = cut(30, 180), cut(630, 180), cut(520, 180)
word = [(P, 0, -6), (make((126, 158), H, 1), 6, 2), (make((152, 158), O(0.25), 2), -4, -4), (make((128, 160), T, 3), 5, 3), (make((152, 158), O(-0.3), 4), -2, -2), None,
        (make((180, 158), M, 5), 2, 1), (make((152, 158), O(0.2), 6), 3, -3), (D, 0, 3), (E, -3, 0)]
sheet = Image.new('RGBA', (1600, 260)); x = 20
for item in word:
    if item is None: x += 58; continue
    letter, turn, up = item
    letter = letter.rotate(turn * 0.8, Image.BICUBIC, expand=True)
    sheet.alpha_composite(letter, (x, 130 - letter.height // 2 + up)); x += letter.width - 5
shadow = Image.new('RGBA', sheet.size, (0, 0, 0, 0)); a = sheet.getchannel('A')
shadow.putalpha(a.filter(ImageFilter.MaxFilter(5)).filter(ImageFilter.GaussianBlur(3)).point(lambda v: int(v * 0.85)))
out = Image.new('RGBA', sheet.size); out.alpha_composite(shadow, (3, 6)); out.alpha_composite(sheet)
out = out.crop(out.getbbox())
out.save(os.path.join(os.path.dirname(__file__), '..', '..', 'host', 'assets', 'menu', 'photo_mode.png'), optimize=True)
print(out.size)
