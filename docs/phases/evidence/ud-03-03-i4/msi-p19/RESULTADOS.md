# P19 · Rendimiento Release en el MSI

**FAIL del umbral p95 en perfiles tipados de 10.000 entidades.** Candidato `3d5c676672f46906f547f454eb858a934f0dd7e3`, árbol `edbc98bd7cac3dac265a1562bfa25709e0aa4d1d`.

MSI Raider GE78 HX 14VGG, Intel Core i9-14900HX, Windows x64 10.0.26200, Visual Studio 18 2026, MSVC 19.51.36256, Release, plan Equilibrado `381b4222-f694-41f0-9685-ff5bb260df2e`. Cuatro worktrees limpios. Se ejecutaron los bancos secuencialmente y se compiló fuera de los intervalos medidos. Se reutilizaron los bancos versionados, sin cambiar cargas ni umbrales.

## Admisión a 10.000 entidades

| Banco | Ronda | Alta p95 / p99 (ms) | Rechazo tardío p95 / p99 (ms) | Archivo (bytes) |
| --- | ---: | ---: | ---: | ---: |
| Microbanco ordinario I4 | 1 | 5,865 / 7,920 | 5,870 / 7,724 | 1.645.985 |
| Microbanco ordinario I4 | 2 | 3,735 / 5,611 | 4,518 / 7,343 | 1.645.985 |
| Microbanco de reserva I4 | 1 | 6,084 / 8,672 | 6,288 / 10,817 | 2.257.848 |
| Microbanco de reserva I4 | 2 | 5,630 / 8,744 | 5,471 / 5,974 | 2.257.848 |
| Perfil tipado activo I4 | 1 | 12,219 / 13,806 | 11,765 / 12,764 | 4.900.580 |
| Perfil tipado activo I4 | 2 | 10,885 / 13,506 | 10,992 / 14,459 | 4.900.580 |
| Perfil tipado de reserva I4 | 1 | 12,712 / 15,526 | 12,493 / 16,722 | 5.382.625 |
| Perfil tipado de reserva I4 | 2 | 12,099 / 14,711 | 11,712 / 13,707 | 5.382.625 |

Dos rondas inversas, un calentamiento por proceso y 200 observaciones por caso y ronda a 10.000. El perfil tipado parte de 8.999 personas, 501 infraestructuras y 500 organizaciones. En las variantes procedurales termina con 32 altas de dos efectos, con verificación de identidad, atomicidad y guardabilidad. La transacción de 64 ediciones de formación se mide aparte. El control sin registro conserva 1.338.731 bytes. También se ensayaron ambas escalas, planificación normal y escasa y los tres perfiles de composición. [Resumen íntegro](admission-summary.json) · [Muestras crudas](admission-samples.csv)

El incumplimiento no depende de una sola muestra extrema. En las dos rondas, cada bloque cronológico de 50 muestras del perfil activo o de reserva supera 10 ms en p95, tanto en alta como en rechazo. Por cada serie de 200, hubo entre 21 y 74 observaciones superiores a 10 ms. La CPU de hilo de Windows mostró escalones de 15,625 ms y ceros, por lo que la medición no atribuye la diferencia a CPU, espera o planificación. Las cargas del microbanco y de los perfiles tipados tienen semánticas distintas.

El p99 más alto de admisión o rechazo fue 16,722 ms, dentro de 25 ms. El microbanco de reserva registró un máximo aislado de 35,435 ms. El mayor incremento de working set al preparar el perfil fue 20,71 MiB y el mayor pico menos baseline, que incluye los oráculos, fue 65,84 MiB. El mayor archivo fue de 5.382.625 bytes. Los máximos de guardado con flush y lectura con restore fueron 463,682 y 260,422 ms. El peor restore independiente fue 127,933 ms. Las huellas de los checkpoints se conservaron al reabrirlos. [Evaluación de límites](assessment.json)

El reintento ordinario a 10.000 del microbanco registró un p99 I2→I4 de 56,8→84,4 µs y 47,8→78,0 µs en las dos rondas. Es una señal de cola repetida que queda separada del incumplimiento p95 de los perfiles tipados.

## Comparaciones históricas y límites

La referencia .01 `76a7b7b485616d8c4994f384a90f123bf333591d` conserva su manifiesto versionado (SHA-256 `79e9359f79f8076781ca271962b54eff7eef266a14090f68a3deb437bf9d94f2`). La comparación nueva del banco reutilizable usa la base .02 `5b8d100dc188ab8a2aa8e248997d666cfe22aff9`. El banco de efectos compuestos coteja I3 fusionada `fba46cbb515920fb6200b6384ebad5c7c57a1e42` e I4. Su mundo parte de 1.001 o 10.001 entidades, con 1.000 o 10.000 inscritas en el perfil (incluidos actor y entidad de política) y una fuera del perfil. Registra 64 efectos por transacción.

El banco reutilizable completó sus cinco escenarios en ambos órdenes, con dos repeticiones por escenario y orden. Los checkpoints, estados finales y trazas coincidieron en las dos comparaciones. Se registraron dos señales para auditoría. En el escritor de 100.000 residentes, la mediana del p99 lógico de la consulta de estructura pasó de 2,962 a 4,020 µs en el primer orden y de 2,846 a 5,962 µs en el inverso. En el escritor de 1.000.000 latentes, el working set incremental pasó de 100 a 112 KiB antes de guardar y de 116 a 132 KiB en la captura. La evaluación enumera las señales detectadas y conserva las magnitudes absolutas en los informes.

[Comparación base→I4](dynamic/compare-1.json) · [Comparación I4→base](dynamic/compare-2.json)
El banco compuesto completó 16 casos por revisión, con dos repeticiones de 30 muestras tras cinco calentamientos por caso. El ejecutor existente agrupó las repeticiones por revisión en orden I3→I4. Los 16 pares conservaron las huellas de los snapshots. A 10.000 inscritos, el p95 I4 de aplicación estuvo entre 2,147 y 2,894 ms. El p95 de guardado de transferencias pasó de 12,508 a 20,289 ms y de 12,033 a 15,918 ms. El p99 pasó de 12,610 a 34,801 ms y de 12,295 a 28,695 ms. El p95 de restore después del rechazo tardío pasó de 31,446 a 36,677 ms y de 28,567 a 36,253 ms. El guardado incluye I/O y flush. El protocolo registra estas señales repetidas para auditoría y no aísla su causa.

[Banco compuesto I3](composite/i3/summary.json) · [Banco compuesto I4](composite/i4/summary.json)
C07 queda pendiente de su propio lote de avance autónomo y su evidencia independiente. Las altas procedurales, los efectos compuestos y los avances explícitos son operaciones distintas. El alcance es Windows x64 headless.
