#!/bin/bash
set -eu
binary=$1
out=$2
mkdir -p "$out"
{ git rev-parse HEAD; uname -sm; grep -m1 'model name' /proc/cpuinfo; cat /sys/fs/cgroup/cpu.max /sys/fs/cgroup/memory.max; g++ --version | head -1; } > "$out/environment.txt"
"$binary" 10000 memory-deep > "$out/10000-deep.csv"
python3 benchmarks/psychology/summarize.py "$out/10000-deep.csv" > "$out/summary.csv"
python3 benchmarks/psychology/check_deep.py "$out/10000-deep.csv" > "$out/capacity.csv"
