#!/bin/bash
set -euo pipefail
export LC_ALL=C TZ=UTC
b=$1
out=$2
root=$PWD
e=$out/evidence
prior=$root/docs/evidence/ud-03-06-i7
mkdir -p "$e" "$out/frames"
for unit in core functional recovery; do
    g++ -DCORERPG_SOURCE_DIR=\""$PWD"\" -Iinclude -Isrc -Itests -std=c++20 -O3 -DNDEBUG \
        "tests/time19/$unit.cpp" "$b/libCoreRPG.a" -o "$out/$unit.run"
done
{
    "$out/core.run" seed "$out"
    python3 -B tests/time19/h1_preflight.py write "$out"
    cmp "$out/h1.csv" "$prior/time19-h1/h1.csv"
    "$out/core.run" old "$out"
    python3 -B tests/time19/h1_oracle.py "$out"
} >"$e/compatibility.log"
cp "$out/h1.csv" "$e"
(cd "$out/frames" && find . -type f | LC_ALL=C sort | xargs sha256sum) >"$e/frames.sha256"
"$out/functional.run" "$out" >"$e/writer.csv" 2>"$e/writer.log"
# Filesystem enumeration order varies. Preserve rows and multiplicity.
cmp <(sort "$e/writer.csv") <(sort "$prior/time19-functional/writer.csv")
{
    "$b/tests/corerpg_recovery_process" bond-write "$out/recovery"
    "$b/tests/corerpg_recovery_process" bond-read "$out/recovery"
} >"$e/process.log"
"$out/recovery.run" "$out" >"$e/all-cuts.csv"
grep -E '^(prefix|maxrss_KiB),' "$e/all-cuts.csv" >"$e/faults.csv"
python3 -B tests/time19/integration_oracle.py "$out" >"$e/oracle.log"
