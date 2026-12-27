#!/usr/bin/env bash
# tour.sh NAME EFFECTS ROOM:ENTRANCE...: goes to each room (7 at most in a run, at real speed), looks around a little there with the
# effects on, then off again, and tells for each: how long the graphics card takes, the pace, how much blinks in both, and whether it
# got there at all. Pictures of both side by side: snaps/ab/NAME.jpg. tour_all.sh does every room of the game.
cd "$(dirname "$0")/../.." || exit 1; N=$1; FX=$2; shift 2; A=${CONKER_WIN_DIR:-/mnt/c/ConkerRecompWin}/snaps/ab
t() { echo "$1 + $2" | bc; }; R=""; E=""; B=""; I="1:0:0.1"; at=3; EACH=6.4
for r in "$@"; do R="$R;$at:$r"; E="$E $at:$FX $(t $at 4.6):0"; B="$B,$(t $at 3.9):8,$(t $at 5.5):8"; I="$I,$(t $at 3):rx=${TURN:-0.25}:3.2"; at=$(t $at $EACH); done
SMI=$(command -v nvidia-smi || command -v nvidia-smi.exe); [ -n "$SMI" ] && { timeout 90 $SMI --query-gpu=power.draw,enforced.power.limit --format=csv,noheader,nounits -l 2 > /tmp/$N.watts 2>/dev/null & WATTS=$!; }
rm -rf $A/$N; BURST="$([ -n "${SWEEP:-}" ] || echo "${B#,}")" WARP="${R#;}" EFFECTS="${E# }" INPUT="$I" SPEED_UNTIL=2.5 STATE_LOAD=${STATE_LOAD:-windy} FLAGS="gpu_times still insist $XF" \
  timeout 75 tools/testing/hidden_run.sh $N "general:preset=Custom accessibility:ledge_grab=false $EXTRA" $(t $at 1.5 | cut -d. -f1) | grep -i "crash\|playing\|another"
[ -n "${WATTS:-}" ] && { kill $WATTS 2>/dev/null; awk -F, -v n=$N '{if($1>m)m=$1; if(l==""||$2<l)l=$2} END{printf "%s: card drew up to %.0f W, was allowed at least %.0f W\n",n,m,l}' /tmp/$N.watts | tee $A/$N/watts.txt; }
[ -n "${LATER:-}" ] || ${PYTHON:-python3} tools/testing/tour_report.py $N "$@"
