#!/usr/bin/env bash
# tour_all.sh NAME EFFECTS [ROOM...]: tour.sh through every room of the game (about 10 minutes), or those given. What it found:
# snaps/ab/NAME.csv, and pictures in snaps/ab/NAME_1.jpg and on. (03, 16, 1F and 3E freeze when jumped to, without effects too: left out.) The ones that hang when jumped to, or can't be left again, come last, each on its own.
cd "$(dirname "$0")/../.." || exit 1; N=$1; FX=$2; shift 2; A=${CONKER_WIN_DIR:-/mnt/c/ConkerRecompWin}/snaps/ab; rm -f $A/tour.csv
ALL=(27 19 3B 2C 00 35  37 0C 01 10 0B 07 12  17 0A 02 43 31 14 32  41 3C 04 1B 1E 26 1C  0E 28 13 23 2F 39 36  3A 38 40 18 29 22 1D  25 1A 24 2B 2D 30  33 34 3F 05 08 09  20 2E 3D 42); ALONE=(06 21 0D 0F 11 15 2A)
[ $# -gt 0 ] && { ALL=("$@"); ALONE=(); }
# (Looked through only once they've all been played: it's work, and a warm laptop slows its graphics card down.)
RUNS=(); k=1; for ((i = 0; i < ${#ALL[@]}; i += 7)); do RUNS+=("$k ${ALL[*]:i:7}"); k=$((k+1)); done; for r in "${ALONE[@]}"; do RUNS+=("$r $r"); done
for x in "${RUNS[@]}"; do r=($x); q=("${r[@]:1}"); LATER=1 bash tools/testing/tour.sh ${N}_${r[0]} $FX "${q[@]/%/:0}"; done
report() { local r=($1) q; q=("${r[@]:1}"); nice ${PYTHON:-python3} tools/testing/tour_report.py ${N}_${r[0]} "${q[@]/%/:0}" > /tmp/${N}_${r[0]}.txt 2>&1; rm -f $A/${N}_${r[0]}/Conker_burst*.png; }; for x in "${RUNS[@]}"; do while [ "$(jobs -rp | wc -l)" -ge 5 ]; do wait -n; done; report "$x" & done; wait # (five at a time)
sort -t, -k2 $A/tour.csv > $A/$N.csv; echo "$(wc -l < $A/$N.csv) rooms, $(grep -vc ',ok$' $A/$N.csv) to look at"
