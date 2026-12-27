# tour_report.py RUN ROOM:ENTRANCE...: what tour.sh found, a line for each room, added to snaps/ab/tour.csv too.
import glob, os, re, subprocess, sys
import numpy as np
from PIL import Image, ImageDraw
D = '/mnt/c/ConkerRecompWin/snaps/ab/'; here = os.path.dirname(os.path.abspath(__file__)); tool = '/tmp/flicker_watch'
if not os.path.exists(tool) or os.path.getmtime(tool) < os.path.getmtime(here + '/flicker_watch.cpp'):
    subprocess.run(['g++', '-O3', '-march=native', '-ffast-math', '-std=c++17', '-pthread', '-o', tool, here + '/flicker_watch.cpp'], check=True)
run, rooms = sys.argv[1], sys.argv[2:]
log = open(D + run + '/host_run.log', 'rb').read().replace(b'\0', b'').decode('latin1')
parts = re.split(r'\[testing\] warp to room ([0-9A-F]+) entrance \d+', log); seen = {}
for i in range(1, len(parts) - 1, 2): seen[parts[i]] = seen.get(parts[i], '') + parts[i + 1]
def blinks(letter):
    f = sorted(glob.glob(D + run + '/Conker_burst_%s_*.png' % letter))
    if len(f) < 4: return None, None
    p = [np.asarray(Image.open(x).convert('RGB')) for x in f]; h, w = p[0].shape[:2]
    r = subprocess.run([tool, str(w), str(h), str(len(p))], input=b''.join(x.tobytes() for x in p), stdout=subprocess.PIPE, check=True).stdout
    return 100 * (np.frombuffer(r, np.uint8) > 20).mean(), Image.fromarray(p[3]).resize((480, 270))
sheet = Image.new('RGB', (1920, 274 * ((len(rooms) + 1) // 2))); out = open(D + 'tour.csv', 'a')
before = '?'
for i, room in enumerate(rooms):
    number = room.split(':')[0].upper(); text = seen.get(number, ''); wrong = []
    on, a = blinks(chr(65 + i * 2)); off, b = blinks(chr(66 + i * 2))
    card = [(float(x), float(y)) for x, y in re.findall(r'whole frame ([\d.]+) ms.*?next ([\d.]+),', text)]; ms = max([x for x, _ in card[1:4]] or [0]); pace = max([y for _, y in card[1:4]] or [0])
    if a is None: wrong.append('NO PICTURE')
    now = re.findall(r'\[now\] room ([0-9A-F]+)', text)
    where = now[-1] if now else before
    if where != number: wrong.append('NOT REACHED (in %s)' % where)
    before = where
    if 'exception' in text: wrong.append('EXCEPTION')
    if on is not None and off is not None and on > 0.15 and on > off * 1.5 + 0.05: wrong.append('FLICKERS')
    if ms > 11: wrong.append('HEAVY')
    if pace > 19: wrong.append('SLOW')
    if a is not None and np.asarray(a).mean() < 6: wrong.append('DARK PICTURE')
    line = '%s,%.1f,%.1f,%s,%s,%s' % (number, ms, pace, '-' if on is None else '%.2f' % on, '-' if off is None else '%.2f' % off, ' '.join(wrong) or 'ok')
    print(line); out.write(run + ',' + line + '\n')
    for k, m in enumerate((a, b)):
        if m is not None: sheet.paste(m, (i % 2 * 960 + k * 480, i // 2 * 274))
    ImageDraw.Draw(sheet).text((i % 2 * 960 + 6, i // 2 * 274 + 4), number + ' ' + ' '.join(wrong), fill=(255, 255, 0), font_size=22)
sheet.save(D + run + '.jpg', quality=85)
