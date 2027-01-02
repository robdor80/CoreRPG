#!/bin/bash
# Desde raíz. P01.5 materialización focal, no ejecutar P01.6.
set -euo pipefail
D=docs/evidence/ud-03-07-i1/p01-5
sha256sum -c "$D/source-SHA256SUMS"
mkdir -p build/p015-reproduce
if [[ "${REBUILD:-0}" == 1 ]]; then
    mkdir -p build/p015-reproduce/obj
    export CXXFLAGS='-std=c++20 -O1 -DNDEBUG -Iinclude -Isrc -DCORERPG_VERSION_STRING="0.1.0"'
    xargs -a "$D/../p01-4-rev03/sources.txt" -P 4 -I {} bash -c 'set -e; f="$1"; g++ $CXXFLAGS -c "$f" -o "build/p015-reproduce/obj/$(basename "$f" .cpp).o"' _ {}
    ar rcs build/p015-reproduce/libCoreRPG.a build/p015-reproduce/obj/*.o
    LIB=build/p015-reproduce/libCoreRPG.a
else
    LIB=build/libCoreRPG.a
fi
g++ -std=c++20 -O1 -DNDEBUG -Iinclude -Isrc -Itests -DCORERPG_SOURCE_DIR='"."' tests/time19/core_vital.cpp "$LIB" -o build/p015-reproduce/core_vital
build/p015-reproduce/core_vital --p01-5 build/p015-reproduce/fixtures
python3 -B tests/time19/p01_5_oracle.py build/p015-reproduce/fixtures
python3 -B tests/time19/p01_5_inventory.py .
