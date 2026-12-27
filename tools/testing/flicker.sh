#!/usr/bin/env bash
# flicker.sh NAME "yaw pitch distance" EFFECTS...: how much of the picture jumps when the camera turns by a hair (TURN degrees, 0.03)
# with nothing else moving, for each sum of effects (effects_compare.sh's). The first should be 0: the game as it is.
# Prints, for each, the share of pixels that change by more than 20 of 255 once what moved is lined up; NAME_N.png shows where.
D=$(dirname "$0"); N=$1; V=$2; shift 2; T=${T0:-61}; EF=""; SH=""; i=0
t() { echo "$T + $1" | bc; }
for w in "$@"; do EF="$EF $(t $((i*5))):$w"; for k in 2 3 4; do SH="$SH $(t $((i*5+k)))"; done; i=$((i+1)); done
export EFFECTS="${EF# }" PHOTO_SHOT="${SH# }" PHOTO="$T" PHOTO_VIEW="$V ${TURN:-0.03}" FLAGS="still ${FLAGS:-}" STATE_LOAD=${STATE_LOAD:-windy06} INPUT="${INPUT:-1:0:0.1}"
[ -n "${ONLY:-}" ] || $D/hidden_run.sh $N "general:preset=Custom accessibility:ledge_grab=false graphics:msaa_option=${MSAA:-MSAA4X} $EXTRA" $(t $((i*5))) >/dev/null
${PYTHON:-python3} - $N "$D" "$@" <<'P'
import glob, sys
import numpy as np
from PIL import Image
sys.path.insert(0, sys.argv[2]); del sys.argv[2]
from flicker_measure import measure
d = '/mnt/c/ConkerRecompWin/snaps/ab/'; n = sys.argv[1]
f = sorted(glob.glob(d + n + '/Conker_*.png'), key=lambda x: (__import__('os').path.getmtime(x), x))
for i, which in enumerate(sys.argv[2:]):
    three = f[i * 3:i * 3 + 3]; m = measure(three)
    print(f'{which:>5}: {100 * (m > 20).mean():6.3f}% flickers, {100 * (m > 60).mean():6.3f}% a lot, mean {m.mean():.3f}', flush=True)
    Image.fromarray(np.clip(m * 4, 0, 255).astype(np.uint8)).save(d + n + '_' + str(i) + '.png'); Image.open(three[0]).convert('RGB').save(d + n + '_' + str(i) + '_a.png')
P
