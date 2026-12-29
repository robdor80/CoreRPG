# P01.4-A — reproducción focal (Linux, GCC 14.2.0)

Base de trabajo: HEAD cde0f03b6ce4b508bc8792e6f710e07ddc412bb0. Fuente exacta recuperada mediante el conector GitHub. Sin Codex, MSI, bancos de rendimiento, certificación G1 ni auditoría DOT nueva. CMake/GTest no instalados en este entorno; compilación manual del núcleo con 55 unidades. Para reproducir las comprobaciones focales:

```bash
mkdir -p build/obj build/core-vital
python3 - <<'PY'
import re, pathlib
p = pathlib.Path('CMakeLists.txt').read_text().split('target_sources(',1)[1].split('PUBLIC',1)[0]
pathlib.Path('build/sources.txt').write_text('\n'.join(re.findall(r'\bsrc/[\w_]+\.cpp\b',p))+'\n')
PY
export CXXFLAGS='-std=c++20 -O1 -DNDEBUG -Wall -Wextra -Wpedantic -Iinclude -Isrc -DCORERPG_VERSION_STRING="0.1.0"'
xargs -a build/sources.txt -P 4 -I {} bash -c 'set -e; f="$1"; g++ $CXXFLAGS -c "$f" -o "build/obj/$(basename "$f" .cpp).o"' _ {}
ar rcs build/libCoreRPG.a build/obj/*.o
g++ -std=c++20 -O1 -DNDEBUG -Iinclude -Isrc -Itests -DCORERPG_SOURCE_DIR=\"$PWD\" tests/time19/core_vital.cpp build/libCoreRPG.a -o build/core_vital
build/core_vital build/core-vital
python3 -B tests/time19/core_vital_oracle.py build/core-vital
(cd build/core-vital && sha256sum initial crossing confirmed)
```

Regresión acumulativa focal: mismos comandos de [P01.3](../p01-3/commands.md) con directorio nuevo `build/vital-regression`, incluyendo comparaciones de transcripción TIME17/18 y CSV histórico H1, 33 casos de oráculo/escritor y recuperación bond/history/revocation en procesos distintos. Todos los comandos focales finales terminaron con código 0. No se repiten ni sustituyen las certificaciones G7/G8. En esta sesión hubo un error de compilación en el primer añadido de prueba de admisión (tipo InitialProperty en vez de CompositeProperty) y dos aserciones incorrectas del oráculo en borradores (polinomio CRC-32 frente a CRC32C y asumir 97 B en vez de 106 B por reserva de cruce); subsanados antes de la ejecución final. No se presentan esos borradores como PASS.

Los tres hashes de imágenes reproducibles se registran en native.log; no se suben binarios ni capturas completas redundantes. La prueba independiente verifica los bytes exactos y el presupuesto, no depende de la tabla de hechos del custodio. La prueba bajo saturación tiene 0 B libres al activar y 18 B libres inmediatamente antes de confirmar: los dos cruces generación 1 liberan 9 B cada uno de su reserva (causa opcional). No equivale por tanto a demostrar capacidad libre exactamente cero en la frontera terminal nativa. El H02 heredado conserva sus pruebas de capacidad exacta.
