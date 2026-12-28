# UD-03.06 I7-B · Subsanación focal H01/H02/H03 · REV-06

PR [#84](https://github.com/robdor80/CoreRPG/pull/84), abierta en borrador. BASE `main` en `10bd5018fddcff0311e31c37b7acac0ea463f750`. Rama `ud-03-06-i7`, partida `fd82277d2d977705cf0249e8175d256015715ce8` y funcional `51d7095f926c5402bfb1f965d08b252c39ca0233`. La entrega en la PR registra el HEAD final y la CI aplicable. [Acta REV-05](https://github.com/robdor80/CoreRPG/pull/84#issuecomment-8102814556) · [Autorización](https://github.com/robdor80/CoreRPG/pull/84#issuecomment-8103259745) · [PGAD v1.0](https://github.com/robdor80/Videojuego_StarTrek/blob/main/proyecto/docs/PROTOCOLO_GENERAL_AUDITORIA_DOT.md)

## Matriz de subsanación

| Hallazgo | Corrección | Evidencia positiva | Evidencia negativa |
|---|---|---|---|
| H01 · P1 · Autoridad histórica | Para los terminales heredados, I3 verifica autoridad estructural sobre el prefijo y exige la atestación histórica del pack. El estado vital del corte se conserva como punto de partida del tramo TIME19. Las ejecuciones posteriores se validan sobre el prefijo por orden efectivo, también cuando la solicitud ya estaba en cola al activar. La misma regla rige las comprobaciones de autoridad de continuidad. | Migración y restauración en otro proceso con el titular de la unidad y un delegante intermedio inactivos y, en otro caso, fallecidos al corte. Se conservan los recibos de los actos históricos y los estados vitales originales. Un uso contemporáneo válido antes de la inactividad sigue aceptado después de restaurar. | La fuente deniega una atestación histórica y la restauración conserva el destino. Un titular inactivo o fallecido no admite un acto nuevo y el acto en cola con delegantes inactivos o fallecidos se rechaza al ejecutar. Convertir ese recibo en aceptado y recalcular el CRC da `core_rejected` sin sustituir el destino. |
| H02 · P1 · Revocación y reconstrucción | La ejecución ordinaria, el control directo I3 y la reconstrucción preparan las dos proyecciones con la misma función. La organización consulta la autoridad del prefijo anterior. El directorio de permisos se actualiza en la copia preparada tras esa validación. | Una revocación ordinaria autorizada puede usar la propia concesión que retira. Otro proceso restaura las imágenes anterior, posterior y reconciliada, y reproduce los bytes con captura y serialización directa. El titular de la unidad y la concesión todavía vigente conservan su acceso. | Un tercero sin autoridad recibe el rechazo ordinario sin perder acceso los titulares autorizados. Se rechazan el uso delegado, la consulta del documento, la página y el cursor tras la revocación. Una reconciliación crea otro intervalo y deja inutilizables los permisos revocados y los extinguidos con el intervalo anterior. |
| H03 · P3 · Precedencia | La [nota TIME19](ud-03-06-i7-time19.md) y la [descripción de la PR](https://github.com/robdor80/CoreRPG/pull/84) sitúan la implementación optativa v2 y el estado de aceptación de I7-B. | El preflight v1 queda identificado como antecedente. La sección principal de la PR enlaza la entrega focal y mantiene P40/P41 parciales. | El expediente general H2 queda fuera de esta revisión. |

[Preparación y reconstrucción I3](../../src/organization.cpp) · [Continuidad](../../src/continuity.cpp) · [Control I3 directo](../../src/bond_campaign.cpp) · [Pruebas entre procesos](../../tests/recovery_process.cpp)

## Verificación y dictamen técnico propuesto

**PASS técnico focal propuesto para H01/H02/H03.** En el HEAD inicial, el escritor del caso H01 rechaza la migración y el lector de H02 rechaza la imagen de revocación que su escritor generó correctamente. En el SHA funcional pasan las cuatro pruebas de escritura y lectura en procesos independientes y las 195 pruebas de regresión seleccionadas. La selección incluye las pruebas de publicación C08, la revocación del permiso P35, la privacidad registral y los márgenes de restauración y archivo. Coinciden las 439 huellas publicadas de TIME18 y las 837 de TIME19. [Contraprueba](../evidence/ud-03-06-i7/time19-rev06/baseline.log) · [Focal](../evidence/ud-03-06-i7/time19-rev06/focal.log) · [Regresión](../evidence/ud-03-06-i7/time19-rev06/regression.log) · [Compatibilidad](../evidence/ud-03-06-i7/time19-rev06/compatibility.log) · [Huellas nuevas](../evidence/ud-03-06-i7/time19-rev06/images.sha256) · [SHA256SUMS](../evidence/ud-03-06-i7/time19-rev06/SHA256SUMS)

La corrección se limita a la reconstrucción y preparación interna I3. Conserva los contratos de C07 y D05, los presupuestos, el formato wire y la ABI pública. El alcance acreditado es técnico y focal con la fuente vital controlada de pruebas. Los bancos históricos completos I5/I6 y H1 se conservan como evidencia previa. P40/P41 siguen parciales hasta dictamen independiente de Data y ratificación de Control Maestro.

## Reproducción en Linux

Desde la raíz, con GCC, el preset dev y el contenido externo que ya usa CI. `NIMROEL` apunta al checkout de `robdor80/Videojuego_Nimroel` en `0fdf16925ef6171acc6f4f65c13d134ffd043df3` y Python tiene instalados sus requisitos de `Tools/CoreRPG413/requirements.txt`. [Entorno registrado](../evidence/ud-03-06-i7/time19-rev06/environment.log)

```bash
set -euo pipefail
export LC_ALL=C
git diff --exit-code 51d7095f926c5402bfb1f965d08b252c39ca0233 HEAD -- src include tests CMakeLists.txt
cmake --preset dev -DCMAKE_CXX_COMPILER=g++ "-DCORERPG_NIMROEL_SOURCE_DIR=$NIMROEL"
cmake --build --preset dev --parallel 3
ctest --test-dir build/dev -V --no-tests=error -R '^Time19AuthorityProcess\.'
ctest --test-dir build/dev --no-tests=error --output-on-failure -j3 \
    -R '^(Time19\.|(Time19|Recovery)Process\.|Recovery[A-Z]|Adaptation|AgendaI[24]\.|(Physiology\.)?(Autonomy|Activity|Organization|Production|Logistics)|Initiative|History|TypedHistory|TypedSaveBudget|Context(Security|HostSecurity)Test)'
d="$PWD/docs/evidence/ud-03-06-i7"
(cd build/dev/tests/recovery-process && sha256sum -c "$d/b/prefixes.sha256")
(cd build/dev/tests/time19-process && sha256sum -c "$d/time19-functional/prefixes.sha256")
(cd build/dev/tests/time19-authority-process && sha256sum -c "$d/time19-rev06/images.sha256")
(cd "$d/time19-rev06" && sha256sum -c SHA256SUMS)
```

La contraprueba enlaza el mismo conductor contra el motor y las cabeceras del HEAD inicial. Los códigos esperados son 2, 0 y 2, respectivamente.

```bash
initial="$PWD/build/rev06-initial"
git worktree add --detach "$initial" fd82277d2d977705cf0249e8175d256015715ce8
cmake -S "$initial" -B "$initial/build" -DBUILD_TESTING=OFF \
    -DCORERPG_BUILD_CONTENT_JSON=OFF -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_COMPILER=g++
cmake --build "$initial/build" --parallel 3 --target CoreRPG
g++ -std=c++20 -g -DCORERPG_SOURCE_DIR=\""$PWD"\" -I"$initial/include" -I"$initial/src" \
    tests/recovery_process.cpp "$initial/build/libCoreRPG.a" -o "$initial/recovery"
status=0
"$initial/recovery" authority-history-write "$initial/images" || status=$?
test "$status" -eq 2
"$initial/recovery" authority-revocation-write "$initial/images"
status=0
"$initial/recovery" authority-revocation-read "$initial/images" || status=$?
test "$status" -eq 2
```
