# Reproducción focal REV-02 (Linux, GCC 14.2.0)

Ejecutar desde el checkout del candidato completo. Solo pruebas de desarrollador privadas en memoria, no restauración DMP, campaña física ni G3. El banco reconstruye objetos Core no demográficos desde los mismos blobs de REV-01 (sin cambios en esta revisión); los seis cpp demográficos más contracts.cpp se recompilan. La biblioteca JSON opcional no es dependencia del banco.

```bash
set -eu
set -o pipefail
d=$(mktemp -d)
mkdir -p "$d/core" "$d/work"
# Enumerar las fuentes del target CoreRPG; excluir el adaptador JSON opcional y los seis productores demográficos.
sed -n '/^target_sources(/,/src\/world_state.cpp/p' CMakeLists.txt | grep -o 'src/[^ ]*\.cpp' | grep -v demography | while IFS= read -r f; do
  g++ -std=c++20 -O0 -g0 -DNDEBUG -Iinclude -Isrc '-DCORERPG_VERSION_STRING="0.1.0"' -c "$f" -o "$d/core/$(basename "$f" .cpp).o"
done
ar rcs "$d/core.a" "$d/core/"*.o
for f in src/demography*.cpp tests/demography/contracts.cpp; do
  g++ -std=c++20 -O0 -g0 -DNDEBUG -Iinclude -Isrc -Itests "-DCORERPG_SOURCE_DIR=\"$PWD\"" -Wall -Wextra -Wpedantic -Wno-missing-field-initializers -Wno-range-loop-construct -c "$f" -o "$d/work/$(basename "$f" .cpp).o"
done
g++ "$d/work/"*.o "$d/core.a" -pthread -o "$d/check"
"$d/check"
"$d/check" cohort
"$d/check" cohort-rev02
"$d/check" cohort-gestated
"$d/check" birth-scale
python3 -B tests/demography/catalog_oracle.py --check
python3 -B tests/demography/sizing_oracle.py
```

Mutantes de contraste (copias temporales, no código de producto). Modificar únicamente la ocurrencia indicada, compilar esa fuente con los mismos flags, relinkar sustituyendo el objeto correspondiente y ejecutar el modo indicado. Exit 1 esperado; comprobar la línea de aserción en negative-mutations.log. No son ejecución independiente de Data ni reconstrucción íntegra del padre.

| Caso | Archivo | Sustitución | Modo |
|---|---|---|---|
| H01-photo | demography_stage.cpp | `!a->matches_population(initial_segments,initial_legacy,members,root.world.population_memberships())` → `false` | cohort-rev02 |
| H02-prefix | demography_process.cpp | `cut.key=event->request.key;cut.revision_after=core.revision();` → `cut.prefix=timeline.terminal_count();cut.key=event->request.key;cut.revision_after=core.revision();` | cohort |
| H03-pending | demography_birth.cpp | `if(pending>unit->i-local->i-q.quantity)return {};` → `if(false)return {};` | 25 |

El banco completo produce 184 líneas PASS (154 anteriores + 30 nuevas agrupadas). En cohort: 16 escenarios y 136 fronteras persistentes independientes (4 sin DEV × 13 + 6 DEV × 14); en photo: 12 pruebas de foto/lote, más 46 pares exacto/-1 del acto (2 portadores × (11 sin DEV + 12 DEV)). En gestated: 12 comparaciones completo/partido y 2 escenarios de población/reserva individual. No sumar estas repeticiones como puertas o pruebas D08 nuevas. Las líneas de máximo de 10.000+2 y los goldens son regresión lógica, no medición física o DMP2.
