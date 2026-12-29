#!/bin/bash
# Execute from repository root with GCC 14.2 or equivalent C++20 compiler.
set -euo pipefail
D=docs/evidence/ud-03-07-i1/p01-4-rev03
mkdir -p build/obj build/rev03-fixtures build/vital-regression/{recovery,authority}
export CXXFLAGS='-std=c++20 -O1 -DNDEBUG -Wall -Wextra -Wpedantic -Iinclude -Isrc -DCORERPG_VERSION_STRING="0.1.0"'
xargs -a "$D/sources.txt" -P 4 -I {} bash -c 'set -e; f="$1"; g++ $CXXFLAGS -c "$f" -o "build/obj/$(basename "$f" .cpp).o"' _ {}
ar rcs build/libCoreRPG.a build/obj/*.o
g++ -std=c++20 -O1 -DNDEBUG -Iinclude -Isrc -Itests -DCORERPG_SOURCE_DIR='"."' tests/time19/core_vital.cpp build/libCoreRPG.a -o build/core_vital_rev03
build/core_vital_rev03 build/rev03-fixtures
build/core_vital_rev03 --recover-independent build/rev03-fixtures
python3 -B tests/time19/core_vital_oracle.py build/rev03-fixtures
bash "$D/regression.sh"
