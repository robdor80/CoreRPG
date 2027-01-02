#!/usr/bin/env bash
# From the repository root, checkout of REV-08. Optional PARENT_SOURCE:
# a separately retrieved exact REV-07 blob (verified before instrumentation).
set -euo pipefail
export LC_ALL=C
e=docs/evidence/ud-03-07-i1/p03-6-rev08
r=docs/evidence/ud-03-07-i1/p03-6-rev06
p=docs/evidence/ud-03-07-i1/p03-6-rev07
d=$(mktemp -d)
trap 'rm -rf -- "$d"' EXIT
sha256sum -c "$e/SHA256SUMS"
mkdir "$d/parent" "$d/clean"
if [[ -n ${PARENT_SOURCE:-} ]]; then
    cp "$PARENT_SOURCE" "$d/parent/demography_checkpoint.cpp"
else
    git show 8a883e1e97fd0af3607a4d11a8715788d159cc0c:src/demography_checkpoint.cpp > "$d/parent/demography_checkpoint.cpp"
fi
test "$(git hash-object "$d/parent/demography_checkpoint.cpp")" = b9684ef84d104e20c776ecd072593cbc763f0315
patch --batch "$d/parent/demography_checkpoint.cpp" "$e/parent-witness.patch"
test "$(git hash-object "$d/parent/demography_checkpoint.cpp")" = ed9e6bb47309d1adacea0f00817591c82ede08b9
cp src/demography_checkpoint.hpp "$d/parent/"
flags=(-std=c++20 -DNDEBUG -Iinclude -Isrc -Itests "-DCORERPG_SOURCE_DIR=\"$PWD\"" -DCORERPG_VERSION_STRING='"0.1.0"')
compile() {
    local src=$1 out=$2 opt=-O0
    shift 2
    case "$(basename "$src")" in demography_catalog.cpp|demography_checkpoint.cpp) opt=-O1;; esac
    g++ "${flags[@]}" "$opt" "$@" -c "$src" -o "$out"
}
batch() {
    local limit=$1 suffix=$2 src
    local -a pids=() extra=()
    shift 2
    if [[ $suffix == san ]]; then extra=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
    for src in "$@"; do
        compile "$src" "$d/clean/$(basename "$src" .cpp).$suffix" "${extra[@]}" &
        pids+=("$!")
        if (( ${#pids[@]} >= limit )); then wait "${pids[0]}"; pids=("${pids[@]:1}"); fi
    done
    for pid in "${pids[@]}"; do wait "$pid"; done
}
# Explicitly select only CoreRPG sources, not optional ContentJson.
mapfile -t all < <(awk '/^target_sources\(/{on=1} on&&/^    PUBLIC/{exit} on{print}' CMakeLists.txt | grep -oE 'src/[A-Za-z0-9_]+\.cpp')
test "${#all[@]}" = 64
core=()
for f in "${all[@]}"; do [[ $f == src/demography_checkpoint.cpp ]] || core+=("$f"); done
batch 4 o "${core[@]}"
test "$(find "$d/clean" -name '*.o' | wc -l)" = 63
ar rcs "$d/clean/lib.a" "$d/clean/"*.o
compile tests/demography/contracts.cpp "$d/clean/fixture.obj"
compile tests/demography/contracts.cpp "$d/parent/fixture.obj" -DCORERPG_REV08_PARENT
compile src/demography_checkpoint.cpp "$d/clean/codec.o"
compile "$d/parent/demography_checkpoint.cpp" "$d/parent/codec.o"
for dir in clean parent; do
    g++ "$d/$dir/fixture.obj" "$d/$dir/codec.o" "$d/clean/lib.a" -o "$d/$dir/check"
    args=()
    [[ $dir == parent ]] && args=(--parent)
    python3 -B tests/demography/checkpoint_oracle.py "$d/$dir/check" "${args[@]}" > "$d/$dir/checkpoint.csv" 2> "$d/$dir/fence.log"
    python3 -B tests/demography/checkpoint_oracle.py "$d/$dir/check" "${args[@]}" --pages > "$d/$dir/pages.log" 2> "$d/$dir/pages-fence.log"
done
for f in checkpoint.csv pages.log; do
    cmp "$d/clean/$f" "$p/$f"
    cmp "$d/parent/$f" "$p/$f"
done
for f in fence.log pages-fence.log; do cmp "$d/parent/$f" "$e/parent-$f"; done
c="$d/clean"
"$c/check" > "$c/contracts.log"
for test in writers count-pages cohort-cuts birth-scale; do "$c/check" "$test" > "$c/$test.log";done
for test in catalog sizing page;do python3 -B tests/demography/${test}_oracle.py --check;done > "$c/oracles.log"
python3 -B tests/demography/cohort_cut_oracle.py --run "$c/check" >> "$c/oracles.log"
"$c/check" seeds | grep '^DIRECT ' > "$c/direct.log"
python3 -B tests/demography/dmp_seed_oracle.py "$c/check" > "$c/matrix.csv" 2> "$c/boundary.log"
python3 -B tests/demography/writer_oracle.py "$c/check" >> "$c/oracles.log"
for f in writers.log matrix.csv oracles.log contracts.log count-pages.log cohort-cuts.log birth-scale.log direct.log boundary.log; do
    cmp "$c/$f" "$r/$f"
    echo "PASS REV-06 $f"
done > "$c/regression.log"
batch 2 san src/demography_{stage,birth,process,checkpoint,catalog}.cpp tests/demography/contracts.cpp
g++ -no-pie -fsanitize=address,undefined "$c/"*.san "$c/lib.a" -o "$c/san"
export ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1
python3 -B tests/demography/checkpoint_oracle.py "$c/san" >"$c/checkpoint-san.csv" 2>"$c/fence-san.log"
python3 -B tests/demography/checkpoint_oracle.py "$c/san" --pages >"$c/pages-san.log" 2>"$c/pages-fence-san.log"
for f in checkpoint.csv fence.log pages.log pages-fence.log; do cmp "$c/$f" "$c/${f%.*}-san.${f##*.}"; done
for f in checkpoint.csv fence.log pages.log pages-fence.log checkpoint-san.csv fence-san.log pages-san.log pages-fence-san.log regression.log; do
    cmp "$c/$f" "$e/$f"
done
echo 'PASS REV-08 parent witness, logical binding, early physical guards, frozen vectors and regressions'
