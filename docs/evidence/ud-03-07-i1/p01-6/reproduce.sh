#!/bin/bash
# From repository root. Uses the already fingerprinted P01.4 functional library
# (optional clean build; source list and command retained from REV-03).
set -euo pipefail
D=docs/evidence/ud-03-07-i1/p01-6
B=build/p016-reproduce
sha256sum -c "$D/source-SHA256SUMS"
mkdir -p "$B"/{regression/{frames,recovery,authority},fixtures}
python3 -B tests/time19/p01_5_inventory.py .
if [[ "${REBUILD:-0}" == 1 ]]; then
    mkdir -p "$B/obj"
    export CXXFLAGS='-std=c++20 -O1 -DNDEBUG -Iinclude -Isrc -DCORERPG_VERSION_STRING="0.1.0"'
    xargs -a "$D/../p01-4-rev03/sources.txt" -P 4 -I {} bash -c 'set -e; f="$1"; g++ $CXXFLAGS -c "$f" -o "build/p016-reproduce/obj/$(basename "$f" .cpp).o"' _ {}
    ar rcs "$B/libCoreRPG.a" "$B"/obj/*.o
    LIB="$B/libCoreRPG.a"
else
    grep 'build/libCoreRPG.a' "$D/../p01-5/environment.txt" | sha256sum -c -
    LIB=build/libCoreRPG.a
fi
g++ -std=c++20 -O1 -DNDEBUG -Iinclude -Isrc -Itests -DCORERPG_SOURCE_DIR='"."' tests/time19/core_vital.cpp "$LIB" -o "$B/core_vital"
"$B/core_vital" "$B/fixtures"
"$B/core_vital" --recover-independent "$B/fixtures"
python3 -B tests/time19/core_vital_oracle.py "$B/fixtures"
sed -e 's|^D=build/vital-regression$|D=build/p016-reproduce/regression|' -e "s|build/libCoreRPG.a|$LIB|g" "$D/../p01-4-rev03/regression.sh" >"$B/regression.sh"
bash "$B/regression.sh"
python3 -B "$D/verify-reproduced.py" "$B" >"$B/reproduced.csv"
cmp "$B/reproduced.csv" "$D/reproduced.csv"
echo '129/129 archive members identical'
