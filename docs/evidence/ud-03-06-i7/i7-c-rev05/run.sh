#!/usr/bin/env bash
# Execute from the repository root. Keep an independent process per scale.
set -euo pipefail
export LC_ALL=C TZ=UTC
ulimit -c 0
build=${1:?Release Core-only build directory}
output=${2:?fresh output directory}
mode=${3:?profile}
scale=${4:?NPC count}
mkdir -p "$output"
sample="$output/$scale"
test ! -e "$sample.csv"
cat /sys/fs/cgroup/cpu.stat >"$sample.before.cpu"
status=0
stdbuf -oL "$build/tests/corerpg_psychology_benchmark" "$scale" "$mode" >"$sample.csv" 2>"$sample.log" || status=$?
printf '%s\n' "$status" >"$sample.exit"
cat /sys/fs/cgroup/cpu.stat >"$sample.after.cpu"
if [[ $mode == p42-contract ]]; then
    oracle_status=0
    python3 -B benchmarks/psychology/g7_report.py "$sample.csv" >"$sample-oracle.log" 2>&1 || oracle_status=$?
    printf '%s\n' "$oracle_status" >"$sample-oracle.exit"
fi
exit "$status"
