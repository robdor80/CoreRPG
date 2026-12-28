#!/usr/bin/env bash
# From the repository root with a Release Core-only build and fresh output.
set -euo pipefail
export LC_ALL=C TZ=UTC
ulimit -c 0
b=${1:?build}
out=${2:?output}
old=docs/evidence/ud-03-06-i7/i7-c-rev03
for dir in probe repeat2 repeat3; do
    sizes=(10000)
    if [[ $dir == probe ]]; then sizes=(1000 10000); fi
    for count in "${sizes[@]}"; do
        bash "$old/run.sh" "$b" "$out/$dir" viability "$count"
        status=0
        python3 -B benchmarks/psychology/p42_viability.py "$out/$dir" "$count" \
            "$out/$dir/$count-cases.csv" >"$out/$dir/$count-oracle.log" || status=$?
        echo "$status" >"$out/$dir/$count-oracle.exit"
    done
done
mkdir -p "$out/partitions"
status=0
"$b/tests/corerpg_psychology_benchmark" 10000 p42-partitions \
    >"$out/partitions/part.csv" 2>"$out/partitions/part.log" || status=$?
echo "$status" >"$out/partitions/part.exit"
bash "$old/run.sh" "$b" "$out/r0" reference
bash "$old/run.sh" "$b" "$out/r2" control
bash "$old/recalculate.sh" "$out" "$b/recheck" >"$out/oracles.log"
