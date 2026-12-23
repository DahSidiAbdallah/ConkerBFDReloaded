#!/usr/bin/env bash
# abrun.sh, stopped as soon as the game it started crashes (the window is off the screen: run_host.bat).
W=${CONKER_WIN_DIR:-/mnt/c/ConkerRecompWin}; cd "$(dirname "$0")/../.." || exit 1
# Never while the player has the game open: a run closes every copy of it, and uses the same settings files.
if /mnt/c/Windows/System32/WindowsPowerShell/v1.0/powershell.exe -NoProfile -Command "Get-Process ConkerBFDReloaded -ErrorAction SilentlyContinue | ForEach-Object Path" 2>/dev/null | grep -qvi 'ConkerRecompWin\\host\|^\s*$'; then echo "THE PLAYER IS PLAYING: not run"; exit 3; fi
rm -f $W/host_run.log; out=$(mktemp); bash tools/testing/abrun.sh "$@" > $out 2>&1 & p=$!
while kill -0 $p 2>/dev/null; do
  if grep -aq "RtlUserThreadStart\|\[host\] exception" $W/host_run.log 2>/dev/null; then echo CRASHED; taskkill.exe /F /IM ConkerBFDReloaded.exe >/dev/null 2>&1; pkill -P $p -f snap.ps1; break; fi; sleep 1; done
wait $p; tail -3 $out; rm -f $out
