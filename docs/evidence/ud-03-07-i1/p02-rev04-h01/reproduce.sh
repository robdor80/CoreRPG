#!/bin/bash
# Desde raíz del repositorio. Reutiliza el inventario de fuentes P02.5–.6.
set -euo pipefail
export PYTHONDONTWRITEBYTECODE=1
python3 -B docs/evidence/ud-03-07-i1/p02-rev04-h01/parent-oracle.py
B=build/p02-rev04-h01-reproduce
if [[ -e "$B" ]]; then echo "Use a clean checkout or move $B first" >&2; exit 1; fi
mkdir -p "$B"/{obj,fixtures,p01}
export CXXFLAGS='-std=c++20 -O1 -DNDEBUG -Wall -Wextra -Wpedantic -Iinclude -Isrc -DCORERPG_VERSION_STRING="0.1.0"'
export P02_H01_R1_BUILD="$B"
xargs -a docs/evidence/ud-03-07-i1/p02-56/sources.txt -P 4 -I {} bash -c 'set -e; f="$1"; g++ $CXXFLAGS -c "$f" -o "$P02_H01_R1_BUILD/obj/$(basename "$f" .cpp).o"' _ {}
ar rcs "$B/libCoreRPG.a" "$B"/obj/*.o
flags=(-std=c++20 -O1 -DNDEBUG "-DCORERPG_SOURCE_DIR=\"$PWD\"" -Iinclude -Isrc -Itests)
g++ "${flags[@]}" tests/time19/development.cpp "$B/libCoreRPG.a" -o "$B/development"
"$B/development"
"$B/development" write "$B/fixtures"
"$B/development" read "$B/fixtures"
python3 -B tests/time19/development_oracle.py "$B/fixtures"
g++ "${flags[@]}" tests/time19/core_vital.cpp "$B/libCoreRPG.a" -o "$B/core-vital"
g++ "${flags[@]}" tests/time19/lifecycle.cpp "$B/libCoreRPG.a" -o "$B/lifecycle"
"$B/core-vital" "$B/p01"
"$B/core-vital" --recover-independent "$B/p01"
python3 -B tests/time19/core_vital_oracle.py "$B/p01"
python3 -B tests/time19/terminal_priority_oracle.py "$B/p01"
"$B/lifecycle"
