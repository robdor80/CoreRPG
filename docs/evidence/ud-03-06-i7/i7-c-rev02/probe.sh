#!/bin/bash
set -euo pipefail
export LC_ALL=C TZ=UTC
ulimit -c 0
bank=$1/tests/corerpg_psychology_benchmark
out=$2
mkdir -p "$out"
cat /sys/fs/cgroup/cpu.stat >"$out/before.cpu"
status=0
stdbuf -oL "$bank" 10000 i7-storage-probe >"$out/10000.csv" 2>"$out/10000.log" || status=$?
echo "$status" >"$out/10000.exit"
cat /sys/fs/cgroup/cpu.stat >"$out/after.cpu"
exit "$status"
