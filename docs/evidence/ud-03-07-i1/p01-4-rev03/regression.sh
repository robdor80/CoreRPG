#!/bin/bash
set -euo pipefail
export PYTHONDONTWRITEBYTECODE=1
D=build/vital-regression
g++ -DCORERPG_SOURCE_DIR="\"$PWD\"" -Iinclude -Isrc -Itests -std=c++20 -O1 -DNDEBUG tests/time19/lifecycle.cpp build/libCoreRPG.a -o "$D/lifecycle"
"$D/lifecycle" | tee "$D/lifecycle.log"
for mode in core functional; do
  g++ -DCORERPG_SOURCE_DIR="\"$PWD\"" -Iinclude -Isrc -Itests -std=c++20 -O1 tests/time19/$mode.cpp build/libCoreRPG.a -o "$D/$mode"
done
"$D/core" seed "$D" >"$D/core.log"
sed -n '/^legacy17 /,/^unlinked /p' docs/evidence/ud-03-06-i7/time19/run.log | cmp - "$D/core.log"
echo "TIME17/18 fixture transcript identical"
python3 -B tests/time19/h1_preflight.py write "$D" >"$D/preflight.log"
cmp "$D/h1.csv" docs/evidence/ud-03-06-i7/time19-h1/h1.csv
"$D/core" old "$D" >"$D/old.log"
python3 -B tests/time19/h1_oracle.py "$D" >"$D/oracle.log"
"$D/functional" "$D" >"$D/writer.csv" 2>"$D/writer.log"
echo "H1 oracle and writer PASS; historical oracle CSV identical"
g++ -DCORERPG_SOURCE_DIR="\"$PWD\"" -Iinclude -Isrc -Itests -std=c++20 -O1 tests/recovery_process.cpp build/libCoreRPG.a -o "$D/recovery_process"
{
"$D/recovery_process" bond-write "$D/recovery"
"$D/recovery_process" bond-read "$D/recovery"
for scenario in history revocation; do
  "$D/recovery_process" authority-${scenario}-write "$D/authority"
  "$D/recovery_process" authority-${scenario}-read "$D/authority"
done
} | tee "$D/recovery.log"
echo "ALL FOCAL REGRESSIONS PASS"
