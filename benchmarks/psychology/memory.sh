#!/bin/bash
set -eu
binary=$1
out=$2
mkdir -p "$out"
{ git rev-parse HEAD; uname -sm; grep -m1 'model name' /proc/cpuinfo; cat /sys/fs/cgroup/cpu.max /sys/fs/cgroup/memory.max; g++ --version | head -1; } > "$out/environment.txt"
for n in 1000 10000 30000; do
    "$binary" "$n" memory > "$out/$n.csv"
done
python3 benchmarks/psychology/summarize.py "$out"/{1000,10000,30000}.csv > "$out/summary.csv"
python3 benchmarks/psychology/check_memory.py "$out" > "$out/capacity.csv"
