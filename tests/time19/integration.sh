#!/usr/bin/env bash
# From the repository root, after configuring the dev preset. Linux + GCC.
set -euo pipefail
export LC_ALL=C
out=${1:-build/time19-functional}
e="$out/evidence"
mkdir -p "$e" "$out/frames"
{
    git rev-parse HEAD
    date -u
    uname -sm
    g++ --version
    cmake --version
    python3 --version
    grep -E 'BUILD_TESTING:|CMAKE_BUILD_TYPE:|CORERPG_BUILD_CONTENT_JSON:' build/dev/CMakeCache.txt
    git -C "$(sed -n 's/^CORERPG_NIMROEL_SOURCE_DIR:PATH=//p' build/dev/CMakeCache.txt)" rev-parse HEAD
} >"$e/environment.log"
cmake --build build/dev --parallel 2 --target corerpg_recovery_process corerpg_initiative_wire_tests \
    corerpg_psychology_allocation corerpg_physiology_tests corerpg_initiative_process corerpg_tests \
    corerpg_history_process corerpg_agenda_process corerpg_logistics_receipt_process >"$out/build.log" 2>&1
for mode in recovery functional core; do
    g++ -DCORERPG_SOURCE_DIR=\""$PWD"\" -Iinclude -Isrc -Itests -std=c++20 \
        "tests/time19/$mode.cpp" build/dev/libCoreRPG.a -o "$out/$mode.run"
done
{
    "$out/core.run" seed "$out"
    python3 -B tests/time19/h1_preflight.py write "$out"
    cmp "$out/h1.csv" docs/evidence/ud-03-06-i7/time19-h1/h1.csv
    "$out/core.run" old "$out"
    python3 -B tests/time19/h1_oracle.py "$out"
} >"$e/compatibility.log"
"$out/functional.run" "$out" >"$e/writer.csv" 2>"$e/writer.log"
{
    build/dev/tests/corerpg_recovery_process bond-write "$out/recovery"
    build/dev/tests/corerpg_recovery_process bond-read "$out/recovery"
} >"$e/process.log"
"$out/recovery.run" "$out" >"$out/all-cuts.csv"
grep -E '^(alloc|C08|maxrss_KiB),' "$out/all-cuts.csv" >"$e/h1-faults.csv"
grep -E '^(prefix|maxrss_KiB),' "$out/all-cuts.csv" >"$e/faults.csv"
python3 -B tests/time19/integration_oracle.py "$out" >"$e/oracle.log"
build/dev/tests/corerpg_initiative_wire_tests --gtest_filter='Time19.*' >"$e/social.log"
ctest --test-dir build/dev --no-tests=error --output-on-failure -j2 \
    -R '^(Recovery|Adaptation|AgendaI[24]\.|(Physiology\.)?(Autonomy|Activity|Organization|Production|Logistics)|Initiative|History|TypedHistory)' >"$e/regression.log" 2>&1
python3 -B tests/time19/measurements.py "$e" >"$e/measurements.csv"
previous="$PWD/docs/evidence/ud-03-06-i7/b"
(cd build/dev/tests/recovery-process && sha256sum -c "$previous/prefixes.sha256") >"$out/time18.log"
grep -c ': OK$' "$out/time18.log" >"$e/time18-verified.log"
(cd "$out/recovery" && find . -type f | LC_ALL=C sort | xargs sha256sum) >"$e/prefixes.sha256"
for n in {0..10}; do cp "$out/recovery/$n/trace" "$e/trace-$n.txt"; done
(cd "$e" && find . -type f ! -name SHA256SUMS | LC_ALL=C sort | xargs sha256sum >SHA256SUMS)
