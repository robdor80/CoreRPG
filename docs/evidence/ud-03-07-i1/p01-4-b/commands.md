# Evidencia local — P01.4-B
GCC 14.2.0, C++20, Linux cloud, -O1 -DNDEBUG para la librería y fuente focal. Sin Codex ni MSI.
- Construcción: las 55 unidades de src con -std=c++20 -O1 -DNDEBUG -Wall -Wextra -Wpedantic -Iinclude -Isrc y CORERPG_VERSION_STRING="0.1.0"; archivo estático ar rcs. Recompilar unidades modificadas tras cambios finales.
- `g++ -std=c++20 -O1 -DNDEBUG -Iinclude -Isrc -Itests -DCORERPG_SOURCE_DIR="\"$PWD\"" tests/time19/core_vital.cpp build/libCoreRPG.a -o build/core_vital`
- `build/core_vital build/core-vital`
- `python3 -B tests/time19/core_vital_oracle.py build/core-vital`
- Banco focal heredado: compilar y lanzar time19/lifecycle.cpp, time19/core.cpp en modo seed/old, time19/functional.cpp, tests/recovery_process.cpp (bond-write/read, authority-history-write/read, authority-revocation-write/read); `h1_preflight.py write`, `h1_oracle.py`; comparación byte a byte de CSV H1 y transcripción TIME17/18 de UD-03.06 contra archivos previamente ratificados.
- Huellas SHA-256 de los frames generados y de los logs. Los frames reproducibles no se adjuntan al repositorio para evitar duplicar binarios.
