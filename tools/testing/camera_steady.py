# camera_steady.py RUN...: how steady the camera was in camera_walk.sh's runs, for each room. From one frame of the game to the next, of
# what the player didn't ask for: jumps (the distance to Conker changes by more than 12%), pumping (in and out again, or out and in, by more
# than 15% within a second, times a minute), swings (it turns or tilts by itself by more than 3 degrees), near (less than 90 from him),
# the mean and the 99th of 100 of how much the picture turned or came nearer by itself, and jerks: how much that changes from one frame to
# the next (a glide has little, a jump or a wobble a lot; the mean, times 100). With --all the runs are taken together.
import re, sys, math
alltogether = '--all' in sys.argv; sys.argv = [a for a in sys.argv if a != '--all']; grand = {}
from collections import defaultdict
for run in sys.argv[1:]:
    rooms = defaultdict(list)
    for l in open('/mnt/c/ConkerRecompWin/snaps/ab/%s/host_run.log' % run, errors='replace'):
        m = re.match(r'\[eye\] (.*)', l)
        if m:
            p = m[1].split(); v = [float(x) for x in p[:1] + p[2:]]
            if all(map(math.isfinite, v)) and len(v) == 10: rooms[p[1][-2:]].append(v)
    total = [0] * 5
    for room, f in rooms.items():
        jumps = swings = near = n = pumps = 0; moved = []; jerks = []; last = None; turn = None; ends = []
        for a, b in zip(f, f[1:]):
            if not 0 < b[0] - a[0] < 0.12: turn = last = None; continue
            ra, rb = [[q[i + 1] - q[i + 4] for i in range(3)] for q in (a, b)]
            da, db = [math.sqrt(sum(x * x for x in r)) for r in (ra, rb)]
            if da < 1 or db < 1: continue
            if math.dist(a[4:7], b[4:7]) > 250: turn = last = None; continue # (he was put somewhere else)
            wrap = lambda x: (x + 180) % 360 - 180
            az = [math.degrees(math.atan2(r[2], r[0])) for r in (ra, rb)]; el = [math.degrees(math.asin(r[1] / d)) for r, d in ((ra, da), (rb, db))]
            side = wrap(az[1] - az[0] - (b[7] - a[7])) * math.cos(math.radians(el[1])); up = el[1] - el[0] - (b[8] - a[8])
            n += 1; jumps += abs(db - da) > 0.12 * max(da, db); swing = math.hypot(side, up); swings += swing > 3; near += db < 90
            moved.append(swing + abs(math.log(db / da)) * 30)
            way = (side, up, math.log(db / da) * 30)
            if last: jerks.append(math.dist(way, last))
            last = way
            if turn is None: turn = [b[0], db, 0]
            # the distance's turning points
            if turn[2] == 0:
                if abs(db - turn[1]) > 0.15 * turn[1]: turn = [b[0], db, 1 if db > turn[1] else -1]; ends = [b[0]]
            elif (db - turn[1]) * turn[2] > 0: turn[0], turn[1] = b[0], db
            elif abs(db - turn[1]) > 0.15 * max(turn[1], db):
                pumps += b[0] - turn[0] < 1.0; turn = [b[0], db, -turn[2]]
        if n < 30: continue
        moved.sort(); minute = n / 30 / 60
        if not alltogether: print('%-10s room %s %4d frames: jumps %5.1f/min  pumping %5.1f/min  swings %5.1f/min  near %4.1f%%  unasked mean %.2f, 99%% %.2f  jerks %.0f' % (run, room, n, jumps / minute, pumps / minute, swings / minute, 100 * near / n, sum(moved) / n, moved[int(n * .99)], 100 * sum(jerks) / max(len(jerks), 1)))
        g = grand.setdefault(room, [0] * 7)
        for i, x in enumerate((jumps, pumps, swings, near, sum(moved), sum(jerks), n)): g[i] += x
        for i, x in enumerate((jumps, pumps, swings, near, sum(moved))): total[i] += x
        total.append(n)
    n = sum(total[5:]) or 1; k = 1800 / n
    if not alltogether: print('%-10s ALL     %4d frames: jumps %5.1f/min  pumping %5.1f/min  swings %5.1f/min  near %4.1f%%  unasked mean %.2f' % (run, n, total[0] * k, total[1] * k, total[2] * k, 100 * total[3] / n, total[4] / n))
if alltogether:
    grand['ALL'] = [sum(x) for x in zip(*grand.values())]
    for room, g in grand.items():
        n = g[6]; k = 1800 / n; print('%-4s %6d frames: jumps %5.1f/min  pumping %5.1f/min  swings %5.1f/min  near %4.1f%%  unasked mean %.2f  jerks %.0f' % (room, n, g[0] * k, g[1] * k, g[2] * k, 100 * g[3] / n, g[4] / n, 100 * g[5] / n))
