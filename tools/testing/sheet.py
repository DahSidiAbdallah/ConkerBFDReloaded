# sheet.py NAME COLUMNS PATTERN: a run's pictures side by side, in snaps/ab/NAME.jpg
import glob, os, sys
from PIL import Image
d = '/mnt/c/ConkerRecompWin/snaps/ab/'
name, columns = sys.argv[1], int(sys.argv[2])
f = sorted(glob.glob(d + name + '/' + sys.argv[3]), key=os.path.getmtime)
print(len(f), 'pictures')
if f:
    w = 1920 // columns
    ims = [Image.open(p).convert('RGB') for p in f]
    h = ims[0].height * w // ims[0].width
    o = Image.new('RGB', (1920, h * ((len(f) + columns - 1) // columns)))
    for i, m in enumerate(ims): o.paste(m.resize((w, h)), (i % columns * w, i // columns * h))
    o.save(d + name + '.jpg', quality=88)
