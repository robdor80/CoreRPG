# UD-03.03-I4 · Corrección P19-01

**P19 en el MSI: PASS.** Base `3d5c676672f46906f547f454eb858a934f0dd7e3`. Corrección medida `ecd1ca80f8ed75919b2a9f83b50dd8938170b243`.

[Orden técnica](https://github.com/robdor80/CoreRPG/pull/51#issuecomment-7373923738) · [P19 original y muestras conservadas](https://github.com/robdor80/CoreRPG/blob/710ab9af53a1416c60b135ed9fc0b80b246dbf41/docs/phases/evidence/ud-03-03-i4/msi-p19/RESULTADOS.md)

## Diagnóstico

MSI Raider GE78 HX 14VGG, Intel Core i9-14900HX, Windows x64, Visual Studio 18 2026, MSVC 19.51.36256 y plan Equilibrado. Se instrumentó una copia de la unidad de admisión y se enlazó al mismo Core Release. Para cada perfil se ejecutaron 24 muestras por tamaño y operación con steady_clock (QPC) y QueryThreadCycleTime. El registro de diagnóstico se mantuvo fuera de la comparativa de aceptación. Las columnas muestran medianas en milisegundos.

| Perfil | N | Operación | Copia State | Copia World | Ordenar claves | Preparar registro | Parsear altas | Validar inscripciones | Presupuesto | Estructura | Callbacks |
| --- | ---: | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| scale-active | 1000 | admit | 0,061 | 0,008 | 0,118 | 0,052 | 0,124 | 0,189 | 0,003 | 0,025 | 0,005 |
| scale-active | 1000 | reject | 0,056 | 0,007 | 0,114 | 0,049 | 0,115 | 0,186 | 0,003 | 0,026 | 0,005 |
| scale-active | 10000 | admit | 0,601 | 0,075 | 1,972 | 0,523 | 0,820 | 1,943 | 0,102 | 0,328 | 0,029 |
| scale-active | 10000 | reject | 0,551 | 0,078 | 1,943 | 0,528 | 0,818 | 1,869 | 0,104 | 0,330 | 0,031 |
| scale-reserve | 1000 | admit | 0,062 | 0,011 | 0,113 | 0,051 | 0,145 | 0,179 | 0,003 | 0,026 | 0,005 |
| scale-reserve | 1000 | reject | 0,053 | 0,007 | 0,112 | 0,050 | 0,093 | 0,172 | 0,003 | 0,025 | 0,005 |
| scale-reserve | 10000 | admit | 0,568 | 0,091 | 1,864 | 0,546 | 0,780 | 1,791 | 0,091 | 0,311 | 0,026 |
| scale-reserve | 10000 | reject | 0,521 | 0,093 | 1,818 | 0,497 | 0,771 | 1,740 | 0,085 | 0,306 | 0,026 |

Con el mismo lote de 32, pasar de 1.000 a 10.000 entidades multiplica el coste de ordenar claves aproximadamente por 16–17 y el de validar todas las inscripciones por 10–11. La reconstrucción del registro volvía a validar y sumar todas las claves antes de reordenar un segundo índice. La validación recorría inscripciones comprometidas y buscaba sus propiedades obligatorias aunque solo se hubiesen añadido IDs al final. Los recuentos de ciclos confirman que el tiempo de ambas etapas crece con N. Los callbacks, la copia del mundo y el presupuesto tienen menor peso medido en estas cargas. La variación de la latencia entre muestras no identifica por sí sola el origen de todo el tiempo de pared.

El registro nuevo mezcla las dos secuencias ya ordenadas por clave. Conserva el índice anterior por ID y añade los IDs crecientes. Comprueba orden, claves nuevas y tamaño de sección con el saldo del registro comprometido. El mismo preflight sigue resolviendo las colisiones por clave y comparando receta y payload. La validación de inscripciones de la admisión comprueba el sufijo nuevo y conserva las comprobaciones globales de perfil y límites. Las propiedades previas solo se leen. La validación de estructura, los callbacks, la contabilidad exacta del archivo y la publicación al final siguen en el mismo orden. Activación, serialización y restauración mantienen las comprobaciones completas que ya realizaban.

## Comparativa de aceptación

Se reutilizaron benchmark.cpp, scale.hpp y el ejecutor MSI sin instrumentación. Dos rondas en orden inverso, un calentamiento y 200 observaciones por revisión y caso a 10.000 (30 a 1.000). Los perfiles tipados conservan 8.999 personas, 501 infraestructuras y 500 organizaciones antes de las 32 altas de dos efectos. No se modificaron los umbrales.

| Perfil a 10.000 | Ronda | Alta base p95 / p99 | Alta corregida p95 / p99 | Rechazo base p95 / p99 | Rechazo corregido p95 / p99 |
| --- | ---: | ---: | ---: | ---: | ---: |
| scale-active | 1 | 7,642 / 8,552 | 3,084 / 3,502 | 7,715 / 11,326 | 3,187 / 3,700 |
| scale-active | 2 | 11,505 / 15,943 | 4,972 / 6,710 | 11,563 / 16,352 | 4,983 / 5,305 |
| scale-reserve | 1 | 7,104 / 7,413 | 4,399 / 6,039 | 7,220 / 7,960 | 4,510 / 5,867 |
| scale-reserve | 2 | 11,125 / 13,260 | 5,867 / 9,908 | 12,275 / 15,626 | 4,553 / 9,422 |

La base exacta rebasó 10 ms en 4/8 series p95 de esta sesión. El P19 original conserva sus ocho incumplimientos. La comparación emparejada de esta sesión mide el efecto de la corrección. El cambio de latencias absolutas entre sesiones no tiene una causa establecida.

Máximos observados en el corregido tipado a 10.000. Incremento de working set 64,88 MiB, archivo 5.382.625 bytes, guardado con flush 167,19 ms, lectura y restore 238,42 ms y restore en proceso nuevo 133,82 ms. Todos los checkpoints tipados de ambos SHA, tamaños y rondas coinciden con el SHA-256 del primer P19. Los controles de roundtrip, rechazo atómico y reintento pasaron.

[Muestras sin instrumentar](samples.csv) · [Resumen, huellas y límites](measurement.json) · [Fases QPC y ciclos de hilo](profile/summary.json)

## Señales secundarias del primer P19

El p99 del reintento ordinario I2→I4 había subido 56,8→84,4 y 47,8→78,0 µs. Se repitió el microbanco para medir base exacta y corrección. La rama idempotente retorna antes del trabajo de registro e inscripciones.

| Reintento a 10.000 | Ronda | p99 base / corregido (µs) |
| --- | ---: | ---: |
| ordinary | 1 | 49,4 / 36,5 |
| ordinary | 2 | 80,7 / 58,2 |
| reserves | 1 | 85,1 / 42,8 |
| reserves | 2 | 201,3 / 83,7 |
| scale-active | 1 | 187,0 / 184,6 |
| scale-active | 2 | 319,3 / 242,7 |
| scale-reserve | 1 | 198,9 / 354,7 |
| scale-reserve | 2 | 402,4 / 489,9 |

La revisión de series conserva toda señal nueva de más del 10% repetida en ambas rondas, con sus magnitudes absolutas. El reintento del perfil de reserva a 10.000 mantuvo la mediana en 126–139 µs en ambos códigos y aumentó su p99 hasta 355 y 490 µs. El rechazo de una edición tipada, medido antes del alta procedural, subió en p95 de 1,270→1,792 ms y de 1,712→2,038 ms. La serialización del mismo archivo de reserva subió en p99 de 63,172→101,591 ms y de 98,119→108,200 ms. Estas mediciones no separan el efecto de la preparación y el estado del proceso, incluso cuando la ruta medida conserva su código y sus bytes.

En el perfil activo a 1.000, el flush de 109,988 ms del corregido fue el máximo y el p99 entre 30 muestras, con una mediana de 3,965 ms. A 10.000, la mediana de escritura y flush del corregido fue de 6,464 y 6,250 ms, con p99 de 10,332 y 33,844 ms. Las colas se conservan para auditoría. El resultado P19 corresponde a los límites absolutos ratificados para la admisión y la persistencia.

[Cotejo de colas, latencias y memoria](comparison-signals.json)

El p99 de la consulta de estructura de 100.000 residentes subió 2,962→4,020 y 2,846→5,962 µs en el banco legacy. La consulta, sus índices y la ruta de alta legacy siguen en el mismo código. En el caso de un millón de latentes, las diferencias observadas fueron 12 KiB antes de guardar y 16 KiB en captura. La variante usa un contador legacy, sin poblar el registro de orígenes. Se conservan ambas señales del primer P19.

En transferencias compuestas, el guardado con flush mostró p95 12,508→20,289 y 12,033→15,918 ms. Tras el rechazo tardío, el restore compuesto mostró p95 31,446→36,677 y 28,567→36,253 ms. El cronómetro de guardado incluye escritura y flush y el de restore incluye la lectura. La instrumentación de admisión no atribuye estas señales a E/S ni a otro factor. La carga compuesta pasa por TypedState::apply y no por la publicación de altas procedurales. C07 sigue sujeto a su propia prueba de avance autónomo.

[Magnitudes y alcance de señales anteriores](historical-signals.json)

## Regresiones y alcance histórico

MSVC Release con ContentJson y el pack CI fijado. 616 PASS, 1 SKIP histórico de permisos de lectura, 0 FAIL. P01–P18 y pruebas de proceso incluidas. Se cotejaron los seis vectores I3 y sus CRC32C contra los esperados ratificados, y los checkpoints de estación, aldea y ciudad contra las huellas ya registradas en Cloud.

La CI del SHA medido pasó los seis trabajos de push y los seis de pull_request. [Identidad y resultados de CI](ci.json)

La modificación de comportamiento está acotada al camino de alta procedural. En la revisión HOST ensayada en #247, el camino F04/F11 histórico no activa AdmissionProfile ni invoca la admisión. El bridge de Nimroel en `223f1e49adfbc73be6a80c6ce36e7aab506450c2` usa Persistence::capture/serialize y Persistence::deserialize/restore del SAVE v3 en V001. Los caminos históricos no recorren el sufijo de nuevas inscripciones ni la extensión del registro. El cambio deja intactos formato, oráculos y pins. Los dictámenes de los consumidores permanecen vinculados al SHA `3d5c676672f46906f547f454eb858a934f0dd7e3`. Esta revisión de alcance no constituye una nueva certificación P20 del SHA corregido.

[JUnit](regressions.xml) · [Cotejo de checkpoints](regressions.json) · [Goldens independientes](goldens.txt)
