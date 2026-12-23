#!/usr/bin/env bash
# One still Photo Mode picture with each set of graphics effects (added up: 1 ambient occlusion, 2 shadows, 4 glow,
# 8 reflections, 16 focus, 32 motion), side by side in snaps/ab/NAME.jpg:
#   STATE_LOAD=windy INPUT="1:0:0.1" [WARP=...] tools/testing/effects_compare.sh NAME "yaw pitch distance" SECONDS WHICH...
D=$(dirname "$0"); N=$1; V=$2; T=$3; shift 3; t() { echo "$T + $1" | bc; }; EF=""; SH=""; i=0
for w in "$@"; do EF="$EF $(t $((i*3))):$w"; SH="$SH $(t $((i*3+2)))"; i=$((i+1)); done
export EFFECTS="${EF# }" PHOTO_SHOT="${SH# }" PHOTO="$T" PHOTO_VIEW="$V"
$D/hidden_run.sh $N "general:preset=Custom accessibility:ledge_grab=false graphics:msaa_option=${MSAA:-MSAA4X} graphics:shadows=Off graphics:ambient_occlusion=Off graphics:light_glow=Off graphics:reflections=Off graphics:depth_of_field=Off graphics:motion_blur=Off $EXTRA" $(t $((i*3)))
${PYTHON:-python3} $D/sheet.py $N 2 'Conker_*.png'
