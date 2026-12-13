#!/bin/bash
set -eu
binary=$1
out=$2
mkdir -p "$out"
{ git rev-parse HEAD; uname -sm; grep -m1 'model name' /proc/cpuinfo; cat /sys/fs/cgroup/cpu.max /sys/fs/cgroup/memory.max; g++ --version | head -1; echo 'Release -O3 -DNDEBUG C++20, seed 3505'; } > "$out/environment.txt"
for n in 10000 1000 30000; do
    "$binary" "$n" social > "$out/$n.csv"
done
python3 benchmarks/psychology/summarize.py "$out"/[13]*.csv > "$out/summary.csv"
