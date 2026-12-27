#!/usr/bin/env bash
# From the root of the published CoreRPG checkout, on Linux.
set -euo pipefail
export LC_ALL=C TZ=UTC
ulimit -c 0

cmake=${CMAKE_COMMAND:-/workspace/.corerpg/venv/bin/cmake}
ctest=${CTEST_COMMAND:-/workspace/.corerpg/venv/bin/ctest}
build=build/i7
out=$build/evidence
history=$PWD/docs/evidence/ud-03-05-g5/cloud
mkdir -p "$out"/{r0,r2,r5,storage}

git diff --exit-code 51d7095f926c5402bfb1f965d08b252c39ca0233 HEAD -- src include tests CMakeLists.txt
"$cmake" -S . -B "$build" -DBUILD_TESTING=ON -DCORERPG_BUILD_CONTENT_JSON=OFF \
  -DCORERPG_BUILD_PSYCHOLOGY_BENCHMARK=ON -DCMAKE_BUILD_TYPE=Release \
  -DFETCHCONTENT_SOURCE_DIR_GOOGLETEST="${GOOGLETEST_SOURCE_DIR:-$PWD/build/dev/_deps/googletest-src}" \
  > "$out/configure.log" 2>&1
"$cmake" --build "$build" --parallel 2 > "$out/build.log" 2>&1
"$cmake" --build "$build" --parallel 2 --target corerpg_psychology_benchmark > "$out/bank-build.log" 2>&1
"$ctest" --test-dir "$build" --output-on-failure --no-tests=error -j2 > "$out/ctest.log" 2>&1

bank=$build/tests/corerpg_psychology_benchmark
run_bank() {
  local dir=$1 n=$2 mode=$3 result=0
  cat /sys/fs/cgroup/cpu.stat > "$out/$dir/$n-before-cpu.txt"
  stdbuf -oL "$bank" "$n" "$mode" > "$out/$dir/$n.csv" 2> "$out/$dir/$n.log" || result=$?
  cat /sys/fs/cgroup/cpu.stat > "$out/$dir/$n-after-cpu.txt"
  printf '%s\n' "$result" > "$out/$dir/$n.exit"
}
run_bank storage 10000 i7-storage-probe
for n in 2 8 32; do
  result=0
  timeout 15s stdbuf -oL "$bank" "$n" i7-reference > "$out/r0/$n.csv" 2> "$out/r0/$n.log" || result=$?
  printf '%s\n' "$result" > "$out/r0/$n.exit"
  test "$result" -eq 0
done
run_bank r2 10000 body
run_bank r5 30000 i5-active

verify=$build/r2-verify
mkdir -p "$verify"
ln -sfn "$history/1000.csv" "$verify/1000.csv"
ln -sfn "$history/control" "$verify/control"
ln -sfn "$PWD/$out/r2/10000.csv" "$verify/10000.csv"
python3 -B benchmarks/psychology/summarize.py "$verify"/{1000,10000}.csv > "$verify/summary.csv"
python3 -B benchmarks/psychology/check_body.py "$verify" --reference > "$out/r2/historical-oracles.csv"

result=0
python3 -B benchmarks/psychology/p42_report.py "$out" "$history" > "$out/p42-oracle.txt" || result=$?
printf '%s\n' "$result" > "$out/p42-oracle.exit"
if [[ "$result" -ne 0 && "$result" -ne 2 ]]; then
  exit "$result"
fi

python3 -B benchmarks/psychology/production_report.py "$out/r5/30000.log" > "$out/r5/material.txt"
python3 -B benchmarks/psychology/logistics_report.py "$out/r5/30000.log" > "$out/r5/logistics.txt"
python3 -B benchmarks/psychology/summarize.py "$out/r5/30000.csv" > "$out/r5/summary.csv"

root=$PWD
for pair in 'recovery-process b/prefixes' 'time19-process time19-functional/prefixes' 'time19-authority-process time19-rev06/images'; do
  read -r dir source <<< "$pair"
  (cd "$build/tests/$dir" && sha256sum -c "$root/docs/evidence/ud-03-06-i7/$source.sha256") \
    > "$out/$dir-sha256.log"
done
