#!/bin/bash
# Desde raíz. Reconstrucción limpia opcional: REBUILD=1 bash <este script>.
set -euo pipefail
D=docs/evidence/ud-03-07-i1/p01-4-rev04
sha256sum -c "$D/source-SHA256SUMS"
mkdir -p build/rev04-reproduce
if [[ "${REBUILD:-0}" == 1 ]]; then
    mkdir -p build/rev04-reproduce/obj
    export CXXFLAGS='-std=c++20 -O1 -DNDEBUG -Iinclude -Isrc -DCORERPG_VERSION_STRING="0.1.0"'
    xargs -a "$D/../p01-4-rev03/sources.txt" -P 4 -I {} bash -c 'set -e; f="$1"; g++ $CXXFLAGS -c "$f" -o "build/rev04-reproduce/obj/$(basename "$f" .cpp).o"' _ {}
    ar rcs build/rev04-reproduce/libCoreRPG.a build/rev04-reproduce/obj/*.o
    LIB=build/rev04-reproduce/libCoreRPG.a
else
    LIB=build/libCoreRPG.a
fi
g++ -std=c++20 -O1 -DNDEBUG -Iinclude -Isrc -Itests -DCORERPG_SOURCE_DIR='"."' tests/time19/core_vital.cpp "$LIB" -o build/rev04-reproduce/core_vital
build/rev04-reproduce/core_vital --rev04 build/rev04-reproduce/fixtures
python3 -B tests/time19/terminal_priority_oracle.py build/rev04-reproduce/fixtures
