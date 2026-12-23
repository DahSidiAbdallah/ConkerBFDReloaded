#!/usr/bin/env bash
# quick_tour.sh NAME EFFECTS ROOM:ENTRANCE...: a hidden visit to each room (3 at most, so it stays under a minute), with a
# picture 7 s after arriving and how long the graphics card takes. EFFECTS is effects_compare.sh's sum.
cd "$(dirname "$0")/../.." || exit 1; N=$1; FX=$2; shift 2; R=""; T=""; t=62
for r in "$@"; do R="$R;$t:$r"; T="$T $((t+7))"; t=$((t+8)); done
export WARP="${R#;}" EFFECTS="61:$FX" STATE_LOAD=${STATE_LOAD:-windy} INPUT="${INPUT:-1:0:0.1}" FLAGS="gpu_times $XF"
timeout 55 tools/testing/hidden_run.sh $N "general:preset=Custom accessibility:ledge_grab=false graphics:msaa_option=MSAA4X $EXTRA" $T | grep -i "crash\|playing"
${PYTHON:-python3} tools/testing/sheet.py $N 3 't*.png'
grep -a "^\[gpu\]\|warp\|exception" ${CONKER_WIN_DIR:-/mnt/c/ConkerRecompWin}/snaps/ab/$N/host_run.log | cut -c1-220 | awk '/warp/{print $5,$6,$7;n=0;next} {n++} n==3||n==4||/excep/'
