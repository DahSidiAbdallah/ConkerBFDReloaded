# flicker_watch.py RUN...: goes through recordings (BURST in abrun.sh: frames right after each other) and finds what blinks; see
# flicker_watch.cpp. What only moves counts for nothing. Prints the share of the picture and the worst places; snaps/ab/RUN_watch.png
# shows how often each place of the screen blinked, RUN_watch.npy keeps all of it.
import glob, os, subprocess, sys
import numpy as np
from PIL import Image
D = '/mnt/c/ConkerRecompWin/snaps/ab/'; here = os.path.dirname(os.path.abspath(__file__)); tool = '/tmp/flicker_watch'
if not os.path.exists(tool) or os.path.getmtime(tool) < os.path.getmtime(here + '/flicker_watch.cpp'):
    subprocess.run(['g++', '-O3', '-march=native', '-ffast-math', '-std=c++17', '-pthread', '-o', tool, here + '/flicker_watch.cpp'], check=True)
for run in sys.argv[1:]:
    f = sorted(glob.glob(D + run + '/Conker_burst*.png'), key=lambda n: int(n.split('_')[-1][:-4]))[:int(os.environ.get('MOST', 100))]
    p = [np.asarray(Image.open(x).convert('RGB')) for x in f]; h, w = p[0].shape[:2]
    r = subprocess.run([tool, str(w), str(h), str(len(p))], input=b''.join(x.tobytes() for x in p), stdout=subprocess.PIPE, check=True).stdout
    m = np.frombuffer(r, np.uint8).reshape(len(p) - 2, h, w); on = m > 20; share = 100 * on.mean((1, 2)); heat = on.mean(0)
    print(run, 'blinks: %.3f%% of the picture, %.3f%% a lot, worst frame %.3f%% (%d)' % (share.mean(), 100 * (m > 50).mean(), share.max(), 1 + share.argmax()))
    cells = heat[:h // 72 * 72, :w // 72 * 72].reshape(h // 72, 72, w // 72, 72).mean((1, 3))
    print('   worst at', ' '.join('%d,%d (%.1f%%)' % (k % cells.shape[1] * 72 + 36, k // cells.shape[1] * 72 + 36, 100 * cells.ravel()[k]) for k in np.argsort(-cells.ravel())[:5]))
    np.save(D + run + '_watch.npy', m); Image.fromarray(np.clip(heat * 1000, 0, 255).astype(np.uint8)).save(D + run + '_watch.png')
