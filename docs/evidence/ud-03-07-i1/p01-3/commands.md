# P01.3 — ejecución focal Linux / GCC 14.2.0

Fuente recuperada desde GitHub HEAD `703ec48cc99ed882637c884f1fce5b49a8c21eb6` por conector, SHA de blobs de los 141 archivos iniciales comprobados antes de editar. Candidato: four source files, dedicated test and CMake registration in same delivery. Linux x86_64; build Core-only manual (no CMake/GTest in this workspace). No bench performance, Codex or MSI. The warnings in `compile.log` are retained; no errors. No blanket PASS for CI or G1.

```bash
# Source list parsed from PRIVATE target_sources(CoreRPG ... PUBLIC) in CMakeLists.txt
python3 - <<'PY'
import re, pathlib
p = pathlib.Path('CMakeLists.txt').read_text().split('target_sources(',1)[1].split('PUBLIC',1)[0]
pathlib.Path('build/sources.txt').write_text('\n'.join(re.findall(r'\bsrc/[\w_]+\.cpp\b',p))+'\n')
PY
mkdir -p build/obj
export CXXFLAGS='-std=c++20 -O1 -DNDEBUG -Wall -Wextra -Wpedantic -Iinclude -Isrc -DCORERPG_VERSION_STRING="0.1.0"'
xargs -a build/sources.txt -P 4 -I {} bash -c 'set -e; f="$1"; g++ $CXXFLAGS -c "$f" -o "build/obj/$(basename "$f" .cpp).o"' _ {}
ar rcs build/libCoreRPG.a build/obj/*.o
g++ -std=c++20 -O1 -DNDEBUG -Iinclude -Isrc -Itests -DCORERPG_SOURCE_DIR=\"$PWD\" tests/time19/lifecycle.cpp build/libCoreRPG.a -o build/lifecycle
build/lifecycle
mkdir -p build/h1/frames
for mode in core functional; do
  g++ -DCORERPG_SOURCE_DIR=\"$PWD\" -Iinclude -Isrc -Itests -std=c++20 -O1 tests/time19/$mode.cpp build/libCoreRPG.a -o build/h1/$mode
done
build/h1/core seed build/h1 >build/h1/core.log
sed -n '/^legacy17 /,/^unlinked /p' docs/evidence/ud-03-06-i7/time19/run.log | cmp - build/h1/core.log
python3 -B tests/time19/h1_preflight.py write build/h1 >build/h1/preflight.log
cmp build/h1/h1.csv docs/evidence/ud-03-06-i7/time19-h1/h1.csv
build/h1/core old build/h1 >build/h1/old.log
python3 -B tests/time19/h1_oracle.py build/h1 >build/h1/oracle.log
build/h1/functional build/h1 >build/h1/writer.csv 2>build/h1/writer.log
g++ -DCORERPG_SOURCE_DIR=\"$PWD\" -Iinclude -Isrc -Itests -std=c++20 -O1 tests/recovery_process.cpp build/libCoreRPG.a -o build/recovery_process
mkdir -p build/recovery build/authority
build/recovery_process bond-write build/recovery
build/recovery_process bond-read build/recovery
for scenario in history revocation; do
  build/recovery_process authority-${scenario}-write build/authority
  build/recovery_process authority-${scenario}-read build/authority
done
```

All recorded commands returned 0 for the final candidate, including both `cmp` comparisons. Recovery stdout published together. A prior retrieval batch exceeded the shell argument bound; resumed in smaller chunks; final 141/141 blobs matched. A later source scan of other 160 C++/header files found only a fixture and a benchmark authority, the latter refuses all vital verification. Fixture hashes calculated from decoded hex and original bytes; rows for generated TIME19 from the regenerated frames. No synthetic source is reclassified as production.
