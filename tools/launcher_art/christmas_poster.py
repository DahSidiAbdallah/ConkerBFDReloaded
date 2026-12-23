# The Christmas launcher poster (host/assets/poster_christmas): Photo Mode pictures of Windy (tools/launcher_art/christmas): Conker
# with the Santa Hat, the Rifle and the Cash Grin, and the same view without him (behind), so he's cut out by their difference;
# and the scene he's put in, turned to a snowy night with lights along the railing, all drawn here.
#   .venv/bin/python tools/launcher_art/christmas_poster.py [preview.jpg]
import os, shutil, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
from scipy import ndimage as nd

here = os.path.dirname(os.path.abspath(__file__)); assets = os.path.join(here, '..', '..', 'host', 'assets')
W, H = 1920, 1080
rng = np.random.default_rng(25)
load = lambda n: np.asarray(Image.open(os.path.join(here, 'christmas', n + '.png')).convert('RGB').resize((W, H), Image.LANCZOS), float)
scene, with_him, behind = load('scene'), load('conker'), load('behind')
yy, xx = np.mgrid[0:H, 0:W].astype(float)

def blur(a, s): return nd.gaussian_filter(a, s if a.ndim == 2 else (s, s, 0))
def mix(a, b, t): return a * (1 - t[..., None]) + np.asarray(b, float) * t[..., None]
def cloud(scale, seed):
    r = np.random.default_rng(seed); out = np.zeros((H, W)); k = 1.0
    for s in (scale, scale / 2, scale / 4):
        small = r.normal(size=(int(H / s) + 3, int(W / s) + 3)); out += k * nd.zoom(small, (H / (small.shape[0] - 2), W / (small.shape[1] - 2)), order=3)[:H, :W]; k *= 0.5
    return (out - out.mean()) / out.std()

# Conker, cut out.
differs = np.abs(with_him - behind).max(-1) > 12
label, n = nd.label(nd.binary_closing(differs, iterations=3))
body = nd.binary_fill_holes(label == 1 + np.argmax(nd.sum(differs, label, range(1, n + 1))))
body = nd.binary_opening(body, iterations=2)
# Gaps (the hat's loop, the rifle's strap) show the brown view behind him: open again.
same = (np.abs(with_him - behind).max(-1) < 9) & (behind[..., 0] > behind[..., 2] + 14)
spots, n = nd.label(nd.binary_opening(same, iterations=1) & body)
sizes = nd.sum(same, spots, range(1, n + 1))
body &= ~nd.binary_dilation(np.isin(spots, 1 + np.where(sizes > 90)[0]), iterations=2)
body[985:, 925:1115] = False # (the end of the strap, under the snow)
him = np.dstack([with_him, blur(nd.binary_erosion(body, iterations=1).astype(float), 0.8) * 255])

# The night: the scene in moonlight, the empty part above the trees a starry sky.
scene[:70, :640] = scene[140:70:-1, :640] # (a strip of the world's far end over the rock)
light = scene.mean(-1)
night = light[..., None] / 255 * np.array([120, 160, 235.0]) * 0.95 + scene * np.array([0.16, 0.17, 0.26])
sky_mask = blur(((nd.maximum_filter(light, 3) < 6) & (yy < 520) | (yy < 70) & (xx > 640 + 25 * np.sin(yy / 9))).astype(float), 0.9)
sky = np.dstack([np.interp(yy, [0, 520], c) for c in ((8, 40), (14, 66), (44, 128))])
sky += np.clip(cloud(260, 3), 0, 3)[..., None] * np.array([7, 10, 18])
stars = np.zeros((H, W))
for _ in range(230): stars[rng.integers(0, 420), rng.integers(0, W)] = rng.uniform(80, 420)
stars = blur(stars, 0.9) * 5
moon_at = (1480, 150); d = np.hypot(xx - moon_at[0], yy - moon_at[1])
moon = np.clip(66 - d, 0, 1); face = 1 - 0.10 * np.clip(cloud(40, 8), -1, 2)
sky += np.minimum(stars, 235)[..., None]
sky = mix(sky, np.array([246, 244, 224.0]) * face[..., None], moon)
sky += (np.exp(-np.clip(d - 60, 0, None) / 90) * 70 * (1 - moon))[..., None] * np.array([0.75, 0.9, 1.2])
picture = mix(night, sky, sky_mask)

# Snow on the ground, deeper towards us, with the planks showing through a little at the back.
edge = np.interp(xx[0], [0, 420, 830, 1200, 1560, W], [600, 655, 668, 676, 688, 700]) + 7 * nd.gaussian_filter1d(rng.normal(size=W), 26) * 5
ground = blur((yy > edge[None, :]).astype(float), 2.2)
shade = 0.90 + 0.028 * cloud(170, 5) + 0.014 * cloud(16, 6) + 0.10 * (blur(light, 9) - 60) / 60 * np.clip((760 - yy) / 120, 0, 1)
shade *= np.interp(yy, [650, 760, H], [0.86, 1.02, 1.12])
snow = np.clip(shade, 0.35, 1.12)[..., None] * np.array([186, 208, 246.0])
sparkle = np.zeros((H, W)); sparkle[rng.integers(690, H, 700), rng.integers(0, W, 700)] = 1
snow += blur(sparkle, 0.7)[..., None] * 260
picture = mix(picture, snow, ground)

# The railing: a cap of snow, and a string of lights hung from it.
rail_x = [-20, 250, 520, 790, 1040, 1310, 1610, W + 20]; rail_y = [466, 474, 484, 486, 452, 396, 288, 170]
rail = np.interp(np.arange(W), rail_x, rail_y); rail = nd.gaussian_filter1d(rail, 45, mode='nearest')
lumps = 9 + 3.2 * nd.gaussian_filter1d(rng.normal(size=W), 13) * 5 + np.interp(np.arange(W), [0, 1000, W], [0, 2, 9])
cap = blur(((yy < rail[None, :] + 3) & (yy > (rail - lumps)[None, :])).astype(float), 1.0)
picture = mix(picture, np.array([222, 234, 255.0]) * np.clip(1.02 - (yy - (rail - lumps)[None, :]) * 0.016, 0.62, 1.05)[..., None], cap)
glow = np.zeros((H, W, 3)); bulbs = Image.new('RGBA', (W * 2, H * 2)); draw = ImageDraw.Draw(bulbs)
colours = [(255, 58, 44), (255, 200, 50), (70, 225, 90), (70, 150, 255), (255, 105, 210)]
hooks = [int(v) for v in (-30, 210, 450, 690, 930, 1180, 1440, 1710, 1990)]; k = 0
height = lambda x: float(np.interp(x, np.arange(W), rail)) if 0 <= x < W else (rail[0] if x < 0 else rail[-1] - (x - W) * 0.4)
for a, b in zip(hooks, hooks[1:]):
    points = []
    for t in np.linspace(0, 1, 41):
        points.append((a + (b - a) * t, height(a) * (1 - t) + height(b) * t + 8 + 4 * 46 * t * (1 - t)))
    draw.line([(x * 2, y * 2) for x, y in points], fill=(14, 34, 22, 255), width=5)
    for i in range(4, 41, 8):
        x, y = points[i]; c = colours[k % 5]; k += 1; s = float(np.interp(x, [0, 1000, W], [1.0, 1.05, 1.55]))
        draw.rectangle([(x - 3 * s) * 2, (y - 1) * 2, (x + 3 * s) * 2, (y + 6 * s) * 2], fill=(20, 60, 34, 255))
        draw.ellipse([(x - 6 * s) * 2, (y + 4 * s) * 2, (x + 6 * s) * 2, (y + 21 * s) * 2], fill=c + (255,))
        draw.ellipse([(x - 3 * s) * 2, (y + 7 * s) * 2, (x + 1 * s) * 2, (y + 13 * s) * 2], fill=(255, 255, 240, 255))
        x0, y0 = int(x), int(y + 12 * s)
        if 0 <= x0 < W and 0 <= y0 < H: glow[y0, x0] += np.array(c) * s * s
bulbs = np.asarray(bulbs.resize((W, H), Image.LANCZOS), float)
halo = blur(glow, 9) * 420 + blur(glow, 34) * 2100 + blur(glow, 90) * 4200
halo = halo / 255
picture = mix(picture, bulbs[..., :3], bulbs[..., 3] / 255)
picture = picture + halo * (0.25 + 0.75 * picture / 255) * 0.75

def flakes(count, low, high, strength, soft, seed):
    r = np.random.default_rng(seed); layer = Image.new('L', (W, H)); d = ImageDraw.Draw(layer)
    for _ in range(count):
        x, y, s = r.uniform(0, W), r.uniform(0, H), r.uniform(low, high); d.ellipse([x - s, y - s * 1.08, x + s, y + s * 1.08], fill=int(r.uniform(0.55, 1) * 255))
    return np.asarray(layer.filter(ImageFilter.GaussianBlur(soft)), float) / 255 * strength
flake = [236, 243, 255]
picture = mix(picture, flake, flakes(900, 0.8, 2.2, 0.75, 0.7, 1)); picture = mix(picture, flake, flakes(260, 2.0, 3.8, 0.8, 1.2, 2))

# Conker: a little smaller, standing in the snow between the logo and the buttons.
ys, xs = np.where(body); box = (xs.min() - 4, ys.min() - 4, xs.max() + 5, ys.max() + 5)
size = 0.93; cut = Image.fromarray(np.clip(him, 0, 255).astype(np.uint8), 'RGBA').crop(box)
cut = cut.resize((round(cut.width * size), round(cut.height * size)), Image.LANCZOS)
at = (650, 1046 - cut.height); layer = Image.new('RGBA', (W, H)); layer.paste(cut, at)
layer = np.asarray(layer, float); alpha = layer[..., 3] / 255
feet = (905, 972); tip = (1385, 1036)
shadow = np.exp(-(((xx - feet[0]) / 225) ** 2 + ((yy - feet[1]) / 32) ** 2) ** 1.3) * 0.66
shadow = np.maximum(shadow, np.exp(-(((xx - tip[0] + 90) / 170) ** 2 + ((yy - tip[1]) / 16) ** 2)) * 0.42)
picture = picture * (1 - shadow[..., None] * np.array([0.92, 0.82, 0.62]))
colour = layer[..., :3] * np.array([0.98, 1.0, 1.08]) * 1.06
slope = np.gradient(blur(alpha, 5), axis=1)
colour += (np.clip(-slope * 26, 0, 1) * 70)[..., None] * np.array([0.75, 0.95, 1.3]) + blur(halo, 30) * 16
picture = mix(picture, np.clip(colour, 0, 255), alpha)
# The snow he stands in, over the soles; then the nearest flakes.
drift = 972 + 3 * nd.gaussian_filter1d(rng.normal(size=W), 18) * 5
picture = mix(picture, snow * 0.98, blur((yy > drift[None, :]).astype(float), 2.5) * np.clip(1 - np.abs(xx - feet[0]) / 190, 0, 1) ** 0.4)
picture = mix(picture, flake, flakes(60, 4.0, 8.5, 0.62, 2.6, 3))
left = np.clip((0.42 - xx / W) / 0.42, 0, 1) ** 1.4 * 0.50
picture = picture * (1 - left[..., None])

folder = os.path.join(assets, 'poster_christmas'); os.makedirs(folder, exist_ok=True)
Image.fromarray(np.clip(picture, 0, 255).astype(np.uint8)).save(os.path.join(folder, 'full.png'), optimize=True)
shutil.copy(os.path.join(assets, 'poster', 'shade.png'), os.path.join(folder, 'shade.png'))
open(os.path.join(folder, 'layout.txt'), 'w').write('2560 1440\nfull.png 0 0 2560 1440 full\nshade.png 1460 440 1100 1000 shade\nposter/logo.png 52 68 838 1185 logo\n')
if len(sys.argv) > 1:
    p = Image.open(os.path.join(folder, 'full.png')).convert('RGBA'); logo = Image.open(os.path.join(assets, 'poster', 'logo.png')).convert('RGBA').resize((628, 889))
    p.alpha_composite(logo, (39, 51)); p.convert('RGB').resize((1440, 810)).save(sys.argv[1], quality=90)
