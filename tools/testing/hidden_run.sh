#!/usr/bin/env bash
# abrun.sh, stopped as soon as the game it started crashes (the window is off the screen: run_host.bat).
W=${CONKER_WIN_DIR:-/mnt/c/ConkerRecompWin}; cd "$(dirname "$0")/../.." || exit 1
# Never while the player has the game open: a run closes every copy of it, and uses the same settings files.
if /mnt/c/Windows/System32/WindowsPowerShell/v1.0/powershell.exe -NoProfile -Command "Get-Process ConkerBFDReloaded -ErrorAction SilentlyContinue | ForEach-Object Path" 2>/dev/null | grep -qvi 'ConkerRecompWin\\host\|^\s*$'; then echo "THE PLAYER IS PLAYING: not run"; exit 3; fi
# One at a time: two would swap each other's copies of the player's settings and save.
exec 9> /tmp/conker_hidden_run.lock; flock -w 90 9 || { echo "another run is still going: not run"; exit 4; }
rm -f $W/host_run.log; out=$(mktemp); setsid bash tools/testing/abrun.sh "$@" > $out 2>&1 9>&- & p=$!
# (setsid: timeout signals the whole group, and this one has files to put back.) Stopped early (by timeout): only gone once the player's own files are back.
trap 'trap "" TERM INT; kill -TERM $p 2>/dev/null; pkill -TERM -P $p; while kill -0 $p 2>/dev/null; do sleep 0.2; done; echo STOPPED EARLY; exit 143' TERM INT
while kill -0 $p 2>/dev/null; do
  if grep -aq "RtlUserThreadStart\|\[host\] exception" $W/host_run.log 2>/dev/null; then echo CRASHED; taskkill.exe /F /IM ConkerBFDReloaded.exe >/dev/null 2>&1; pkill -s $p -f snap.ps1; break; fi; sleep 1; done
wait $p; [ -f $W/snaps/on_screen.txt ] && { rm -f $W/snaps/on_screen.txt; echo "STOPPED: the window was on the screen"; }; tail -3 $out; rm -f $out
