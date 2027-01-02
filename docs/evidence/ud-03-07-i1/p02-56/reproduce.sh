#!/bin/bash
# From the repository root; no MSI or Codex. Ordinary CI remains separate.
set -euo pipefail
D=docs/evidence/ud-03-07-i1/p02-56
B=build/p025-reproduce-clean
mkdir -p "$B"/{obj,fixtures,regression/{frames,recovery,authority},development}
export CXXFLAGS='-std=c++20 -O1 -DNDEBUG -Wall -Wextra -Wpedantic -Iinclude -Isrc -DCORERPG_VERSION_STRING="0.1.0"'
export P025_OUT="$B"
xargs -a "$D/sources.txt" -P 4 -I {} bash -c 'set -e; f="$1"; g++ $CXXFLAGS -c "$f" -o "$P025_OUT/obj/$(basename "$f" .cpp).o"' _ {}
ar rcs "$B/libCoreRPG.a" "$B"/obj/*.o
flag=(-std=c++20 -O1 -DNDEBUG "-DCORERPG_SOURCE_DIR=\"$PWD\"" -Iinclude -Isrc -Itests)
g++ "${flag[@]}" tests/time19/development.cpp "$B/libCoreRPG.a" -o "$B/development-test"
"$B/development-test" write "$B/development"
"$B/development-test" read "$B/development"
python3 -B tests/time19/development_oracle.py "$B/development"
g++ "${flag[@]}" tests/time19/core_vital.cpp "$B/libCoreRPG.a" -o "$B/core-vital"
"$B/core-vital" "$B/fixtures"
"$B/core-vital" --recover-independent "$B/fixtures"
python3 -B tests/time19/core_vital_oracle.py "$B/fixtures"
python3 -B tests/time19/terminal_priority_oracle.py "$B/fixtures"
sed -e "s|^D=build/vital-regression$|D=$B/regression|" -e "s|build/libCoreRPG.a|$B/libCoreRPG.a|g" docs/evidence/ud-03-07-i1/p01-4-rev03/regression.sh >"$B/regression.sh"
bash "$B/regression.sh"
python3 -B docs/evidence/ud-03-07-i1/p01-6/verify-reproduced.py "$B" >"$B/reproduced.csv"
cmp "$B/reproduced.csv" docs/evidence/ud-03-07-i1/p01-6/reproduced.csv
echo '129/129 archive members byte-identical'
