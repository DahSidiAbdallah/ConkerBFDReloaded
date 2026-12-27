#!/usr/bin/env bash
# camera_walk.sh NAME SEED STATE "room:entrance ..." : Conker walks and runs about at random (the same way for the same SEED), 15 s from
# each place, while the right stick turns and tilts the camera now and then. camera_steady.py NAME then says how steady it was.
cd "$(dirname "$0")/../.." || exit 1
read -r INPUT_ WARP_ END_ < <(python3 - "$2" "${4:-}" "${PART:-15}" <<'P'
import random, sys
r = random.Random(int(sys.argv[1])); rooms = sys.argv[2].split(); part = int(sys.argv[3]); out = ['1:0:0.1']; warps = []
for i in range(len(rooms) + 1):
    start = 4 + i * part
    if i: warps.append('%d:%s' % (start, rooms[i - 1]))
    t = start + (3.5 if i else 0.5)
    while t < start + part - 0.6: # the left stick: a way for a while, sometimes standing still, now and then a jump
        d = r.uniform(0.4, 1.8)
        if r.random() > 0.15: out.append('%.2f:x=%.2f:%.2f' % (t, r.uniform(-1, 1), d)); out.append('%.2f:y=%.2f:%.2f' % (t, r.uniform(-1, 1), d))
        t += d
    t = start + (3.5 if i else 0.5); out.append('%.2f:rx=0.3:0.2' % t); t += 0.5
    while t < start + part - 0.6: # the right stick: small and large turns, with rests
        d = r.uniform(0.3, 1.5)
        if r.random() > 0.35: out.append('%.2f:rx=%.2f:%.2f' % (t, r.uniform(-1, 1), d)); out.append('%.2f:ry=%.2f:%.2f' % (t, r.uniform(-0.45, 0.45), d * 0.5))
        t += d
print(','.join(out), ';'.join(warps) or '-', 4 + part * (len(rooms) + 1))
P
)
[ "$WARP_" = - ] || export WARP="$WARP_"
SPEED=${SPEED:-4} STATE_LOAD=$3 INPUT="$INPUT_" EFFECTS="1:${EFFECTS_ON:-0}" FLAGS="cam_trace $XF" timeout ${LIMIT:-75} tools/testing/hidden_run.sh "$1" "general:preset=Custom accessibility:ledge_grab=false $EXTRA" $END_ >/dev/null
