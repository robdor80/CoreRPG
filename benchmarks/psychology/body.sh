#!/bin/bash
set -eu
binary=$1
out=$2
mkdir -p "$out/control"
{ git rev-parse HEAD; uname -sm; grep -m1 'model name' /proc/cpuinfo; cat /sys/fs/cgroup/cpu.max /sys/fs/cgroup/memory.max; g++ --version | head -1; echo 'Release -O3 -DNDEBUG C++20, seed 3505'; } > "$out/environment.txt"
"$binary" 10000 social > "$out/control/10000.csv"
for n in 1000 10000 30000; do
    "$binary" "$n" body > "$out/$n.csv"
done
"$binary" 30000 body-full > "$out/full.csv" 2> "$out/refused.txt"
python3 benchmarks/psychology/summarize.py "$out"/[13]*.csv > "$out/summary.csv"
python3 benchmarks/psychology/summarize.py "$out/control/10000.csv" > "$out/control/summary.csv"
python3 benchmarks/psychology/check_body.py "$out" > "$out/capacity.csv"
