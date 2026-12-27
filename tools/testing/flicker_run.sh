#!/usr/bin/env bash
# flicker_run.sh NAME EFFECTS ROOM:ENTRANCE...: Conker runs in each room with the camera level behind him, turning as in play, and 30 frames
# right after each other are kept there (Conker_burst_A, B... in snaps/ab/NAME). flicker_track.py NAME then finds what flickers.
cd "$(dirname "$0")/../.." || exit 1; N=$1; FX=$2; shift 2; A=${CONKER_WIN_DIR:-/mnt/c/ConkerRecompWin}/snaps/ab
for i in 1 2 3 4 5 6 7 8; do tasklist.exe | grep -qi conkerbfd || break; sleep 1; done
at=3; EACH=${EACH:-8}; R=""; B=""; I="1:0:0.1"; t() { echo "$1 + $2" | bc; }
for r in "$@"; do R="$R;$at:$r"
    I="$I,$(t $at 3):rx=0.3:0.2,$(t $at 3.3):ry=${LEVEL:-0.35}:1.2,$(t $at 4.8):y=1:3,$(t $at 4.8):rx=${TURN:-0.18}:1.4,$(t $at 6.2):rx=-${TURN:-0.18}:1.4,$(t $at 5.2):x=0.25:1"
    B="$B,$(t $at 5.4):${COUNT:-30}"; at=$(t $at $EACH); done
rm -rf $A/$N; BURST="${B#,}" WARP="${R#;}" EFFECTS="${FXLIST:-1:$FX}" INPUT="$I" SPEED_UNTIL=2.5 STATE_LOAD=${STATE_LOAD:-windy} FLAGS="insist $XF" \
  timeout 90 tools/testing/hidden_run.sh $N "general:preset=Custom accessibility:ledge_grab=false $EXTRA" $(t $at 2 | cut -d. -f1) 2>&1 | grep -i "crash\|another"
echo "$*" > $A/$N/rooms.txt; ls $A/$N | grep -c burst
