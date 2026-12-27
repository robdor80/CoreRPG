# UD-03.06 I7-C REV-04 · Subsanación focal P42

| Identidad | Valor |
|---|---|
| BASE `main` | `10bd5018fddcff0311e31c37b7acac0ea463f750` |
| HEAD inicial `ud-03-06-i7` | `b74985b9ca25807f0732741addd3ffa345fc80f2` |
| Motor previamente ratificado | `cc5ccdbd264b6e840d5e3d2a980e52f1bf5d5fa3` |
| SHA funcional REV-04 | `a7c8d5ce59f567ec6aa70f7795a82d943b9b94e5` |
| HEAD documental y CI de la entrega | Registrados con SHA completo en el comentario de publicación de la [PR #84](https://github.com/robdor80/CoreRPG/pull/84). |

[Acta de Control Maestro](https://github.com/robdor80/CoreRPG/pull/84#issuecomment-8124757966) · [Autorización](https://github.com/robdor80/CoreRPG/pull/84#issuecomment-8124826662) · [Contrato, §§6–7](../../../phases/ud-03-06-i7-contrato.md) · [Expediente G7](../../../phases/ud-03-06-i7-g7.md) · [REV-02](../i7-c-rev02/README.md) · [REV-03](../i7-c-rev03/README.md)

## Propuesta de dictamen

| Hallazgo | Dictamen propuesto | Evidencia focal |
|---|---|---|
| H01 P1 | PASS | Peor pico de 253,36 MiB a 10.000 NPC. Margen de 2.708 KiB sobre el límite de 262.144 KiB. |
| H02 P1 | PASS | 10/10 y 100/100. Los veinte casos sociales incluyen diez acuerdos y diez negativas con recibos, dos reaperturas y continuaciones equivalentes. |
| R03 P2 | PASS | 19/19 pruebas del verificador, incluidas infracciones aisladas y simultáneas. Aceptación focal y recolección de evidencias tienen estados independientes. |

### H01 · Pico y memoria residente

La sonda de REV-03 registró 274,05 MiB. Dos reproducciones del HEAD inicial dan 273,80 y 273,91 MiB, con los mismos registros de simulación y filas lógicas de REV-03. El comparador principal es la reproducción en serie. La sonda histórica de REV-02 (251,14 MiB) presenta una frontera y secuencia de activación distintas. El aumento frente a REV-02 incluye el efecto del estado previo de TIME18 y del asignador, además del fixture ampliado.

| Serie | NPC | RSS inicial KiB | Pico del proceso KiB | Incremento KiB | MiB | Tiempo medido s |
|---|---:|---:|---:|---:|---:|---:|
| REV-03 reproducida, en serie | 10.000 | 2.048 | 282.536 | 280.488 | 273,914 | 24,96 |
| Final 1 | 10.000 | 2.016 | 261.452 | 259.436 | 253,355 | 23,91 |
| Final 2 | 10.000 | 2.208 | 261.400 | 259.192 | 253,117 | 24,59 |
| Final 3 | 10.000 | 2.096 | 261.520 | 259.424 | 253,344 | 23,53 |
| Contraste | 1.000 | 2.096 | 71.492 | 69.396 | 67,770 | 5,90 |

Semilla 3505, Release Core-only y procesos independientes. El tiempo es la suma de las fases medidas. El verificador usa el mayor entre el pico informado y el RSS actual de cada muestra y resta el RSS inicial. C07 incremental aplica a 10.000 NPC. Las series exploratorias y diagnosticadas se publican junto al contraste ordinario con sus métricas de CPU y sus límites de comparabilidad. [Todas las sondas](summary.csv) · [Fases](phases.csv) · [Trazas instrumentadas](trace.csv)

| Fase | RSS final antes / después, KiB | Bytes solicitados antes / después |
|---|---:|---:|
| Activación TIME18 | 221.936 / 213.608 | 623.247.175 / 592.735.866 |
| Admisión ampliada | 221.936 / 213.608 | 84.442.032 / 84.452.432 |
| Activación TIME19 | 250.872 / 231.296 | 715.932.906 / 642.274.140 |
| Guardado durable TIME19 | 250.888 / 231.312 | 38.249.098 / 7.096.984 |
| Primera reapertura | 250.888 / 231.312 | 304.585.314 / 304.733.454 |
| Captura retenida | 250.888 / 233.228 | 20.712.121 / 20.715.461 |
| Segunda reapertura | 250.888 / 244.608 | 304.585.314 / 304.733.454 |
| Igualdad copia/activo | 264.480 / 244.608 | 38.249.098 / 7.096.984 |
| Restauración truncada | 264.680 / 244.808 | 7.759 / 7.759 |
| Verificación de rollback | 264.680 / 244.808 | 7.096.584 / 7.096.984 |

La activación de TIME19 concentraba el pico. En el diagnóstico inicial la copia canónica transitoria elevó la memoria viva C++ de 205.072.112 a 236.226.272 B. Al liberar la raíz de migración, la memoria viva bajó de 236.582.592 a 149.857.128 B, con RSS estable en 281.388 KiB y 130.406.992 B de arena libre al terminar la liberación. La memoria privada medida por `smaps_rollup` era 279.752 KiB en ese punto, frente a 248.804 KiB alrededor de la liberación en el diagnóstico final. La reconstrucción incluye lectura y diarios, recibos, actividades, bloque tipado e índices de organización. En la primera reconstrucción TIME19 del inicial los diarios tenían 15.105.600 B usados y 16.742.400 B reservados. El prefijo canónico temporal ocupaba 11.653.878 B. La comparación de dos imágenes elevaba la memoria viva en 31.152.520 B con ambas raíces y la captura todavía retenidas.

El motor reutiliza un búfer local para comprobar íntegramente el original, calcular la identidad del prefijo y codificar la migración. El banco reutiliza capacidad de serialización en los enlaces históricos y el guardado. La comparación exacta usa un bloque de 16 KiB y compara ambas serializaciones completas, en sucesión, con el mismo archivo durable. Comprueba longitud, cada byte y EOF. Conserva la captura y la coexistencia de raíces, dos reaperturas, el contexto completo, el truncado y el rollback. El tráfico solicitado total de la sonda principal bajó de 5.980.008.535 a 5.753.277.235 B. Los máximos de archivo y D05 fueron 31.157.182 B de archivo, 28.593.262 B tipados, 14.580.842 B de agenda, 5.018 B de orígenes y 96.020.068 B de raíz técnica.

La prueba exploratoria con solo el cambio de admisión social también alteró la distribución del asignador. Sus 255,15 MiB y las pruebas intermedias de 255,48 y 255,58 MiB muestran márgenes inferiores a 1 MiB. La comparación por tramos eliminó un marco simultáneo y alejó el RSS actual de comparación y rollback del límite. Estos contrastes no aíslan variaciones de RSS entre binarios como efectos aditivos. El diagnóstico incorpora muestreo `mallinfo2`, `smaps_rollup`, memoria viva por asignaciones C++ y tráfico acumulado, con sus propias perturbaciones. Sus marcas `trace_begin` y `trace_end` registran 8.112 B solicitados y el mismo RSS en cada ejecución instrumentada. La memoria privada de las series ordinarias queda SKIP. El juicio C07 emplea las sondas ordinarias y el método anterior.

### H02 · Admisión y desenlaces

Cada pareja genera dos proyectos I6 dirigidos. En el fixture inicial las cuarenta aperturas coincidían en el ámbito 91, con un límite legítimo de dieciséis aperturas concurrentes por ámbito. El tick 1.000.006 admitía las primeras dieciséis y rechazaba veinticuatro, correspondientes a los casos 8 y 9 de los grupos 4 a 9. El registro antiguo incluía IDs de apertura rechazados entre los IDs de proyecto, lo que podía dar la impresión de que ya existía una propuesta pendiente. La traza inicial acredita el rechazo antes de la planificación y la ausencia de propuestas para esas doce parejas.

Se acotó la distribución del fixture a los ámbitos 91, 94 y 95 con cargas de 16, 16 y 8. Ambos estímulos apuntan a su ámbito y conservan la regla y su límite. No se modifican las decisiones del motor. El contraste verifica admisión dirigida, dos propuestas por pareja, oferta y decisiones individuales, incluida la negativa con su recibo. Se conservan las dos clases de desenlace, diez acuerdos y diez negativas, con 80/80 casos de las demás clases y espera máxima verificada de 37 ticks. [Trayectoria individual antes y después](social.csv) · [100 casos](probe/10000-outcomes.csv) · [10 casos](probe/1000-outcomes.csv)

Las particiones de 64, 1, 7 y la secuencia 3/17/1/64/7/29 parten del mismo estado, tras las dos restauraciones de la sonda. Se comprueba igualdad byte a byte en la frontera de ofertas y en el cierre, y una reapertura adicional en la frontera de ofertas para las tres particiones comparadas con 64. Los presupuestos se contrastan por llamada. Son idénticos los 632 cargos de decisión, 6.106 efectos, 3.759 eventos y los recibos finales de las cuatro particiones. [Registros de partición](partitions/part.log) · [CSV de particiones](partitions.csv)

El recálculo inicial dio 7.637 frente a 7.638 **acciones** al descontar toda parada con estado `effect_limit` y efectos residuales. La sonda diagnóstica marca solo la rama de `Campaign::advance` que llama a `receive`, incrementa `processed` y recibe `effect_limit` con cero efectos aplicados. El registro instrumentado coincide línea por línea con el ordinario al quitar las marcas diagnósticas. En la partición irregular, la llamada 150 del tick 1.000.014 alcanzó 62 de 64 efectos y salió por presupuesto fuera de esa rama de recepción. De las 12 paradas residuales, solo 11 cargaron el reintento de recepción. Se descuentan 23 de 7.661 acciones en lote 64 y 11 de 7.649 en la secuencia irregular. En lotes 1 y 7 no hay reintentos de recepción y ya se registraban 7.638 acciones. El informe exige 7.638 acciones reconciliadas en las cuatro particiones y conserva los contadores brutos, igualdad íntegra y recibos. La atribución del registro histórico `before` se identifica como inferida. [Traza del diagnóstico](partition_diagnostic/part.log) · [Paradas identificadas](partition-retries.csv) · [Recálculo](report.log)

### R03 · Resultado del verificador

El verificador REV-03 imprimía D05 y archivo sin incorporar sus incumplimientos al estado general. REV-04 acumula los fallos aplicables y devuelve un código de error por presupuestos, desenlaces o evidencias incompletas. Cada eje se evalúa de forma independiente, con PASS, FAIL, SKIP y NOT_RUN. Los ensayos incluyen C07, cada uno de los cuatro D05, archivo, casos incompletos, apertura rechazada o ausente, negativa, consentimiento, checkpoint, efectos e IDs duplicados, mediciones incompletas, rollback y fallos simultáneos. El control conforme y el contraste de la regresión del verificador REV-03 están incluidos. [19 pruebas](verifier.log) · [Verificación final de 10.000](probe/10000-oracle.log) · [Verificación de 1.000](probe/1000-oracle.log)

### Regresiones y límites de la entrega

Release Core-only 801/801. Coinciden con los manifiestos ratificados las 439 huellas TIME18, 837 TIME19 y 13 imágenes de autoridad y revocación. Pasan P35, 33 vectores de lectura/escritura y consumidor compilado con cabeceras previas, 793 prefijos de recuperación, 4.258 cortes de asignación y 6.344 casos de publicación. R0 repite 336 observaciones y 24 huellas. R2 conserva 3.631 filas lógicas, dos huellas y el oráculo histórico .05. Las comprobaciones de carga y continuidad I1–I6 de P42 siguen activas. R5 conserva su incidencia histórica de 29 convocatorias y queda NOT_RUN en REV-04. [CTest](ctest.log) · [Recuperación](h1/oracle.log) · [R0 y R2](oracles.log)

Los tiempos de la sonda son descriptivos. R1/R3 completos de 30+30, percentiles contractuales de avance y durabilidad, y R4 integrado quedan NOT_RUN. G7 permanece pendiente de dictamen independiente, ratificación y nueva orden. El resultado actual de CI y las omisiones históricas se registran en la PR con la identidad publicada.

[Reproducción](commands.md) · [Entorno](environment.log) · [Manifiesto SHA-256](SHA256SUMS)
