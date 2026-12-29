# P01.4-C: reproducción focal

Entorno Linux x86_64, GCC 14.2.0, C++20, -O1 -DNDEBUG. Se compiló la biblioteca completa (55 unidades de src, archivo estático) con flags -Iinclude -Isrc y CORERPG_VERSION_STRING="0.1.0"; tras ajustes finales se recompilaron las unidades tocadas y se regeneró el archivo estático.

Desde la raíz, con la biblioteca compilada:

- `g++ -std=c++20 -O1 -DNDEBUG -Iinclude -Isrc -Itests -DCORERPG_SOURCE_DIR='"."' tests/time19/core_vital.cpp build/libCoreRPG.a -o build/core_vital`
- `build/core_vital build/p014c-fixtures`
- `build/core_vital --recover-independent build/p014c-fixtures` (nuevo proceso)
- `python3 -B tests/time19/core_vital_oracle.py build/p014c-fixtures`
- Regresión mediante los ejecutables de `tests/time19/lifecycle.cpp`, `core.cpp` (seed y old), `functional.cpp`, `h1_preflight.py`, `h1_oracle.py` y `tests/recovery_process.cpp` (bond-write/read, authority-history-write/read y authority-revocation-write/read). Se compararon el transcript TIME17/18 y el CSV H1 con la evidencia certificada existente, no con nuevas expectativas. La campaña de regresión histórica se ejecutó antes de los ajustes finales de comentario/formato y de dos guardas para impedir circulación pública del nuevo discriminante. Prueba focal y oráculo repetidos sobre código final.

Los fixtures son generados por el ejecutable y no requieren una autoridad externa de eventos; el custodian del ensayo sólo da pertenencia y constata que no interviene en la prueba de origen. El CSV fija huellas de tramas producidas, no acredita todos los pares históricos. Al evaluar estabilidad entre compiladores, usar el oráculo de bytes y la igualdad de reserialización; no actualizar las huellas en caso de discrepancia sin investigarla.

No se ejecutó MSI, banco de 10.000 NPC, P01.5/P01.6 ni certificación G1. CI debe verificarse sobre el HEAD publicado; no se extrapola el estado del padre.
