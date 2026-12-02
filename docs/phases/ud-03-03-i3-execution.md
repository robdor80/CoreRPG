# UD-03.03-I3 — Informe de ejecución

## Puerta de entrada

- I2 posfusión `6853bb1ee2452a0b925821d73ba3514819d1b9e5`, seis trabajos aprobados. [CI 46930316153](https://github.com/robdor80/CoreRPG/actions/runs/46930316153)
- PR documental #47, candidato exacto `8e31b45aaa86ec9c7c33ef784d50bb07211a3b53`, dos Markdown, seis trabajos aprobados y sin conflictos. Se marcó lista para revisión para poder fusionarla. [PR #47](https://github.com/robdor80/CoreRPG/pull/47) · [CI 46930597187](https://github.com/robdor80/CoreRPG/actions/runs/46930597187)
- Base de I3 `e76f09c12fccab8be6b91ea0699668db470fd855`, seis trabajos aprobados posfusión documental. [CI 46931918656](https://github.com/robdor80/CoreRPG/actions/runs/46931918656)

## Implementación y aceptación

| Criterio | Evidencia |
| --- | --- |
| P05–P07 | Reintento por bytes completos y receta, saldo agotado y grupo fallecido, traslado y muerte, lote mixto, conflicto, revisión obsoleta y orden canónico. La composición genera los mismos orígenes y referencias por clave con visitas inversas. Identidad numérica reproducible con el mismo orden. |
| P08 | El consumo nuevo exige grupo activo y enrolado y participación explícita si el grupo ya existe. Cobertura de clave, ID legacy, permisos cross-pack, orden grupo/miembro, grupo fuera de ámbito y autoridad de reintento/conflicto. |
| P09 | Se compara el archivo completo en rechazo, incluido RNG y revisión. Inyección en cada asignación durante bootstrap con declaración, consumo en mundo activo y restore. Desbordamiento tardío en la relación final y rechazo del validador después de preparar el consumo. El recibo usa almacenamiento fijo. |
| P10 | Presupuestos exacto y ±1 del envelope, reserva RNG, límites de tablas poblacionales y 64 efectos/32 candidatos. Regresión de mutación ordinaria y contabilidad tipada histórica. |
| P11 | El golden prueba `50 = 2 + 48`. Casos de total cero, uno y UINT64_MAX, último latente, rechazo de consumo insuficiente, grupos encadenados y miembros legacy. Conservación de la procedencia después de restore, muerte y traslado. |
| P12 | 120 personas, 30 hogares, 3 organizaciones, 10 centros de empleo y una infraestructura que declara la reserva. Pruebas de elegibilidad, asignación única, ocupación/capacidad por prefijo y conservación del stock inicial. |
| P13 | Seis vectores y dos CRC de I3 reproducidos con Python stdlib y comparados byte por byte con Core. Procesos separados para I2, reservas y composición. Falsificaciones de saldo, membresía, flags y sección con CRC recalculado, además de las regresiones v1 y downgrade. |
| P14–P16 | Regresiones History y formatos históricos. Inspector comprueba procedencia y límites de trabajo. Las dos lecturas poblacionales de ValidationView exigen ámbito. Guardias legacy de declaración y materialización y activación exclusiva mediante los puntos de entrada autorizados. |
| P17 | Validación de todas las unidades antes de comenzar. Ciclos, claves duplicadas, dependencias ausentes y unidades sobredimensionadas rechazadas. Fallo tardío, prefijo íntegro, recuperación en proceso nuevo y reintento hasta obtener los bytes de una ejecución completa. |

Release local con GCC 14.2.0, **486/486** en Core-only y **607/607** con ContentJson y el pack externo Nimroel fijado en CI. Se recorrieron 33 puntos de asignación durante el bootstrap con reservas, 28 durante el consumo y 42 durante el restore. La PR registra la matriz por SHA de MSVC y GCC, Core-only, ContentJson con pack externo y ASan/UBSan. Los contratos, pins y oráculos históricos se toman de la base autorizada. El SHA previo al informe `1e3bb042df60cfb7765506c2677add2bb6717709` contiene el mismo código de Core y fixture medido. Las pruebas adicionales comprueban cross-pack y canonicalidad de la sección.

## Composición

El fixture externo usa seed 42, derivación I1 por clave y propósito para aptitud, claves estables y un manifiesto I1. El orden de unidades se resuelve por dependencia con desempate por clave. Unidades de infraestructura, organizaciones y hogares preceden a las tandas que referencian sus resultados. Se validan hasta 192 nodos y 32 unidades, con lotes sujetos al límite de candidatos y efectos de Core. El plan puede reconstruirse desde los mismos inputs y verificar cada dependencia mediante el registro admitido.

El algoritmo de asignación usa greedy por orden estable y una búsqueda aumentante acotada por persona sin plaza. Cada búsqueda visita cada sitio a lo sumo una vez y examina a lo sumo `P` personas y `S` sitios por persona. Coste total `O(P²·S)` en el fixture, con grupos fijos de 120 personas y hasta 30 sitios. El oráculo independiente usa flujo máximo sobre siete vértices, agregando los grupos de elegibilidad equivalentes. En el caso base, greedy solo asigna 85 viviendas y 85 empleos. La reasignación alcanza ambos máximos del oráculo.

| Escenario | Vivienda asignada / física | Empleo asignado / físico | Sin vivienda | Sin empleo | Vacantes de vivienda / empleo |
| --- | ---: | ---: | ---: | ---: | ---: |
| Normal | 90 / 90 | 100 / 100 | 30 | 20 | 0 / 0 |
| Escasez y elegibilidad | 54 / 60 | 70 / 80 | 66 | 50 | 6 / 10 |

El plan asigna 100 unidades de bienes entre el almacén de infraestructura y los centros de empleo. En cada prefijo, stock presente más stock pendiente del plan suma 100. El stock está sujeto a límites de almacén y usa una regla de conservación del esquema para mutaciones ordinarias. Las altas admitidas deben coincidir con las claves, capacidades, atributos y referencias del plan fijo. La referencia de pertenencia se separa de la asignación laboral. La autoridad de admisión pertenece al actor de infraestructura y requiere el permiso del validador.

## Comparación Release en Cloud

Dos rondas de 30 muestras por escenario y una iteración de calentamiento por ronda. Orden I2/I3 invertido en la segunda ronda. El mismo harness y CPU lógico se usaron en ambas revisiones, GCC 14.2.0, Linux x86-64, Xeon Platinum 8573C, `-O3 -DNDEBUG`. Cada muestra mide un lote de 32 altas al tamaño indicado, un rechazo tardío del mismo lote, su reintento exacto y la carga del estado de partida. La variante de reservas individualiza también las entidades del estado de partida. El pico RSS abarca preparación, operaciones y restore de cada proceso. Bytes se refiere al envelope después de aceptar el lote, o al fixture completo para composición. [Muestras y resumen](../../benchmarks/procedural-admission/evidence/)

Cada celda de tiempo contiene p50 / p95 / p99 en ms.

| Escenario | Plan | Altas | Rechazo | Reintento | Restore | RSS máx. KiB | Bytes |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| I2 1.000 | — | 0,307 / 0,432 / 0,696 | 0,331 / 0,441 / 0,562 | 0,022 / 0,025 / 0,025 | 2,959 / 3,512 / 4,232 | 12.800 | 169.985 |
| I3 1.000 | — | 0,301 / 0,422 / 0,506 | 0,345 / 0,465 / 0,808 | 0,023 / 0,027 / 0,139 | 3,122 / 4,017 / 4,228 | 12.800 | 169.985 |
| I2 10.000 | — | 3,905 / 4,594 / 5,622 | 4,048 / 4,477 / 5,367 | 0,028 / 0,069 / 0,382 | 32,235 / 34,530 / 44,631 | 18.224 | 1.645.985 |
| I3 10.000 | — | 3,802 / 4,396 / 9,686 | 3,871 / 4,425 / 9,799 | 0,028 / 0,061 / 0,115 | 32,008 / 33,944 / 36,972 | 18.300 | 1.645.985 |
| I3 reservas 1.000 | — | 0,333 / 0,453 / 0,673 | 0,377 / 0,473 / 0,501 | 0,031 / 0,082 / 0,103 | 4,122 / 4,748 / 5,203 | 12.800 | 232.848 |
| I3 reservas 10.000 | — | 4,036 / 4,344 / 4,512 | 4,124 / 4,390 / 4,785 | 0,037 / 0,041 / 0,080 | 43,836 / 46,410 / 55,131 | 21.800 | 2.257.848 |
| I3 plan normal | 0,404 / 0,556 / 0,675 | 1,248 / 1,551 / 1,961 | — | 0,630 / 0,810 / 0,993 | 1,892 / 2,223 / 2,433 | 12.800 | 93.601 |
| I3 plan escaso | 0,477 / 0,596 / 0,900 | 1,056 / 1,358 / 2,126 | — | 0,535 / 0,742 / 0,903 | 1,598 / 1,969 / 3,580 | 12.800 | 79.561 |

A 10.000, la mediana de altas ordinarias bajó un 2,7 % y el p95 un 4,3 %. El p99 subió de 5,622 a 9,686 ms en altas y de 5,367 a 9,799 ms en rechazo, con los máximos de I3 en la segunda ronda. La variante de reservas añadió 611.863 bytes y elevó el p95 de restore de 33,944 a 46,410 ms. Estas mediciones cubren admisión en Cloud. La certificación C07 de lotes de avance, MSI y P20 pertenece a la puerta de I4.

## Reproducción

Configure ambos árboles con `-DBUILD_TESTING=ON -DCORERPG_BUILD_CONTENT_JSON=OFF -DCMAKE_BUILD_TYPE=Release`. Use un worktree I2 en el SHA de la puerta de entrada y compile ambos. Desde I3 ejecute:

```sh
ctest --test-dir "$BUILD_I3" -C Release --output-on-failure
python3 benchmarks/procedural-admission/verify_golden.py "$BUILD_I3/tests/procedural-reserves-v5-process.bin"
python3 benchmarks/procedural-admission/run.py \
  --i2-tree "$TREE_I2" --i2-build "$BUILD_I2" --i3-build "$BUILD_I3" --output "$RESULTS"
```
