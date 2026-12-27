# From scratch: upstream + every patch in order = the sources that were built?
P=$(cd "$(dirname "$0")/../.." && pwd)/patches; V=~/.cache/conker_verify; rm -rf $V; mkdir -p $V/rt64
git -C ~/ConkerLinuxFresh/deps/rt64 archive 43373749dac9bbc1b653e6a02aed40a9e1783bed | tar x -C $V/rt64
cd $V/rt64 && git init -q .
for p in rt64 rt64_conker rt64_cbfd_016 rt64_photo rt64_split_screen rt64_compat rt64_effects; do git apply --ignore-whitespace $P/$p.patch && echo "ok $p" || echo "FAILED $p"; done
for f in CMakeLists.txt $(cd $V/rt64 && find src -path src/contrib -prune -o -type f -print); do cmp -s <(tr -d '\r' <$f) <(tr -d '\r' </mnt/c/ConkerRecompWin/deps/rt64/$f) || echo "DIFFERS $f"; done
(cd /mnt/c/ConkerRecompWin/deps/rt64 && find src -path src/contrib -prune -o -type f -print) | while read f; do [ -f $V/rt64/$f ] || echo "MISSING $f"; done
echo compared
