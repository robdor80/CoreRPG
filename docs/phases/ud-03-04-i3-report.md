# UD-03.04 I3 — Evidencia para G3

Base `3b54596e860b58853894f8b1242b053e995a5f12`, comprobada en el remoto antes de abrir la rama. SHA funcional `5c366d9749161773dee5eaa149fcd2a9c98930c2`. El SHA definitivo y las dos ejecuciones correspondientes se registran en la PR. [PR #61](https://github.com/robdor80/CoreRPG/pull/61)

CI previa completada con seis trabajos satisfactorios en cada ejecución. [Posfusión I2](https://github.com/robdor80/CoreRPG/actions/runs/48972044553) · [Documental](https://github.com/robdor80/CoreRPG/actions/runs/48972102461)

## Correspondencia P13–P18 e INV-11.01

| Entrega | Protocolos | Evidencia |
|---|---|---|
| P13 | T01, T02, T04 | Oráculo discreto en C++ separado, versión 1 y mismo calendario de entradas. Ejecuta cada tick con suma comprobada independiente. Diseño y normalización previos al integrador. |
| P14 | T02, T03, T05, T10 | Un heap, clase de cruce y cambio, suscripciones compartidas, cambio de dependencia anterior y nueva, revocaciones de igual tick y cambio por vencimiento explícito. 10.000 cruces empatados conservan cursor y orden de alta. T10 cubierto en la conservación del ID, la causa y horizontes lejanos. |
| P15 | T01, T02, T04 | Márgenes int64 completos, `INT64_MIN` como tasa, ticks hasta `UINT64_MAX`, tasas positivas, negativas y cero. Saturación y cambio de signo, reducción de capacidad, umbrales múltiples y fixture 100→130→135 con cruce en tick 7. |
| P16 | T05, T06, T09, T15 | Cada cruce y orden tiene recibo propio. La actualización física de un wake reemplazado queda fuera del ledger. Consultas repetidas conservan los bytes y RNG. El RNG legado y sus recibos se verifican también en una mezcla del mismo tick. |
| P17 | T03, T09, T10, T13, T14 | Modalidad fija por instancia, perfiles desactivados sin fronteras ni suscripciones activas. La población de los bancos está inscrita de verdad en WorldState tipado. |
| P18 | T04–T06, T08, T11–T16 | Equivalencia de 1, 30 y 365 días, particiones 1, 7, 64 e irregulares con ceros, restauración de tramos y empates, procesos nuevos, golden v6 y goldens previos, inyección en inscripción, cambio, cruce y carga. Cada partición completa se compara en bytes. El ensayo tipado verifica conservación, revisión y causa antes de confirmar el nuevo tramo. |

T07 corresponde a reservas y actividades de I4. T10 conserva fuera de este alcance el ciclo vital de producto. T12 reutiliza los ensayos históricos de 4.097 a 100.000 terminales y añade un antecedente temporal resuelto después de 10.000 cruces. T14 mide 1.000, 10.000 y 30.000 entidades con una instancia por entidad. Los escalones de 100.000 residentes y un millón de latentes se mantienen como estrés de fases posteriores. T16 cubre entradas Core-only y tipadas, golden y mezcla legado/controles/transferencia y cruces en fixtures Core. La activación en consumidores corresponde a UDA05 y UD-04. [Plan de fase](ud-03-04-agenda-causality-plan.md) · [INV-11.01](../investigacion/INV-11_Escalabilidad/INV-11.01/01_Informe_simulacion_temporal.md)

Los resultados diferenciales comprueban valor lógico, proyección disponible, ticks, umbrales y dirección. El orden, los recibos, referencias causales, revisión, RNG y fronteras se contrastan con los fixtures explícitos y con los bytes entre particiones y restauraciones. Los bancos comparan el resumen ordenado de cruces y proyecciones con el oráculo discreto en los escenarios viables y el digest v5 de I2 en sus controles emparejados. [Diseño y prueba matemática](ud-03-04-i3-design.md) · [Contrato v6](ud-03-04-i3-crpgtime-v6.md)

## Complejidad y límites

Sea A el número de anclas, S el número de suscripciones, Q las posiciones activas del heap, D los cruces confirmados, J los suscriptores afectados por una orden y L el ledger. El avance sin vencimientos relevantes consulta el mínimo del heap y actualiza el reloj con coste O(1), incluso con fronteras remotas. La inscripción cuesta O(log A + s log S + log Q) con un máximo fijo de cuatro dependencias y umbrales por regla. El crecimiento de vectores puede copiar su capacidad actual y está amortizado. Un cruce cuesta O(log Q + log L), más lo debido a serializar su recibo y causa y al crecimiento amortizado de índices. Las consultas de valor y frontera cuestan O(log A).

Una orden compartida localiza sus suscriptores en O(log S + J). Su preparación lineal se confirma como una sola unidad causal. Reprogramar fronteras requiere hasta O(J log Q). Una orden global alcanza la población afectada. La reevaluación depende del número real de suscripciones al dato, incluso cuando hay más residentes. El estado autoritativo ocupa O(A + L) más las solicitudes pendientes. Cada ancla tiene hasta cuatro claves. Los índices ocupan O(A + S + Q + L), incluyendo posiciones densas y ordinales heredados. La restauración valida el ledger y ordena los terminales O(L log L), valida anclas e identidades O(A log A), reconstruye mapas y suscripciones y monta el heap en tiempo lineal en Q. Los costes de WorldState tipado, el codec, los callbacks de autoridad y la retención del ledger se suman a esos valores.

El mecanismo v1 integra magnitudes abstractas acotadas sin efectos internos por tick. Los cambios de capacidad forman discontinuidades autorizadas y reinician el lado del detector. Un pack que requiera efectos por tick o efectos adicionales al reducir capacidad debe representarlos mediante operaciones discretas explícitas. La vigencia de un modificador se representa con una orden de vencimiento causal. Los cambios que deban seguir a una observación deben referenciar su causa o ser admitidos tras verificarla en la política de confianza. Las dependencias v1 son señales explícitas. La política que las liga a campos de mundo conserva su responsabilidad de declarar las discontinuidades. Las observaciones de una instancia más antiguas que el tramo actual requieren historial externo a esta proyección.

## Método de reproducción

El banco extendido reutiliza el fixture tipado, los contadores de asignación y el escenario v5 de I2. Mide avance, programación, invalidación, inicialización, alta, captura y restauración en los perfiles aplicables. Tiempo monotónico y CPU de hilo se usan sólo para medir. Las unidades y los acontecimientos se registran por separado. Los escenarios principales emplean 4 lotes de calentamiento y 32 medidos. Las ráfagas y la alta densidad producen varios lotes de drenaje de hasta 64 unidades. El perfil discreto es un proceso separado. Sus ejecuciones a un día usan la misma población y se omiten en los horizontes de 30 y 365 días. El coste medido de salto se informa con la cantidad de trabajo evitado frente al barrido teórico en esos horizontes. La comparación v5 reconstruye en Cloud el código de la base autorizada y corre los mismos escenarios ordinario y restauración con índice y barrido.

Desde la raíz del repositorio en Linux Cloud, configurar GCC Release con el siguiente banco. El checkout base debe estar en `build/i3-benchmark-base-source`. Usar para la base la misma configuración cambiando `CORE_SOURCE_DIR` y la ubicación del banco, con `AGENDA_LIFECYCLE=ON` y `AGENDA_BENCHMARK=ON`.

```sh
cmake -S benchmarks/dynamic-universe/composite-i1-validation -B build/i3-benchmark \
  -DCORE_SOURCE_DIR="$PWD" -DCMAKE_BUILD_TYPE=Release \
  -DAGENDA_BENCHMARK=ON -DAGENDA_LIFECYCLE=ON -DAGENDA_TEMPORAL=ON
cmake --build build/i3-benchmark --target agenda_temporal agenda_lifecycle --parallel 2
python3 benchmarks/dynamic-universe/composite-i1-validation/run_temporal.py \
  build/i3-benchmark/agenda_temporal build/i3-benchmark-base/agenda_lifecycle \
  build/i3-benchmark/agenda_lifecycle docs/phases/evidence/ud-03-04-i3/cloud \
  --functional-sha 5c366d9749161773dee5eaa149fcd2a9c98930c2 --cpu 1
```

## Resultados del banco Cloud

GCC 14.2 Release, AMD EPYC 9V74, CPU lógica 1 y cuota de dos CPU. Serie principal de 3.200 primeras llamadas en 100 casos, más las fases de programación, invalidación, acceso a archivos y lotes de drenaje. Se verificaron los digests entre perfiles comparables de I3 y, por separado, entre cada par de controles v5. Las duraciones de las tablas están en ms de reloj monotónico. El banco también mide CPU de hilo en el invitado. [Resumen completo](evidence/ud-03-04-i3/cloud/summary.json.gz) · [Muestras crudas](evidence/ud-03-04-i3/cloud/samples.csv.gz)

| Inscritos | Disperso p95, 4 cruces | Ordinario p50 / p95 / p99, 64 cruces | Oráculo discreto ordinario p95 | Año, fronteras remotas, p95 |
|---:|---:|---:|---:|---:|
| 1.000 | 0,000831 | 0,012354 / 0,013530 / 0,035072 | 0,168491 | 0,000041 |
| 10.000 | 0,000882 | 0,010846 / 0,011587 / 0,011617 | 1,457307 | 0,000040 |
| 30.000 | 0,000971 | 0,011117 / 0,011788 / 0,031958 | 4,687371 | 0,000050 |

Por lote ordinario se evaluaron 64 instancias, frente a 64.000, 640.000 y 1.920.000 evaluaciones por paso en el oráculo. El salto sin acontecimientos atravesó 525.600 ticks con 1.000, 10.000 o 30.000 fronteras lejanas pendientes, sin solicitudes de memoria ni evaluaciones de instancias. Los tiempos se acercan a la resolución del banco. Su CPU de hilo p95 estuvo entre 0,000231 y 0,000240 ms. Los perfiles desactivados también tuvieron cero unidades y cero asignaciones. Los bancos informan throughput y coste por evento sobre cruces neutros.

A 10.000, el primer lote denso confirmó 64 de 256 cruces y dejó 192 pendientes, con 0,013490 ms p95. La primera llamada de ráfaga confirmó 64 de 1.024 cruces, dejó 960 y registró 0,037656 ms p95. Los lotes posteriores consumieron el resto con su cursor. Cada cruce reserva un nodo de recibo. El escenario ordinario midió 192 asignaciones por 64 cruces en la mediana. Se contabiliza el coste del ledger además del heap. En el caso ordinario, la alta temporal añadió 0,154 / 1,965 / 7,497 ms en las tres escalas. El heap registró hasta 30.000 posiciones lejanas y el escenario global hasta 30.000 suscripciones activas. Los recuentos se publican junto al RSS y los bytes solicitados por fase.

| Inscritos | 0 % p95 | 1 % p95 | 10 % p95 | 100 % p95 |
|---:|---:|---:|---:|---:|
| 1.000 | 0,000190 | 0,000942 | 0,009915 | 0,108141 |
| 10.000 | 0,000180 | 0,005077 | 0,116984 | 0,640593 |
| 30.000 | 0,000181 | 0,022984 | 0,211835 | 2,082787 |

La invalidación cronometrada es una orden con su recibo. Las entidades evaluadas coinciden con el porcentaje de suscriptores de la clave. En 30.000, la orden global solicitó 13.631.280 bytes acumulados en preparación p95. La restauración p95 del escenario indexado de empate fue 5,36 / 36,73 / 228,24 ms, y el guardado p95 fue 4,39 / 24,70 / 75,53 ms. El checkpoint midió 443.779 / 2.279.779 / 6.359.779 bytes. En 10.000, el máximo observado del RSS incremental entre los casos de I3 fue 46,36 MiB y el archivo mayor midió 5,67 MiB. El lote ordinario, RSS, snapshot y guardado/carga de la configuración indexada quedaron dentro de los objetivos de referencia C07 en Cloud. La certificación física queda reservada al cierre de UD-03.04.

En la restauración v6 a 30.000 el p95 de CPU de hilo llegó a 216,25 ms y el p99 de reloj a 281,14 ms. La validación añadida y la reconstrucción de anclas tienen un coste visible. El incremento de la cola se observa también en tiempo de CPU. La serie mide el coste conjunto de lectura, validación e instalación y no aísla las contribuciones a esa cola.

## Control de regresión I2

Se repitieron 512 lotes v5 adicionales en CPU lógica 2 y con orden candidato/base, tras la serie principal base/candidato. Cada digest v5 coincidió. En el avance ordinario indexado de 10.000 entidades, las medianas de la base y el candidato quedaron entre 0,178 y 0,182 ms. En CPU 1 el p95 subió de 0,263 a 0,294 ms y el p99 de 0,306 a 0,434 ms. En CPU 2 el p95 bajó de 0,255 a 0,217 ms y el p99 de 0,405 a 0,254 ms. Ambas series del candidato quedaron por debajo del registro histórico I2 de 0,485 y 0,510 ms. [Evidencia I2](ud-03-04-i2-report.md) · [Repetición CPU 2, resumen](evidence/ud-03-04-i3/cloud/control-cpu2/summary.json.gz) · [Repetición CPU 2, lotes crudos](evidence/ud-03-04-i3/cloud/control-cpu2/samples.csv.gz)

| Escenario v5 | CPU 1 base → candidato p95 / p99 | CPU 2 base → candidato p95 / p99 |
|---|---:|---:|
| 10.000 barrido, avance | 97,16 / 133,59 → 66,69 / 133,25 | 93,70 / 101,71 → 79,65 / 117,36 |
| 10.000 indexado, restauración | 35,62 / 94,39 → 47,93 / 89,58 | 27,09 / 29,57 → 28,53 / 100,07 |
| 30.000 indexado, restauración | 94,05 / 97,66 → 111,81 / 120,79 | 111,24 / 136,85 → 105,97 / 113,47 |
| 30.000 barrido, restauración | 95,65 / 150,67 → 86,86 / 88,48 | 90,28 / 91,83 → 116,87 / 210,02 |

El barrido completo sigue por encima de la referencia C07 en avance ordinario. La cola de restauración cambia de dirección entre series en el barrido a 30.000. En CPU 2 el p95 de CPU de hilo de esa restauración pasó de 90,28 a 110,98 ms, con mediana de reloj de 75,82 a 80,83 ms. La muestra mantiene abierta la causa de la variación de cola. Los digests y las medianas resultan comparables entre las versiones medidas. Repetir el perfil de barrido y la cola v6 a 30.000 durante la auditoría física sigue siendo deuda de medición.

## Pruebas y compilaciones

La suite completa local con GCC 14.2 Debug, ContentJson y el pack externo fijado `0fdf16925ef6171acc6f4f65c13d134ffd043df3` ejecutó **685/685**. Incluye la prueba de 10.000 cruces empatados, los fallos de asignación de cruces y de efectos posteriores, la igualdad de bytes de pre y posrestauración y los procesos separados legado y tipado. [Registro CTest](evidence/ud-03-04-i3/cloud/gcc-debug-ctest.log.gz) · [JUnit](evidence/ud-03-04-i3/cloud/gcc-debug-junit.xml.gz)

GitHub Actions ejecuta las suites completas Core-only y ContentJson con pack externo mediante GCC y MSVC, más las dos configuraciones Linux GCC instrumentadas con ASan y UBSan. El trabajo instrumentado con ContentJson compila y ejecuta la suite completa, además de la integración del pack. [CI del SHA funcional en PR](https://github.com/robdor80/CoreRPG/actions/runs/48977857852) · [CI del SHA funcional en push](https://github.com/robdor80/CoreRPG/actions/runs/48977852567)

## Contraste de diseño

- RW06 motiva la precedencia de la preempción. RW09 y RW10 motivan la elegibilidad independiente por subsistema y la comparación diferencial de invalidaciones. Las señales, la baja atención y las fronteras de X4 se trasladan a las suscripciones explícitas y a la agenda única. [INV-03](../investigacion/INV-03_RimWorld/01_Informe_tecnico_RimWorld.md) · [INV-05](../investigacion/INV-05_X4_Foundations/05_Ampliacion_final.md)
- La continuidad lógica fuera de escena de INV-07 e INV-08 exige que proyección y cadencia mantengan la identidad. El historial y el crédito confirmado conservan la autoridad de sus operaciones de Core. [INV-07](../investigacion/INV-07_Caves_of_Qud/04_Diseno_transferencia_experimentos.md) · [INV-08](../investigacion/INV-08_Kenshi/04_Arquitectura_y_validacion.md)
- Las selecciones de INV-09, INV-10 e INV-15 orientan la procedencia de un cambio y la dependencia de hechos autorizados. Una orden posterior puede expresar esta relación en la agenda, con revisión de autoridad propia. [INV-09](../investigacion/INV-09_Estudios_Cientificos/04_Transferencia_y_validacion.md) · [INV-10](../investigacion/INV-10_Cognicion/02_Transferencia_fuentes_y_validacion.md) · [INV-15](../investigacion/INV-15_Innovacion_Autonoma/06_Dictamen_final_Control_Maestro.md)
- Vencimiento, capacidad e interrupción de INV-11.02 e INV-14 identifican discontinuidades para fixtures temporales neutros. La política de actividad, fisiología y materialización sigue el mapa de transferencia de Control Maestro. [INV-11.02](../investigacion/INV-11_Escalabilidad/INV-11.02/04_Dictamen_Control_Maestro.md) · [INV-14](../investigacion/INV-14_Fisiologia_Persistente/README.md) · [Transferencia I+D](../control/ud-roadmap-id-transfer.md)
- C04 gobierna el orden, la causalidad y el prefijo. C05/C06 requieren que los efectos observables y las decisiones respeten sus permisos y transacciones. C07 mantiene la independencia entre profundidad, frecuencia y presentación. C08 exige migración explícita y restauración conjunta. [UD-02 fijada](https://github.com/robdor80/Videojuego_StarTrek/blob/757f83c49018951a625502f2a60c9494a5385257/proyecto/docs/architecture/host/UD_02_CONTRATOS_UNIVERSO_DINAMICO_v1_2026-11-29.md) · [Control Maestro](../control/ud-id-control-maestro.md)


## Propuesta de aceptación G3

Proponer la aceptación funcional de P13–P18 para la regla entera acotada v1. El avance conserva el orden causal, el prefijo restaurable y la guardabilidad. La comparación diferencial y los lotes Cloud muestran un coste ligado a cruces y suscriptores efectivos. El caso sin acontecimientos procesa cero filas al cruzar el año simulado. La semántica v1 de capacidad, el presupuesto de órdenes globales y la validación de generaciones históricas delimitan el alcance de esta entrega.

La certificación física C07, la integración de consumidores y los dominios de actividad e iniciativa quedan en las puertas asignadas. Dirección Técnica decide G3, la fusión y cualquier autorización de I4 sobre el SHA definitivo publicado en la PR. [Plan UD-03.04](ud-03-04-agenda-causality-plan.md) · [PR en borrador](https://github.com/robdor80/CoreRPG/pull/61)

## Subsanación de auditoría

A-I3-01 reforzó la validación de cruces históricos y mantiene la evidencia de I3 original. La reproducción, los casos de regresión y el control focal de coste se documentan aparte. [Subsanación y recertificación](ud-03-04-i3-a-i3-01.md)
