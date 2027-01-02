#!/usr/bin/env bash
set -euo pipefail
d=$(mktemp -d)
mkdir -p "$d"
flags=(-std=c++20 -O0 -DNDEBUG -Iinclude -Isrc -Itests "-DCORERPG_SOURCE_DIR=\"$PWD\"")
for f in src/*.cpp; do
    g++ "${flags[@]}" -DCORERPG_VERSION_STRING='"0.1.0"' -c "$f" -o "$d/$(basename "$f" .cpp).o" &
    if (( $(jobs -rp |wc -l) >= 5 )); then wait -n; fi
done
wait
test "$(ls "$d"/*.o|wc -l)" = 63
ar rcs "$d/lib.a" "$d"/*.o
g++ "${flags[@]}" -c tests/demography/contracts.cpp -o "$d/fixture.obj"
g++ "$d/fixture.obj" "$d/lib.a" -o "$d/check"
for test in writers count-pages cohort-cuts birth-scale; do "$d/check" "$test" > "$d/$test.log";done
"$d/check" > "$d/contracts.log"
for test in catalog sizing page;do python3 -B tests/demography/${test}_oracle.py --check;done > "$d/oracles.log"
python3 -B tests/demography/cohort_cut_oracle.py --run "$d/check" >> "$d/oracles.log"
"$d/check" seeds | grep '^DIRECT ' > "$d/direct.log"
python3 -B tests/demography/dmp_seed_oracle.py "$d/check" > "$d/matrix.csv" 2> "$d/boundary.log"
python3 -B tests/demography/writer_oracle.py "$d/check" >> "$d/oracles.log"
flags=(-std=c++20 -O0 -DNDEBUG -Iinclude -Isrc -Itests "-DCORERPG_SOURCE_DIR=\"$PWD\"" -fsanitize=address,undefined -fno-omit-frame-pointer)
for f in src/demography_{birth,stage,process}.cpp tests/demography/contracts.cpp; do
    g++ "${flags[@]}" -c "$f" -o "$d/$(basename "$f" .cpp).san" &
    if (( $(jobs -rp |wc -l) >= 2 )); then wait -n; fi
done
wait
test "$(ls "$d"/*.san|wc -l)" = 4
g++ -no-pie "${flags[@]}" "$d"/*.san "$d/lib.a" -o "$d/san"
export ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1
"$d/san" writers > "$d/writers-san.log"
cmp "$d/writers.log" "$d/writers-san.log"
python3 -B tests/demography/writer_oracle.py "$d/san" > "$d/authority-san.log"
tail -1 "$d/oracles.log" | cmp - "$d/authority-san.log"
"$d/san" seeds | grep '^DIRECT ' > "$d/direct-san.log"
python3 -B tests/demography/dmp_seed_oracle.py "$d/san" > "$d/matrix-san.csv" 2> "$d/boundary-san.log"
cmp "$d/direct.log" "$d/direct-san.log"
cmp "$d/boundary.log" "$d/boundary-san.log"
cmp "$d/matrix.csv" "$d/matrix-san.csv"
e=docs/evidence/ud-03-07-i1/p03-6-rev06
for f in writers.log writers-san.log matrix.csv matrix-san.csv oracles.log contracts.log count-pages.log cohort-cuts.log birth-scale.log direct.log direct-san.log boundary.log boundary-san.log; do
    cmp "$d/$f" "$e/$f"
done
sha256sum -c "$e/SHA256SUMS"
