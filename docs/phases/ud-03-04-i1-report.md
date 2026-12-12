# UD-03.04-I1 — Expediente de verificación Cloud

## Identidad y alcance

- Base de `origin/main` comprobada `93b1f10e5e2c4bae38fe4516e39aa3ca358eea9f`. [CI de base](https://github.com/robdor80/CoreRPG/actions/runs/47309731309).
- Candidato funcional medido `a5f5e8aae6dfebcaeb300d830303de076af345b1`. [PR 53 en Draft](https://github.com/robdor80/CoreRPG/pull/53).
- [Contrato D01–D10 y P01–P06](ud-03-04-i0-architecture-and-i1-contract.md), [UD-02](https://github.com/robdor80/Videojuego_StarTrek/blob/757f83c49018951a625502f2a60c9494a5385257/proyecto/docs/architecture/host/UD_02_CONTRATOS_UNIVERSO_DINAMICO_v1_2026-11-29.md) y [especificación wire CRPGTIME v4](ud-03-04-i1-crpgtime-v4.md).

I1 cubre la parte de UDA04 correspondiente a orden, prefijos, causas y restauración en Core. UDA05 se comprueba en conservación del comportamiento histórico de Core, agenda vacía y frontera que respeta trabajo pendiente. Las pruebas de cancelación, revocación y transición productiva pertenecen a los incrementos planificados. La API publicable y el almacenamiento físico quedan a cargo del HOST en sus próximas puertas.

## Controles de aceptación

| Control | Evidencia | Resultado Cloud |
|---|---|---|
| P01 | Pruebas y goldens históricos. Oráculo ordenado por tick e ID con semilla fija, 4.096 entradas y tiradas comparadas una por una. Prioridades distintas en un empate tipado. | PASS |
| P02 | Dos requisitos de éxito, `no_change`, asociación a rechazo, bloqueo causal y ausencia de RNG del sucesor bloqueado. Futuro, autorreferencia, duplicado, orden inválido, retry y conflicto. Validación de bytes sin mutación. | PASS |
| P03 | 4.096, 4.097 y 10.000 terminales. Causa antigua y retry después de consolidar y restaurar. Estrés de 100.000 terminales en un caso separado. | PASS |
| P04 | Presupuestos 1, 7, 64 e irregulares. Horizonte dividido y completo, ronda interrumpida en un empate, comparación byte a byte de estado, recibos y RNG, cero presupuesto, retroceso y tick máximo. | PASS |
| P05 | `ActionEngine` con RNG y transferencia real de dos participantes por `CompositeTransaction`, con readset y revalidación de autoridad. Rechazo de revisión obsoleta, autoridad inválida y readset incompleto. Fallos antes y después de preparar el recibo, recuperación, prefijo y rechazo de reentrada. Límites de pendientes, causas, recibos, bytes conjuntos y guardabilidad de edición/admisión. | PASS |
| P06 | Goldens históricos, golden independiente v4, escritura y lectura en procesos distintos con estado legacy y tipado, migración explícita de copia, truncados exhaustivos del golden, CRC, versión futura, recuentos, etiquetas y causas alteradas, perfil incompatible, recuperación atómica y History v1. | PASS |

La suite completa local terminó con 639 PASS. Los ensayos Cloud inyectaron 4 fallos en alta, 7 en migración, 4 en avance tipado y 12 en restauración tipada, además del fallo de RNG sobre un prefijo confirmado. La prueba de escala de P03 ocupó 397.559, 397.656, 970.247 y 9.700.247 bytes respectivamente para 4.096, 4.097, 10.000 y 100.000 terminales.

El estado PASS de los controles corresponde a las pruebas ejecutadas. El dictamen de dirección y G1 siguen sujetos a auditoría. La evidencia de C07 se limita al coste observado en Cloud.

## Cloud y GitHub Actions

Los archivos originales de pruebas y rendimiento se conservan en [evidence/ud-03-04-i1/cloud](evidence/ud-03-04-i1/cloud). El [manifiesto SHA-256](evidence/ud-03-04-i1/cloud/SHA256SUMS) permite comprobar su integridad.

La primera ejecución reutilizó un directorio con objetos compilados bajo dos disposiciones C++ de `WorldState` (256 y 264 bytes según DWARF). Provocó 11 fallos al desmontar fixtures del pack externo. La traza y el resultado original se conservan. Se reconstruyó desde un checkout fijo y se repitió la suite completa con el pack externo fijado en `0fdf16925ef6171acc6f4f65c13d134ffd043df3`. El tamaño C++ requiere recompilar los objetos dependientes. La ABI C de consumidores conserva sus fuentes y contratos.

El SHA funcional completó 12/12 jobs entre [PR](https://github.com/robdor80/CoreRPG/actions/runs/47435480061) y [push](https://github.com/robdor80/CoreRPG/actions/runs/47435468141). La ejecución de PR registró:

| Configuración | Pruebas |
|---|---:|
| Linux GCC con ContentJson y pack externo | 639 PASS |
| Windows MSVC con ContentJson y pack externo | 638 PASS, 1 SKIP histórico de permiso de lectura |
| Core-only Release Linux GCC | 518 PASS |
| Core-only Release Windows MSVC | 518 PASS |
| Core-only Linux GCC ASan+UBSan | 518 PASS |
| ContentJson Linux GCC y pack externo ASan+UBSan | 12 PASS |

En el [run intermedio de Windows MSVC](https://github.com/robdor80/CoreRPG/actions/runs/47435438790/job/145399284926), la propia prueba de inyección recibió una excepción al asignar el resultado devuelto bajo el inyector. El candidato inicializa directamente el resultado de la llamada, para que sólo queden bajo inyección las asignaciones de la migración. La prueba pasa en el SHA funcional. El directorio de evidencia conserva extractos de los logs y la descripción de la PR enlaza la matriz del HEAD de entrega.

## Rendimiento

Medición headless Release en Codex Cloud. Las cifras de guardado y carga incluyen captura, codec, validación e instalación en memoria, según la operación. Las pruebas entre procesos ejercitan la lectura y escritura de archivos. La medición de Core no incluye flush durable o publicación de slots HOST.

El banco usa semilla RNG 3401, lotes de 64 entradas, cuatro lotes de calentamiento y al menos 32 muestras completas por operación. p50, p95 y p99 se calculan por rango más próximo superior. Validación, guardado y restauración tienen 32 muestras tras el calentamiento. Las muestras incompletas se preservan en los CSV y quedan fuera de percentiles por lote. `legacy` y `agenda` comparten la ruta de tirada; la primera usa un padre y la segunda dos causas. `backlog` comienza el avance con 65.536 trabajos empatados. `stress` retiene 100.000 terminales con un máximo de 64 trabajos pendientes por lote. `typed` usa 1.000 o 10.000 entidades inscritas y transferencias alternadas entre dos participantes.

Los comandos siguientes reproducen la compilación y el banco en un checkout de CoreRPG.

```sh
cmake -S . -B build/i1-release -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DCORERPG_BUILD_CONTENT_JSON=OFF
cmake --build build/i1-release --target corerpg_agenda_benchmark
build/i1-release/tests/corerpg_agenda_benchmark legacy 4096 1000
build/i1-release/tests/corerpg_agenda_benchmark extended 4096 1000
build/i1-release/tests/corerpg_agenda_benchmark extended 4097 1000
build/i1-release/tests/corerpg_agenda_benchmark extended 10000 10000
build/i1-release/tests/corerpg_agenda_benchmark typed 2304 1000
build/i1-release/tests/corerpg_agenda_benchmark typed 2304 10000
build/i1-release/tests/corerpg_agenda_benchmark typed-direct 2304 1000
build/i1-release/tests/corerpg_agenda_benchmark typed-direct 2304 10000
build/i1-release/tests/corerpg_agenda_benchmark backlog 65536 10000
build/i1-release/tests/corerpg_agenda_benchmark extended 100000 10000
```

[Percentiles, throughput, bytes y memoria](evidence/ud-03-04-i1/cloud/benchmark-summary.md). El RSS es del proceso de Core y su pico incluye buffers de codec, candidatos temporales y trabajo de validación.

## Resultado de escala y limitaciones

- Con 10.000 terminales legacy en modo extendido, el avance de 64 entradas midió 0,0091 ms p95 y 0,0107 ms p99. La validación midió 0,8182 ms p95, la captura y el guardado 8,5992 ms p95 y la carga 7,0059 ms p95.
- En estrés, 100.000 terminales con dos causas ocuparon 10.600.236 bytes serializados. El registro terminal aumentó el RSS en 36.432 KiB sobre el proceso listo. El pico incremental del proceso durante el banco completo fue 146.000 KiB. La cola de 65.536 trabajos empatados ejecutó lotes de 64 con 0,0259 ms p95.
- La ruta tipada a 10.000 inscritos midió 238,4391 ms p95 y 283,8982 ms p99 por lote. Una réplica midió 214,2079 ms p95 y 224,6004 ms p99. Como control, las mismas 64 transferencias sobre el mismo estado, invocando directamente `TypedState::apply` desde el driver `typed-direct`, dieron 244,1764 ms p95 y 272,2020 ms p99. Con 1.000 inscritos, la agenda y el control directo dieron 16,1761 y 16,6455 ms p95, respectivamente.
- El control directo sitúa el cuello de botella en la transacción tipada existente. Por cada trabajo, su staging copia el estado tipado y el mundo candidato. La guarda vuelve a contabilizar el estado tipado completo. I1 añade un recibo preasignado y no cambia ese staging. Los datos se elevan a dirección técnica porque la ruta tipada excede las referencias C07 de 10 ms p95 y 25 ms p99 en este entorno. Se mantienen los requisitos de validación, guardabilidad y atomicidad.
- El ledger crece con cada hecho y el límite de bytes puede dejar una nueva alta rechazada. Una operación pendiente que excede la capacidad de mundo o streams devuelve un fallo transitorio conservando la frontera. El operador necesita liberar capacidad aplicable antes de volver a ejecutar esa operación.
- El escenario legacy mide identidades y acciones de prueba. El escenario tipado mide transferencias sobre un estado neutro. El objetivo de producto de aproximadamente 30.000 NPC y la certificación física quedan fuera del dictamen de este incremento.

**Dictamen provisional.** P01–P06 pasan en alcance funcional Core. El rendimiento tipado a escala queda elevado a dirección técnica. La auditoría y decisión de G1 siguen abiertas en la PR Draft.
