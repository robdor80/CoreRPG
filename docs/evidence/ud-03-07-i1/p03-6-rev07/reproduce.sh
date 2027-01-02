#!/usr/bin/env bash
# From the repository root. Read-only with respect to the frozen references.
set -euo pipefail
export LC_ALL=C
e=docs/evidence/ud-03-07-i1/p03-6-rev07
r=docs/evidence/ud-03-07-i1/p03-6-rev06
d=$(mktemp -d)
trap 'rm -rf -- "$d"' EXIT
sha256sum -c "$e/SHA256SUMS"
flags=(-std=c++20 -DNDEBUG -Iinclude -Isrc -Itests "-DCORERPG_SOURCE_DIR=\"$PWD\"" -DCORERPG_VERSION_STRING='"0.1.0"')
compile() {
    local src=$1 out=$2 opt=-O0
    shift 2
    case "$src" in
        src/demography_catalog.cpp|src/demography_checkpoint.cpp) opt=-O1 ;;
    esac
    g++ "${flags[@]}" "$opt" "$@" -c "$src" -o "$out"
}
batch() {
    local limit=$1 suffix=$2 src
    local -a pids=() extra=()
    shift 2
    if [[ $suffix == san ]]; then extra=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
    for src in "$@"; do
        compile "$src" "$d/$(basename "$src" .cpp).$suffix" "${extra[@]}" &
        pids+=("$!")
        if (( ${#pids[@]} >= limit )); then
            wait "${pids[0]}"
            pids=("${pids[@]:1}")
        fi
    done
    for pid in "${pids[@]}"; do wait "$pid"; done
}
batch 4 o src/*.cpp
test "$(ls "$d"/*.o | wc -l)" = 64
ar rcs "$d/lib.a" "$d"/*.o
compile tests/demography/contracts.cpp "$d/fixture.obj"
g++ "$d/fixture.obj" "$d/lib.a" -o "$d/check"
python3 -B tests/demography/checkpoint_oracle.py "$d/check" > "$d/checkpoint.csv"
python3 -B tests/demography/checkpoint_oracle.py "$d/check" --pages > "$d/pages.log"
"$d/check" > "$d/contracts.log"
for test in writers count-pages cohort-cuts birth-scale; do "$d/check" "$test" > "$d/$test.log";done
for test in catalog sizing page;do python3 -B tests/demography/${test}_oracle.py --check;done > "$d/oracles.log"
python3 -B tests/demography/cohort_cut_oracle.py --run "$d/check" >> "$d/oracles.log"
"$d/check" seeds | grep '^DIRECT ' > "$d/direct.log"
python3 -B tests/demography/dmp_seed_oracle.py "$d/check" > "$d/matrix.csv" 2> "$d/boundary.log"
python3 -B tests/demography/writer_oracle.py "$d/check" >> "$d/oracles.log"
for f in writers.log matrix.csv oracles.log contracts.log count-pages.log cohort-cuts.log birth-scale.log direct.log boundary.log; do
    cmp "$d/$f" "$r/$f"
    echo "PASS REV-06 $f"
done > "$d/regression.log"
batch 2 san src/demography_{stage,birth,process,checkpoint,catalog}.cpp tests/demography/contracts.cpp
g++ -no-pie -fsanitize=address,undefined "$d"/*.san "$d/lib.a" -o "$d/san"
export ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1
python3 -B tests/demography/checkpoint_oracle.py "$d/san" >"$d/checkpoint-san.csv"
python3 -B tests/demography/checkpoint_oracle.py "$d/san" --pages >"$d/pages-san.log"
cmp "$d/checkpoint.csv" "$d/checkpoint-san.csv"
cmp "$d/pages.log" "$d/pages-san.log"
for f in checkpoint.csv checkpoint-san.csv pages.log pages-san.log regression.log; do
    cmp "$d/$f" "$e/$f"
done
echo 'PASS private initial checkpoints, continuation, pages and regression'
