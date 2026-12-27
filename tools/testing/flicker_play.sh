#!/usr/bin/env bash
# flicker_play.sh NAME "yaw pitch distance" EFFECTS [FLAGS]: the same as flicker.sh, with the camera turning all the time (STICK, 0.05 of
# the stick) and 6 frames right after each other: as it is in play. FLAGS=unsteady leaves out what steadies the picture.
D=$(dirname "$0"); N=$1
BURST="20:6" SPEED_UNTIL=16 EFFECTS="1:$3" PHOTO=6 PHOTO_VIEW="$2" FLAGS="still ${4:-}" STATE_LOAD=${STATE_LOAD:-windy06} INPUT="1:0:0.1,17:rx=${STICK:-0.05}:8" \
  $D/hidden_run.sh $N "general:preset=Custom accessibility:ledge_grab=false $EXTRA" 23 >/dev/null
F=(/mnt/c/ConkerRecompWin/snaps/ab/$N/Conker_burst_0[2-5].png)
echo "$N $3 ${4:-}: $(REACH=${REACH:-10} ${PYTHON:-python3} $D/flicker_measure.py /mnt/c/ConkerRecompWin/snaps/ab/${N}_play ${F[@]})"
