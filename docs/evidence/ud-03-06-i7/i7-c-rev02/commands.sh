#!/bin/bash
# From the PR checkout. Pass a new absolute scratch directory outside the checkout.
set -euo pipefail
export LC_ALL=C TZ=UTC
ulimit -c 0
d=$(realpath "$(dirname "$0")")
w=${1:?new absolute path}
[[ $w = /* && ! -e $w ]]
mkdir -p "$w"/{original,optimized,before,candidate}
gtest=${GOOGLETEST_SOURCE_DIR:-$PWD/build/dev/_deps/googletest-src}
test "$(git -C "$gtest" rev-parse HEAD)" = b514bdc898e2951020cbdca1304b75f5950d1f59
base=bfa9dd55e8ee9d140e21874e58a3245978556d9c
functional=cc5ccdbd264b6e840d5e3d2a980e52f1bf5d5fa3
git diff --exit-code 51d7095f926c5402bfb1f965d08b252c39ca0233 "$base" -- src include tests CMakeLists.txt
git archive "$base" | tar xf - -C "$w/original"
git archive "$functional" | tar xf - -C "$w/optimized"
for src in original optimized; do
    b="$w/build-$src"
    if [[ $src = original ]]; then
        logs="$w/before"; diag="$w/base_diag"; runs=(before before2 before3)
    else
        logs="$w/candidate"; diag="$w/after_diag"; runs=(after1 after2 after3)
    fi
    (
        cd "$w/$src"
        cmake -S . -B "$b" -DBUILD_TESTING=ON -DCORERPG_BUILD_CONTENT_JSON=OFF \
           -DCORERPG_BUILD_PSYCHOLOGY_BENCHMARK=ON -DCMAKE_BUILD_TYPE=Release \
           -DFETCHCONTENT_SOURCE_DIR_GOOGLETEST="$gtest" >"$logs/configure.log" 2>&1
        cmake --build "$b" --parallel 2 --target corerpg_psychology_benchmark >"$logs/bank-build.log" 2>&1
        for run in "${runs[@]}"; do bash "$d/probe.sh" "$b" "$w/$run"; done
        bash "$d/diag.sh" "$b" "$diag"
        (cd "$diag" && python3 "$d/sample.py" && sha256sum 17.bin 18.bin 19.bin >"$diag-images.sha256")
        if [[ $src = optimized ]]; then
            cmake --build "$b" --parallel 2 >"$logs/build.log" 2>&1
            ctest --test-dir "$b" --output-on-failure --no-tests=error -j2 >"$logs/ctest.log" 2>&1
            bash "$d/fingerprints.sh" "$b" "$logs"
            bash "$d/regression.sh" "$b" "$w/h1"
        fi
    )
done
bash "$d/consumer.sh" "$w/build-optimized" "$w/h1"
for t in 17 18 19; do cmp "$w/base_diag/$t.bin" "$w/after_diag/$t.bin"; done
python3 -B "$d/report.py" "$w" >"$w/oracles.log"
