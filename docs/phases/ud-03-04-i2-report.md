# UD-03.04-I2 — Informe para G2

Base `055be3c740999f27552215221d4da5e00da22368`. PR #60 en borrador. El motor, las pruebas y el banco de esta entrega se fijan en `b880c8e190d5a74f09fef40dc994a66529ea4ccc`. El head definitivo y las dos ejecuciones de CI que lo verifican se registran en el comentario de entrega para que las referencias identifiquen el commit publicado. [PR #60](https://github.com/robdor80/CoreRPG/pull/60) · [Diseño y codec](ud-03-04-i2-design.md)

## Matriz de aceptación

| Control | Implementación | Evidencia verificable |
|---|---|---|
| P07 | Reloj y heap únicos. Controles de clase 0, legado clase 1, autonomía clase 2. Estado efectivo de cancelación desde el control y terminal al pasar su propia clave. Caducidad exclusiva al procesar. | `SameTickPreemptionAndIndependentLegacyOrder`, `ExpirationAuthorityRetryAndConsolidatedCause`. Los oráculos históricos y goldens quedan activos. |
| P08 | El validador tipado se ejecuta en cada transferencia. Las solicitudes con metadatos I2 y controles consultan la política actual. El reintento conserva raíz, generación y asociación con su predecesor. Se rechazan bifurcaciones, reintentos de éxito y colisiones. | `ExpirationAuthorityRetryAndConsolidatedCause`, `I2WorldRngAndEventPublicationAreAtomicAtEveryFailure`. Reintento exacto después de restauración y bloqueo por causa consolidada. |
| P09 | Interrupción previa sin efectos e interrupción de un sucesor con referencia a un checkpoint confirmado. La recuperación puede asociar sus causas con ese checkpoint y el control confirmado. | `InterruptBeforeAndAfterCommitAndResumeFromCheckpoint`. Conserva el recibo y la modificación del checkpoint. Una intervención urgente no puede retroceder la frontera. |
| P10 | Vista inmutable del registro terminal y entrega ordenada por acontecimiento y destinatario. Cursor interno durable y ACK idempotente. Recibo de sesión opaco, con autorización actual e invalidación al restaurar o cerrar. | `RestoreFanoutAndInvalidateSessionWithoutLeakingPrivateCauses`, `AgendaProcess.*-i2.read`, golden independiente a mitad de un fanout. ACK de sesión preserva todos los bytes y ACK interno preserva mundo, RNG y terminales. |
| P11 | Presupuestos separados de acciones, efectos, producción y entrega. Propagación localizada por destinatario explícito. Guardabilidad cargada antes del alta y publicación de índice/recibo preparada antes del efecto. | `DifferentBudgetsAndMidHorizonRestoreHaveIdenticalTraceAndRoot`, pruebas I1 de capacidad y R-I1-01A/B/C, banco Cloud indexado y de barrido. |
| P12 | Migración explícita de copia v4 → v5. El prefijo viejo termina en su misma clave y conserva su recibo. Lectores v1–v4 y SAVE históricos. Restauración conjunta con preparación previa de destinos. | `ExplicitMigrationPreservesHistoricalPrefixAndChecksNewWire`, `IndependentGoldenAndMalformedLifecycle`, dos pares de pruebas de proceso v5 y fallos de asignación de mundo, RNG, agenda y restauración. |

C04 y UDA04 se concretan en los controles de orden, más de 4.096 terminales, causas consolidadas y prefijos. UDA05 conserva el reloj, formato y salida legacy con la agenda desactivada. El fixture de transición de producto F04/H09 sigue en el alcance ya ratificado. C06 aporta la frontera de checkpoints y autorización. C08 sitúa la sesión del consumidor detrás de una proyección autorizada. [UD-02 fijada](https://github.com/robdor80/Videojuego_StarTrek/blob/757f83c49018951a625502f2a60c9494a5385257/proyecto/docs/architecture/host/UD_02_CONTRATOS_UNIVERSO_DINAMICO_v1_2026-11-29.md) · [Plan UD-03.04](ud-03-04-agenda-causality-plan.md)

## Decisiones que debe revisar Dirección Técnica

- La caducidad se evalúa en el tick de la clave. Para producir el recibo exactamente en el vencimiento, el productor fija la clave en ese tick. El objetivo cancelado conserva su plaza pendiente hasta consolidar el recibo en su clave original. Un control efectivo prevalece sobre caducidad y rechazo causal, y la caducidad prevalece sobre rechazo causal. Para un intento cancelado, la intervención referencia un control anterior en el orden de ejecución. El objetivo puede haberse emitido antes que el control.
- La política de autorización es una función privilegiada, determinista y de lectura sobre el prefijo actual. El productor también acredita los destinatarios antes de encolar. El despachador revalida la proyección a la entrega. El valor público sólo comunica la presencia autorizada de una notificación mediante un recibo de sesión.
- El progreso interno de propagación no tiene tick de agenda. La entrega de un hecho confirmado no retrasa el reloj ni modifica su terminal. El receptor interno debe manejar duraderamente `(evento, destinatario)` antes del ACK. La confirmación del cursor es idempotente y permanece al guardar. Una entrega sin confirmación se consulta otra vez tras restaurar.
- Cada paso admite una operación legacy o una transferencia tipada indivisible. El RNG pertenece a las operaciones legacy actuales. Una transacción de dominio futura con consumos tipados y RNG propio requiere su frontera transaccional correspondiente. Los dominios de INV-10, INV-11.02 e INV-15 usan las fronteras documentadas sin quedar implementados por este candidato.
- La migración puede devolver un rechazo de capacidad para una captura v4 que agote la reserva. El archivo previo conserva su lector y sus bytes. El envelope v5 añade 24 bytes de cabecera y 8 por recibo, más los metadatos declarados. Los límites de SAVE y la semántica del índice inverso siguen siendo los de I1. [Contrato R-I1-01C](ud-03-04-i1-r-i1-01c-contract.md) · [Evidencia R-I1-01C](ud-03-04-i1-r-i1-01c.md)

## Resultados de pruebas y rendimiento

La suite completa local con GCC Debug, ContentJson y el pack externo ejecutó **670/670 PASS**. La matriz incluye el límite exacto de reserva v5, una causa que sobrevive a más de 4.096 terminales, la reanudación entre procesos y los fallos de asignación de almacenamiento del control, la publicación, la admisión que reserva un ordinal y la restauración. [CTest](evidence/ud-03-04-i2/cloud/gcc-debug-ctest.log.gz) · [JUnit](evidence/ud-03-04-i2/cloud/gcc-debug-junit.xml.gz)

El diferencial Release reutilizó el banco de R-I1-01C con los mismos 110 casos históricos en el SHA autorizado y en el motor I2. Coincidieron los resultados y las propiedades de los oráculos, incluidas las asignaciones inyectadas. [Manifiesto y ejecuciones del diferencial](evidence/ud-03-04-i2/cloud/differential)

La matriz Cloud Release completó **3.072 lotes medidos en 96 casos** con GCC 14.2, CPU lógico 0 del invitado AMD EPYC 7763 y una cuota de dos CPU. I1 v4, I2 v4 e I2 v5 coincidieron en los digests de las cuatro cargas compartidas, en las tres escalas y en ambos perfiles. Los perfiles indexado y de barrido dieron el mismo digest también en las cargas nuevas. La población indica entidades inscritas, más la identidad legacy del fixture. Las cuatro operaciones nuevas se midieron en I2 con los mismos tamaños de lote, escalas y perfiles. I1 carece de controles y propagación, por lo que la comparación directa de esa semántica comienza en I2. [Muestras crudas](evidence/ud-03-04-i2/cloud/samples.csv.gz) · [Estadísticas por fase y escenario](evidence/ud-03-04-i2/cloud/summary.json.gz) · [CPU invitada](evidence/ud-03-04-i2/cloud/lscpu.txt)

Los tiempos son p50 / p95 / p99 en ms. La fila de restauración cronometra la validación y la instalación desde bytes tras un prefijo de 32 trabajos. Las demás filas cronometran el avance de las 64 entradas, incluidas las cuatro llamadas de 16 del presupuesto parcial.

| Entidades | Carga indexada | I1 v4 | I2 v4 | I2 v5 |
|---:|---|---:|---:|---:|
| 1.000 | Ordinaria | 0,211 / 0,444 / 0,582 | 0,184 / 0,359 / 0,494 | 0,185 / 0,384 / 0,497 |
| 1.000 | Simultánea | 0,227 / 0,384 / 0,443 | 0,227 / 0,400 / 1,071 | 0,238 / 0,401 / 0,417 |
| 1.000 | Parcial | 0,186 / 2,916 / 12,506 | 0,187 / 0,398 / 0,400 | 0,224 / 0,525 / 0,689 |
| 1.000 | Restauración | 3,962 / 7,191 / 8,456 | 3,852 / 5,169 / 5,543 | 4,175 / 32,173 / 144,735 |
| 10.000 | Ordinaria | 0,197 / 0,393 / 0,436 | 0,192 / 2,263 / 2,314 | 0,246 / 0,485 / 0,510 |
| 10.000 | Simultánea | 0,211 / 0,564 / 1,324 | 0,218 / 0,453 / 0,606 | 0,267 / 0,445 / 0,551 |
| 10.000 | Parcial | 0,217 / 0,448 / 0,521 | 0,226 / 0,470 / 0,531 | 0,201 / 0,492 / 0,709 |
| 10.000 | Restauración | 27,511 / 38,560 / 43,005 | 31,012 / 49,673 / 49,738 | 27,674 / 32,826 / 41,651 |
| 30.000 | Ordinaria | 0,206 / 0,342 / 0,393 | 0,195 / 0,381 / 0,411 | 0,193 / 0,307 / 0,375 |
| 30.000 | Simultánea | 0,193 / 0,411 / 0,419 | 0,197 / 0,332 / 0,388 | 0,197 / 1,022 / 2,330 |
| 30.000 | Parcial | 0,192 / 0,385 / 0,420 | 0,193 / 0,407 / 9,837 | 0,238 / 0,570 / 1,279 |
| 30.000 | Restauración | 92,795 / 113,477 / 129,577 | 84,730 / 124,889 / 130,641 | 84,067 / 105,834 / 153,174 |

| Entidades | I2 cancelación | I2 revocación | I2 interrupción | I2 propagación de 4.096 entregas |
|---:|---:|---:|---:|---:|
| 1.000 | 0,012 / 0,016 / 0,032 | 0,007 / 0,009 / 0,009 | 0,013 / 0,016 / 0,017 | 0,203 / 0,587 / 1,654 |
| 10.000 | 0,011 / 0,067 / 0,082 | 0,006 / 0,008 / 0,008 | 0,014 / 0,018 / 0,025 | 0,199 / 0,393 / 0,508 |
| 30.000 | 0,010 / 0,015 / 0,043 | 0,007 / 0,009 / 0,056 | 0,013 / 0,014 / 0,015 | 0,182 / 0,283 / 0,407 |

El banco registra throughput por fase, asignaciones C++ y bytes acumulados solicitados, RSS, HWM, bytes serializados y entradas pendientes. La carga de restauración conserva 32 trabajos pendientes en el checkpoint. Cada lote de fanout ejecuta 64 transacciones y entrega 4.096 pares de acontecimiento y destinatario.

A 10.000 entidades, el avance ordinario indexado en v5 registró **0,485 ms p95 y 0,510 ms p99** y 260.580 entradas/s de mediana. En ese avance la mediana fue de 0 asignaciones y 0 bytes solicitados por lote. El archivo final ordinario pesó 1,02 MiB. En el caso de restauración, el pico incremental de RSS fue 15,00 MiB sobre el proceso inicial, con 20,45 ms p95 de guardado y 32,83 ms p95 de carga. El perfil completo conservó su barrido y registró 125,96 ms p95 en avance ordinario. Las mediciones corresponden a Core headless con entidades sintéticas. C07 mantiene sus referencias PC de 10/25 ms p95/p99, 256 MiB incrementales, 128 MiB de guardado y 3 s de guardado/carga. La certificación en hardware físico sigue pendiente.

### Variación de latencia y reserva previa

El motor inicial amplió el índice de acontecimientos durante el avance. En el caso ordinario indexado de 30.000 entidades, dos lotes de cola coincidieron con solicitudes de memoria de 16.376 y 32.760 bytes. Otra repetición también presentó picos sin asignación en el lote. Se trasladó la reserva a la admisión y a la reconstrucción, con subsanación previa al primer efecto si una copia de la agenda pierde la capacidad ociosa. La matriz final registró cero asignaciones en todos los lotes ordinarios de avance v5. Los 96 digests coincidieron entre los resultados anteriores y posteriores a la reserva. El p95 de I1 / I2 v5 indexado a 30.000 fue 0,342 / 0,307 ms en CPU 0 y 0,529 / 0,528 ms en CPU 2. [Serie anterior](evidence/ud-03-04-i2/cloud/before-ordinal-reserve) · [Control CPU 2](evidence/ud-03-04-i2/cloud/cpu2/samples.csv.gz)

En restauración indexada a 30.000, el p95 I1 / I2 v5 fue 113,48 / 105,83 ms en CPU 0 y 166,28 / 154,81 ms en CPU 2. El barrido completo tuvo un extremo de I2 v5 en la serie final de CPU 0. El p95 fue 227,66 ms de reloj y 206,17 ms de CPU de hilo, con 85,57 ms de mediana de reloj. En la repetición anterior del mismo caso, el p95 de I1 / I2 v5 fue 121,15 / 101,98 ms. La diferencia de cola varió entre series y entre modos v4/v5. Las medidas de CPU de hilo permiten distinguir parte de la espera de planificación, pero también registran variación dentro de la ejecución. Los picos del barrido quedan en la evidencia para auditoría. [Muestras y CPU por fase](evidence/ud-03-04-i2/cloud/summary.json.gz)

## CI del motor

El SHA funcional `b880c8e190d5a74f09fef40dc994a66529ea4ccc` completó **12/12 trabajos** entre las ejecuciones de push y PR. El motor anterior a la reserva de ordinales completó sus propios 12 trabajos. El comentario de entrega enlaza la verificación adicional del SHA definitivo que incorpora este informe y la evidencia. [CI del motor en la PR](https://github.com/robdor80/CoreRPG/actions/runs/48966124132) · [CI de push del motor](https://github.com/robdor80/CoreRPG/actions/runs/48966119707) · [CI anterior a la reserva](https://github.com/robdor80/CoreRPG/actions/runs/48964866887)

| Configuración | Pruebas en la ejecución de PR |
|---|---:|
| Linux GCC con ContentJson y pack externo | 670 PASS |
| Windows MSVC con ContentJson y pack externo | 669 PASS, 1 SKIP histórico de permiso de lectura |
| Core-only Release Linux GCC | 549 PASS |
| Core-only Release Windows MSVC | 549 PASS |
| Core-only Linux GCC ASan/UBSan | 549 PASS |
| ContentJson Linux GCC y pack externo ASan/UBSan | 12 PASS |

## Reproducción

El pack de la suite completa es `robdor80/Videojuego_Nimroel@0fdf16925ef6171acc6f4f65c13d134ffd043df3`, el mismo ref de CI.

```bash
cmake --preset dev -DCORERPG_NIMROEL_SOURCE_DIR=/ruta/al/pack-fijado
cmake --build --preset dev --parallel 2
ctest --preset dev --output-junit /tmp/i2-ctest.xml
python3 -B tests/fixtures/generate_agenda_v5_golden.py
git diff --exit-code -- tests/fixtures/agenda-v5-golden.hex
```

El banco reside junto al de R-I1-01C y reutiliza sus fixtures de transferencias, perfiles y contadores de asignación. Cada caso usa cuatro lotes de calentamiento y 32 medidos, 64 entradas por lote. El escenario de interrupción confirma un checkpoint y procesa el resto en la fase medida de avance. El fanout concentra 4.096 entregas por lote. La restauración corta el horizonte después de 32 entradas y registra por separado prefijo, guardado, restauración y resto.

```bash
bank=benchmarks/dynamic-universe/composite-i1-validation
baseline=055be3c740999f27552215221d4da5e00da22368
git worktree add --detach /tmp/corerpg-i1-reference "$baseline"
cmake -S "$bank" -B /tmp/corerpg-i1-bank -DCORE_SOURCE_DIR=/tmp/corerpg-i1-reference \
  -DCMAKE_BUILD_TYPE=Release -DAGENDA_BENCHMARK=ON
cmake -S "$bank" -B /tmp/corerpg-i2-bank -DCORE_SOURCE_DIR="$PWD" \
  -DCMAKE_BUILD_TYPE=Release -DAGENDA_BENCHMARK=ON -DAGENDA_LIFECYCLE=ON
cmake --build /tmp/corerpg-i1-bank --target agenda_lifecycle --parallel 2
cmake --build /tmp/corerpg-i2-bank --target agenda_lifecycle --parallel 2
python3 -B "$bank/run_lifecycle.py" /tmp/corerpg-i1-bank/agenda_lifecycle \
  /tmp/corerpg-i2-bank/agenda_lifecycle /tmp/corerpg-i2-results --cpu 0
```

Para repetir el diferencial de los casos históricos con el banco existente, use ambas bibliotecas Release ya compiladas y el GoogleTest de la suite local.

```bash
work=/tmp/corerpg-i2-differential
mkdir -p "$work/base/build" "$work/anchor/build"
ln -s /tmp/corerpg-i1-reference "$work/base/source"
ln -s "$PWD" "$work/anchor/source"
ln -s /tmp/corerpg-i1-bank/core "$work/base/build/core"
ln -s /tmp/corerpg-i2-bank/core "$work/anchor/build/core"
git -C /tmp/corerpg-i1-reference rev-parse HEAD > "$work/base/revision"
git rev-parse HEAD > "$work/anchor/revision"
PYTHONPATH="$bank" python3 -B -c 'from pathlib import Path; import differential; differential.REPO = Path("/tmp/corerpg-i1-reference"); differential.main()' \
  "$work" build/dev "$work/results"
```

La serie principal y el control en CPU 2 se midieron en el SHA funcional. Para repetir el control, ejecute el mismo banco con `--cpu 2 --scale 30000 --profile indexed --scenario ordinary --scenario restore`. Las series anteriores se reprodujeron con el motor `c6f291e54f5885d96561166f213c51da285126e5` y la instrumentación de tiempo de CPU de hilo. En cada escala se repitieron `simultaneous` y `partial`. En 30.000 se añadieron `ordinary` y `restore`.

## Propuesta G2

Los controles P07–P12 pasan en las pruebas ejecutadas. Se propone aceptar G2 funcional en alcance Core sobre el head publicado y las evidencias reproducibles. La reparación de un mundo mediante restauración puede retroceder su cursor a la captura elegida. El despachador y cualquier receptor durable mantienen la idempotencia usando la identidad de entrega de esa captura. Un perfil con barrido completo conserva el coste dependiente de sus anclas. Dirección Técnica decide la aceptación, la fusión y la autorización del siguiente incremento.
