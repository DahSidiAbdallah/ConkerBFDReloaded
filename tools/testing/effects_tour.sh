#!/usr/bin/env bash
# Each area as the game shows it, with a set of effects: tools/testing/effects_tour.sh NAME WHICH ROOM:ENTRANCE...
D=$(dirname "$0"); N=$1; FX=$2; shift 2; R=""; T=""; t=66; for r in "$@"; do R="$R;$t:$r"; T="$T $((t+7))"; t=$((t+8)); done
export WARP="${R#;}" EFFECTS="65:$FX" STATE_LOAD=windy INPUT="1:0:0.1"
$D/hidden_run.sh $N "general:preset=Custom accessibility:ledge_grab=false graphics:msaa_option=MSAA4X $EXTRA" $T
${PYTHON:-python3} $D/sheet.py $N 3 't*.png'
