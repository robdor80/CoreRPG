# UD-03.04 I4 — Expediente para G4

Base autorizada `4849ad2315eb209dcc40e33caf0b490e089de32f`. Motor funcional `9c49a40fb4dfa9d63c6598cc06651c79e344c618`. La revisión definitiva y sus ejecuciones exactas figuran en la [PR #62 en borrador](https://github.com/robdor80/CoreRPG/pull/62). [Diseño y contrato](ud-03-04-i4-design.md) · [Plan P19–P24](ud-03-04-agenda-causality-plan.md)

## Matriz de entrega

| Control | Evidencia |
|---|---|
| P19 | Propuesta y aceptación independientes, programación, inicio, etapas, recuperación, relevo, cierre y vencimiento, todo en Timeline. Las reservas se identifican por su propio recibo y cada checkpoint se vincula a su generación. La prueba `RetryOfRejectedTypedEffectKeepsTheStageAndReservation` comprueba reintento I2 sin avanzar el cursor con una transacción rechazada. |
| P20 A/B | `TypedWorkInterruptionAndHandoffPreserveConsumedPieceAndContributions` prueba herramienta retenida, pieza consumida por una transferencia tipada, restauración antes y después, relevo y aportaciones trazables. `AbandonmentAndCompensationHaveSeparateReceipts` prueba cancelación después del consumo y devolución causal de una sola ejecución. |
| P20 C/D/F | `PracticeCoverageAndResourceCompetition` prueba crédito efectivamente confirmado, ventana de relevo de cobertura, indisponibilidad, revocación, competencia y vencimiento. El banco completa casos de liberación explícita, reutilización y 2.304 vencimientos en un mismo tick drenados por presupuesto. |
| P20 E | `MixedLegacyTickAndRecoveryRestoreTheSamePrefix` integra la magnitud de I3 desde tick 1 al interrumpir en tick 4 y cambiar la tasa de 4 a 2. Valor 16 en tick 6 y cruce en tick 9. |
| P21 | Migración v6 a v7 de copia, golden independiente, prueba de raíz vacía, rechazo de CRC/tag y replay de consistencia. Procesos `AgendaProcess.legacy-i4.write/read`. `CommitmentReservationKeepsPrefixOnAllocationFailure` inyecta fallos al reservar y cargar. Los goldens históricos se conservan. |
| P22 | Fixture F04/H09 neutral con un recibo histórico, RNG legado, control nuevo anterior al legado del mismo tick, cambio I3 posterior y suspensión con trabajo pendiente. La ejecución entera y la restaurada terminan con los mismos bytes. UD-04 conserva la adaptación mediante `ClockIntent` y `SessionOwner`. |
| P23 | 697/697 GCC Debug local con ContentJson y el pack externo fijado. Las dos ejecuciones exactas del motor pasan 6/6 configuraciones cada una. `TypedHistory.VersionGuardsRejectRehashedCheckpointAndSegment` verifica v5/v6 y v7, incluido objeto autenticado con CRC incorrecto para probar precedencia del rechazo. Las aserciones preservan el mundo, RNG, Timeline y el archivo activo. |
| P24 | Banco Core Release en Cloud con cargas v7 neutrales y tipadas, 32 lotes medidos por escenario principal y 64 unidades en las fases comparables. Los siete controles pareados reutilizan los bancos de I2/I3 y conservan sus digests. |

## Compatibilidad histórica

Se verificó el pack `0fdf16925ef6171acc6f4f65c13d134ffd043df3` de la suite actual. La sonda de compatibilidad además leyó los `schema1.hex` y `schema2.hex` F04 del árbol ratificado. La base y el candidato conservan los bytes CRPGTIME v1 y la agenda vacía. Ambos preservan los destinos si se intenta restaurar sin el catálogo F04. El fixture neutral P22 aporta la restauración completa en Core. El expediente nativo de seis campañas conserva su identidad de origen y su aceptación histórica. [Árbol HOST ratificado](https://github.com/robdor80/Videojuego_StarTrek/tree/9300809d4598d4d90adf3a87d4143dcaf099342f/desarrollo/integration/f04/tests/fixtures) · [Acta histórica HOST/Nimroel](ud-03-03-closure-pc.md)

El fixture histórico de Nimroel se tomó de `Tools/B04Certification/historical-fixture.zip` en el árbol ratificado. El slot y el SAVE v3 coinciden con los hashes del acta. La sonda recupera el SAVE con ContentJson y el catálogo fijado y compara su nueva captura contra la base y el original. La lectura nativa en otro proceso, el envoltorio y las pruebas de puente siguen acreditados en sus ejecuciones históricas exactas. El acceso Cloud a los ZIP de GitHub Actions falló en la descarga por el bloqueo del almacenamiento de origen. Se usaron los fixtures versionados por los consumidores. [Árbol Nimroel ratificado](https://github.com/robdor80/Videojuego_Nimroel/tree/410c7388fc73ec4145a207f23110d7df2c768b6e/Tools/B04Certification) · [Comparación Core](evidence/ud-03-04-i4/cloud/historical-candidate.txt)

## Banco Cloud

GCC 14.2 Release, semilla 3404, CPU lógica 2 y cuatro lotes de calentamiento. Las muestras conservan reloj, CPU, throughput, asignaciones y bytes solicitados, RSS y máximo incremental, archivo y pendientes. El guardado y la restauración miden el codec en memoria. El ensayo de procesos comprueba el traslado real del archivo. Los tiempos se expresan en milisegundos. [Resumen y datos crudos](evidence/ud-03-04-i4/cloud)

| Carga | Residentes | p50 / p95 / p99 | Guardar / restaurar p95 | Archivo MiB | Pico RSS incremental MiB |
|---|---:|---:|---:|---:|---:|
| Reservar capacidad independiente | 1.000 | 0,043 / 0,060 / 0,109 | 36,26 / 40,99 | 4,08 | 50,52 |
| Reservar capacidad independiente | 10.000 | 0,041 / 0,118 / 0,147 | 30,73 / 36,55 | 4,08 | 50,57 |
| Reservar capacidad independiente | 30.000 | 0,046 / 0,125 / 0,152 | 32,04 / 34,77 | 4,08 | 50,57 |
| Competir por capacidad compartida | 30.000 | 0,032 / 0,093 / 0,113 | 77,18 / 36,91 | 4,07 | 50,15 |
| Checkpoint tipado, índice | 1.000 | 0,240 / 0,311 / 0,325 | 26,23 / 29,36 | 3,04 | 36,74 |
| Checkpoint tipado, índice | 10.000 | 0,257 / 1,861 / 2,756 | 44,61 / 88,25 | 3,62 | 44,46 |
| Checkpoint tipado, índice | 30.000 | 0,251 / 0,632 / 1,292 | 99,08 / 141,85 | 4,92 | 63,72 |
| Checkpoint tipado, barrido | 10.000 | 52,071 / 83,181 / 96,751 | 44,87 / 61,83 | 3,62 | 41,57 |
| Checkpoint tipado, barrido | 30.000 | 150,627 / 169,262 / 176,149 | 83,45 / 110,95 | 4,92 | 56,04 |

A 10.000 residentes, las fases neutrales de interrupción, continuación, checkpoint, liberación y vencimiento registraron un máximo de 0,124 ms p95. En la fase de prefijo se ejecutaron 64 tareas de legado y quedaron 64 checkpoints del mismo tick para la llamada siguiente. El máximo de pendientes de los lotes de interrupción fue 2.560. Las series de capacidad compartida incluyen 32 éxitos y 32 rechazos por lote. Los 30.000 residentes tipados ejercitan entidades inscritas en el esquema y los validadores sintéticos. La carga estructural separada de 100.000 residentes conserva 10.001 recibos y un archivo de 960.537 bytes. El estrés separado de 100.000 recibos con 1.000 residentes guarda y restaura a 120,73 y 144,29 ms p95, con 9.600.304 bytes y 162,10 MiB de pico incremental. El millón de latentes se representa mediante una población agregada, con una sola entidad residente, cero materializaciones y un archivo de 344 bytes.

El índice cumple las referencias diagnósticas C07 aplicables del lote comparable a 10.000. El barrido excede 10/25 ms. El control v5 con barrido a 10.000 registró 80,23/92,35 ms p95/p99 en base y 86,58/87,58 ms en candidato. La mediana se mantuvo en 51,18/50,77 ms. El guardado y la carga se interpretan con el límite efectivo del codec. [Referencia C07](https://github.com/robdor80/Videojuego_StarTrek/blob/757f83c49018951a625502f2a60c9494a5385257/proyecto/docs/architecture/host/UD_02_CONTRATOS_UNIVERSO_DINAMICO_v1_2026-11-29.md)

| Control pareado | Base p95 / p99 | Candidato p95 / p99 |
|---|---:|---:|
| v5 indexado, avance 10k | 0,348 / 0,661 | 0,212 / 0,308 |
| v5 indexado, restauración 30k | 100,27 / 109,94 | 93,43 / 94,51 |
| v5 barrido, restauración 30k | 99,76 / 109,80 | 91,57 / 100,15 |
| v6, cruces ordinarios 10k | 0,009 / 0,009 | 0,009 / 0,075 |
| v6, restauración 10k | 37,42 / 48,42 | 35,09 / 36,87 |
| v6, restauración 30k | 112,42 / 113,30 | 108,81 / 120,32 |

El pico v6 de cruces y la variación de cola de restauración se conservan en los crudos. Los controles comparan I4 con la base ya corregida por A-I3-01. Su coste transitorio histórico se mantiene en el expediente de esa corrección. [Banco I1](ud-03-04-i1-report.md) · [Banco I2](ud-03-04-i2-report.md) · [Banco I3 y R-I3-01](ud-03-04-i3-report.md) · [Control A-I3-01](ud-03-04-i3-a-i3-01.md)

## Reproducción

La suite completa local usa `cmake --preset dev -DCORERPG_NIMROEL_SOURCE_DIR=/ruta/al/checkout-fijado`, `cmake --build --preset dev --parallel 2` y `ctest --preset dev`. Para regenerar el golden, ejecute `python3 tests/fixtures/generate_agenda_v7_golden.py` y compruebe el diff. [JUnit y registro local](evidence/ud-03-04-i4/cloud) · [CI funcional PR](https://github.com/robdor80/CoreRPG/actions/runs/48991857984) · [CI funcional push](https://github.com/robdor80/CoreRPG/actions/runs/48991852930)

Compile los bancos existentes sobre la base autorizada y el candidato con `-DCMAKE_BUILD_TYPE=Release -DAGENDA_BENCHMARK=ON -DAGENDA_LIFECYCLE=ON -DAGENDA_TEMPORAL=ON`, usando el proyecto `benchmarks/dynamic-universe/composite-i1-validation` y su opción `CORE_SOURCE_DIR`. Los targets son `agenda_lifecycle` y `agenda_temporal`. Compile el nuevo banco con `corerpg_commitment_benchmark` en Release o enlace `agenda_i4.cpp` con `g++ -O3 -DNDEBUG -std=c++20 -Iinclude -Itests` y la biblioteca Release del candidato.

```bash
python3 -B benchmarks/dynamic-universe/run_i4.py \
  /ruta/al/ejecutable-i4 /ruta/al/banco-base /ruta/al/banco-candidato \
  /ruta/salida --cpu 2 --functional-sha 9c49a40fb4dfa9d63c6598cc06651c79e344c618
```

Para repetir la sonda histórica, decodifique los dos hex delimitados antes y extraiga el SAVE de `treskal.nimv001` en el offset `12 + longitud LE de la cabecera JSON`. Compile `verify_i4_history.cpp` con ContentJson y la biblioteca Core de cada revisión. Ejecute ambos binarios con los dos archivos F04, el SAVE v3 y la raíz del pack Nimroel fijado. Compare las tres líneas de salida y sus hashes. [Fuentes de la sonda](../../benchmarks/dynamic-universe/verify_i4_history.cpp)

## Propuesta G4 y comprobaciones para G5

Se propone aceptar P19–P24 en alcance Core, sujeto a auditoría de Dirección Técnica sobre el candidato y sus datos. Los riesgos operativos son la contención decidida por políticas del pack, la declaración correcta de recursos requeridos y los costes de validar una captura extensa. El funcionamiento de un receptor durable depende de su deduplicación por campaña, evento y destinatario. El fixture F04/H09 valida UDA05 en alcance Core. La habilitación en consumidores y la compatibilidad nativa con un pin candidato corresponden a UD-04 y a sus autorizaciones.

Para G5 quedan la certificación física C07 de lotes, memoria, archivo y guardado/carga con E/S duradera, la repetición controlada del barrido I1/I2 a 10k y 30k, las colas de restauración v5, el seguimiento R-I3-01 de v6 a 30k y el coste transitorio A-I3-01. Deben mantenerse los perfiles indexado y de barrido, las identidades de campaña, los mismos lotes y los datos crudos. Los perfiles de población activa y complejidad cognitiva requieren sus propios escenarios de dominio. El cierre y la fusión quedan a cargo de Dirección Técnica.
