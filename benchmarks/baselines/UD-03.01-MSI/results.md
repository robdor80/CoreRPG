# UD-03.01 — Banco de rendimiento y escalabilidad de CoreRPG

**Resultado del banco PASS.** Cinco escenarios, dos repeticiones por escenario y 20 procesos de medición. Coincidieron los hashes de los checkpoints y estados finales entre repeticiones, y los recibos de continuidad entre el productor y el lector.

Base funcional `76a7b7b485616d8c4994f384a90f123bf333591d`. Ejecución 2026-11-29T12:17:58.570+01:00 a 2026-11-29T12:18:07.915+01:00. Visual Studio Community 2026 18.9.12112.369, MSVC 19.51.36256.0, cmake version 4.4.3, Python 3.10.11. Raider GE78 HX 14VGG, Intel(R) Core(TM) i9-14900HX, 24 núcleos y 32 hilos, 32 GiB de RAM instalada, Microsoft Windows 11 Pro build 26200. NVMe SSD. Plan energético registrado como `GUID de plan de energía: 381b4222-f694-41f0-9685-ff5bb260df2e  (Equilibrado)`.

Documentación publicada consultada. [UD-01](https://github.com/robdor80/CoreRPG/blob/51b6521310dc0713650ca12ab60d8dbac7cc1809/docs/phases/ud-01-dynamic-universe-audit.md) [UD-02](https://github.com/robdor80/Videojuego_StarTrek/blob/757f83c49018951a625502f2a60c9494a5385257/proyecto/docs/architecture/host/UD_02_CONTRATOS_UNIVERSO_DINAMICO_v1_2026-11-29.md) [UD-03.01](https://github.com/robdor80/CoreRPG/blob/904be38b2fa3538bc4521239f578f6d6feabc105/docs/phases/ud-03-01-baseline-compatibility.md) [PR-15](https://github.com/robdor80/CoreRPG/pull/15)

## Resultados por repetición

Tiempos en ms. La columna p95/p99 usa Simulation en escenarios individuales y avance de Timeline en el escenario de agenda. El pico RSS corresponde al proceso completo.

| Escenario | Rep. | p95 / p99 lote 64 (ms) | Snapshot (B) | B/individuo | Guardado (ms) | Carga (ms) | RSS incremental (MiB) | Privada incremental (MiB) | Pico RSS escritor / lector (MiB) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| resident-1000 | 1 | 0.0136 / 0.0139 | 309,130 | 309.13 | 5.710 | 3.190 | 0.844 | 0.773 | 5.961 / 5.953 |
| resident-1000 | 2 | 0.0142 / 0.0143 | 309,130 | 309.13 | 5.661 | 3.187 | 1.129 | 1.016 | 6.137 / 5.934 |
| resident-10000 | 1 | 0.1189 / 0.1250 | 3,081,130 | 308.11 | 35.923 | 32.550 | 6.770 | 8.109 | 18.176 / 20.637 |
| resident-10000 | 2 | 0.1183 / 0.1247 | 3,081,130 | 308.11 | 38.184 | 31.272 | 6.684 | 8.344 | 18.164 / 20.641 |
| resident-100000 | 1 | 3.2413 / 3.3870 | 30,801,130 | 308.01 | 334.630 | 341.122 | 62.734 | 66.270 | 137.219 / 165.965 |
| resident-100000 | 2 | 3.2296 / 3.4668 | 30,801,130 | 308.01 | 324.524 | 329.106 | 62.742 | 66.160 | 137.215 / 165.969 |
| latent-1000000 | 1 | — | 162 | — | 4.911 | 0.075 | 0.117 | 0.000 | 4.262 / 4.266 |
| latent-1000000 | 2 | — | 162 | — | 5.804 | 0.076 | 0.117 | 0.000 | 4.258 / 4.262 |
| timeline-4096 | 1 | 0.1628 / 0.1674 | 459,068 | — | 10.046 | 11.885 | 0.988 | 0.961 | 5.668 / 5.957 |
| timeline-4096 | 2 | 0.1974 / 0.2389 | 459,068 | — | 10.951 | 11.053 | 0.984 | 0.945 | 5.660 / 5.953 |

A 10.000 individuos, los dos ensayos quedaron dentro de las referencias PC de UD-C07 para este fixture. p95 ≤ 0.119 ms frente a 10 ms, p99 ≤ 0.125 ms frente a 25 ms, RSS incremental ≤ 6.77 MiB frente a 256 MiB, snapshot de 2.94 MiB frente a 128 MiB y guardado/carga por debajo de 3 s. Al multiplicar la población por diez, el p95 de Simulation creció 27.3× y 27.3×.

Timeline 10.000 y 100.000 terminales en la misma agenda queda fuera de las API actuales. El límite de 4.096 se comprobó con pendientes y terminales.

## Telemetría y evidencia previa

PDH registró 22 observaciones de frecuencia agregada entre 1577 y 1881 MHz. Los valores y banderas de límite de rendimiento quedan en JSON con PID y hora. La telemetría no permite atribuir las banderas a limitación térmica.
Temperatura del paquete CPU sin lectura fiable. La consulta ACPI devolvió `Acceso denegado`. Se usaron los contadores del sistema disponibles.

- core-only previo N=374, 374 PASS, 0 SKIP, 0 FAIL. SHA-256 `b57972410ef323c06de2345587e9c75bf39a5024859a0238c2a111bfd50fa15e`. Archivo `$LAB\core-only-resultados.xml`.
- core-json previo N=495, 494 PASS, 1 SKIP, 0 FAIL. SKIP `ContentPackLoaderFilesystemTest.ReportsUnreadableManifestWhenPlatformEnforcesIt`. SHA-256 `9915f82ae0473ed69d06cce742c6b2ca84fe72cbfc621a4a06d9b7fc4220ea3c`. Archivo `$LAB\core-json-resultados.xml`.

## Protocolo

- Build Release x64 Core-only con el target estático real de CoreRPG. El proyecto envolvente comprueba el SHA y la limpieza del checkout durante la configuración. El banco usa un escritor por sesión y ejecuta los escenarios secuencialmente. Cada repetición crea un proceso productor y después un lector diferentes por escenario. Se repite el mismo orden y semilla `0x5544303300000001`. SplitMix64 en el banco solo elige arquetipos e índices reproducibles. Las tiradas usan RandomStreams y ActionEngine de Core.
- Cada escenario individual incluye 16 regiones dentro de un grupo, dos definiciones de individuo y una ubicación por persona. La mitad de los individuos se crea con create_entity y la otra se materializa desde el grupo en llamadas de hasta 32. Cada individuo tiene dos aristas dirigidas, con destinos a +17 y +61 en el anillo, y tres recuerdos propios sobre su contacto: existencia, definición y ausencia conocida de una reserva. Se comprueban los IDs, las definiciones, contención, origen, cardinalidades, aristas y recuerdos de todos los individuos. Las proyecciones verifican también que un tercero no queda visible.
- Se mide el poblamiento con inserciones en orden canónico, que favorece los vectores ordenados. La consulta estructural hace cuatro llamadas por individuo (existencia, definición, contención, origen), y la de relaciones hace dos (búsqueda exacta y aristas del origen). La unidad de conocimiento proyectado agrupa Visibility::project con búsquedas en la vista. Las consultas usan índices dispersos de semilla fija.
- Cada lote Simulation::step contiene 12 secuencias de quitar/reponer contención, alta/baja de una arista temporal y tirada, seguidas de cuatro tiradas adicionales. Son 48 mutaciones y 16 tiradas por lote. Se exigen 64 aceptadas, cero rechazos y cero no-ops en cada llamada. El banco prepara entradas fuera del intervalo cronometrado y verifica recibos al terminar. Cinco lotes de calentamiento, 30 cronometrados y cinco adicionales de continuidad por productor. El lector ejecuta los últimos cinco a partir del checkpoint.
- El millón latente es una única reserva vinculada a catálogo, con un ID de grupo y cero miembros emitidos en el checkpoint. La consulta alterna de forma determinista un ID válido y uno ausente. Después del checkpoint, el productor y el lector materializan 256 individuos en una sola llamada con el límite predeterminado y comprueban conservación, origen y continuidad de RNG. Esa sonda está separada del consumo en estado puramente latente.
- Timeline se mide por separado sobre una entidad actora y 4.096 tiradas válidas, con 64 registros por tick, empates ordenados por ID y dependencia del registro anterior dentro de cada tick. Se programa toda la cola y se avanza hasta un horizonte común con presupuesto 64 por llamada. Cinco lotes de calentamiento y 59 muestras de programación y avance. El checkpoint conserva el tick 35, 2.240 terminales y 1.856 pendientes. El escritor termina en lotes de 64 y el lector procesa los 1.856 restantes en una sola llamada, con el presupuesto que admite la API. Se comprueban cada registro y su tirada en orden contra ActionEngine directo, el estado RNG, el rechazo del registro 4.097 con cola pendiente y terminal, y la idempotencia de reenvío y avance.
- Tiempo monotónico de pared con steady_clock. p50, p95 y p99 por nearest rank, calculados sobre tiempos de lotes dentro de cada proceso. El máximo se calcula sobre las mismas muestras y ops/s divide el total de operaciones por la suma de duraciones. Los últimos grupos de creación y poblamiento pueden ser parciales. Con 30 muestras p99 coincide con el máximo. Persistencia tiene una muestra de cada etapa por repetición. Se informa ambas por separado. Los percentiles sobre una única muestra representan esa observación y no caracterizan la cola de latencia.
- Working Set, PrivateUsage, PeakWorkingSetSize y PeakPagefileUsage provienen de GetProcessMemoryInfo. Los deltas son respecto de la medición del proceso antes de construir la sesión. El pico es absoluto durante la vida del proceso hasta el último marcador. Incluye recibos, oráculos, recodificación y generación del snapshot final. PeakPagefileUsage representa compromiso privado de pico, no bytes físicamente escritos a pagefile. Las medidas son del proceso completo.
- Se separan captura, serialización, escritura, lectura, deserialización y restauración. La escritura incluye CreateFileW, WriteFile, FlushFileBuffers y cierre. La lectura es la ruta normal con caché de Windows y puede beneficiarse del guardado y del cálculo de SHA-256 anterior. El reloj de guardado suma captura, serialización y escritura; el de carga suma lectura, deserialización y restauración. Arranque, oráculos, hashes y continuación quedan fuera de esas sumas. Las escrituras se hacen a nombres nuevos y se conservan los archivos crudos.
- Cada lector compara los bytes del checkpoint con una recodificación después de restaurar y de rechazar checksum alterado, truncado y versión futura. El truncado de un byte da checksum_mismatch en SAVE v2/v3 e invalid_size en CRPGTIME para estos fixtures. El truncado hasta ocho bytes da invalid_size en ambos. El supervisor compara SHA-256 del archivo original antes y después de cargar, los estados finales de los dos procesos, las trazas de continuidad individuales y los hashes entre repeticiones. En Timeline el archivo final conserva también los recibos y pendientes verificados.
- Supervisor con consultas de memoria cada 200 ms aproximadamente, 180 s por proceso, terminación del hijo si supera 4 GiB privados o si el sistema baja de 4 GiB disponibles. Chequeos previos de RAM y 2 GiB libres en disco. El supervisor graba comando, PID y estado de salida. Se muestrean contadores PDH agregados al arrancar el hijo y luego aproximadamente cada segundo si sigue en ejecución.

## Límites de interpretación

- `entity_count` cuenta IDs emitidos de la campaña. El banco mide individuos estructurados y acciones explícitas. El baseline carece de personalidad, necesidades, deliberación autónoma, agenda recurrente, efectos tipados multi-entidad y memoria episódica. El millón latente representa un contador agregado con materialización explícita. El baseline carece de nacimientos, muertes, migración agregada y retorno de individuos al estado latente.
- Timeline tiene un máximo de 4.096 registros totales, incluidos terminales. **10.000 y 100.000 terminales en una sola Timeline están fuera del límite actual.** Admite un padre previo, orden `(due,id)` y avance explícito. Carece de cancelación, replanificación, múltiples causas, autorización revocable persistida, autonomía y compactación de terminales. No hay unidad canónica de día o año sin un calendario de contenido. El escenario mide la carga por registros y se limita a 64 ticks abstractos.
- Las consultas, el grafo disperso en orden canónico y los tres recuerdos por observador delimitan el perfil ensayado. Los vectores ordenados penalizan las inserciones intermedias de acciones estructurales. Las consultas no cubren proyecciones de observadores con grandes memorias ni relaciones densas. La sonda Timeline encola tiradas, de modo que separa su barrido del coste de mutar el grafo grande.
- La persistencia del banco usa CRPGSAVE v3 para individuos, v2 para latentes y CRPGTIME v1 con un CRPGSAVE v1 embebido para Timeline. Se mantuvo el máximo predeterminado de 64 MiB por archivo y los límites por sección de Core. Los casos prueban continuidad de estos fixtures en Windows x64. Quedan fuera del banco la pérdida de energía física, las generaciones de History, Android, igualdad entre arquitecturas y la regresión cruzada de consumidores recogida en UD-03.01.
- El rendimiento se mide con el plan energético activo, planificación normal del SO y sin fijar afinidad. PDH da frecuencias agregadas del equipo y banderas del sistema. Las muestras puntuales no atribuyen frecuencia o limitación a un núcleo, lote ni causa térmica. La disponibilidad y causa de ausencia de temperatura están registradas en el informe.

## Comandos y artefactos

```powershell
& 'cmake' '-S' '$SOURCE' '-B' '$LAB\benchmark-build' '-G' 'Visual Studio 18 2026' '-A' 'x64' '-DCORERPG_SOURCE=$CORE'
& 'cmake' '--build' '$LAB\benchmark-build' '--config' 'Release' '--parallel' '2'
& '$PYTHON\python.exe' '$SOURCE\run.py' '--exe' '$LAB/benchmark-build/Release/ud_bench.exe' '--out' '$LAB/benchmark-results' '--core' '$CORE' '--lab' '$LAB'
& 'python' '$SOURCE\report.py' '$LAB\benchmark-results'
```

Ejecutable `$LAB\benchmark-build\Release\ud_bench.exe`. SHA-256 `d6bb3c7139e4a0e3ba8bb35a05a03672a5c15fb0c77be5cdf1b748a474c41662`.

Datos originales `$LAB\benchmark-results\informe.json`. Fuentes `$SOURCE`.

### Huellas de persistencia y trazas

| Escenario | SHA-256 checkpoint | SHA-256 final | SHA-256 traza de continuidad |
|---|---|---|---|
| resident-1000 | `98c261ffbbdc8e8410aca5e884cf3c3284ce204c00da6c4ef1f459a05e79141a` | `04aeeec6d5ca3df49b6f1e7d30a77f39f832198a7caff0ea25244bf1f770fbdf` | `05c4e219013dd929bf1b6245c6fa534def09d454c81d37b1ad9686fe8eb8cea3` |
| resident-10000 | `f4278bef825c4389a03850cf72c002ae870e7ae4cebcdac391a36f33f9c89adf` | `bd63afc7b93c01334a08727cf18468f7d3bd61bf874466054bc83fc04cc58ddb` | `a8ebe33c8d4ead3903e3c0a53848e96341bcb88792f8172a7fb047796161d649` |
| resident-100000 | `2d72dda764cef27035687baf62f7508e68e026bfb1aa23e881e445e7a99bdb88` | `61706232a509a7e1d51455d5534905320248f3ab905f8f4092dd67954244496c` | `a4e547d5b16d30e6e20c61a45ffe0ba083c3b7ec12d984815197d85fb7aa31c4` |
| latent-1000000 | `b6ff9a5ff52b6e7bb3b3a0c2bfb47b5d895f7d89816f2aa8edee333a81d3f8b1` | `686ed9ac0234a88e0cd8fb684c3f5d0e94aaac6825e7355bc02b8f32746b94d3` | `—` |
| timeline-4096 | `6abff4a4ad4c40415f020b22f529738a2e0cae84a601ae0f25dbd8acfc72a8ca` | `53cd3ba1e2b6352292a5943ad103bc1758b1c6c4348d117a0bf5d553dd6385f8` | `—` |

## Métricas desglosadas

La columna Ops/s usa la unidad de cada operación declarada en el protocolo. Todos los tiempos de la tabla están en ms. El JSON conserva cada muestra.

### resident-1000 · repetición 1

Productor PID 8912 y lector PID 3496. Directorio `$LAB\benchmark-results\rep-1\resident-1000`.

| Proceso | Métrica | N | Operaciones | Total | p50 | p95 | p99 | Máx. | Ops/s |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| writer | create_ids | 16 | 500 | 0.00060 | 0.00000 | 0.00010 | 0.00010 | 0.00010 | 833333333.3 |
| writer | file_write_flush | 1 | 1 | 2.76110 | 2.76110 | 2.76110 | 2.76110 | 2.76110 | 362.2 |
| writer | knowledge_learn | 16 | 3000 | 0.34920 | 0.01420 | 0.06530 | 0.06530 | 0.06530 | 8591065.3 |
| writer | materialize_members | 16 | 500 | 0.00750 | 0.00020 | 0.00220 | 0.00220 | 0.00220 | 66666666.7 |
| writer | query_knowledge_project_find | 30 | 1920 | 0.27220 | 0.00910 | 0.00970 | 0.01640 | 0.01640 | 7053637.0 |
| writer | query_relations | 30 | 3840 | 0.18270 | 0.00610 | 0.00630 | 0.00640 | 0.00640 | 21018062.4 |
| writer | query_structure | 30 | 7680 | 0.18780 | 0.00620 | 0.00650 | 0.00660 | 0.00660 | 40894568.7 |
| writer | relation_insert | 16 | 2000 | 0.05150 | 0.00190 | 0.01080 | 0.01080 | 0.01080 | 38834951.5 |
| writer | simulation_batch_64 | 30 | 1920 | 0.32990 | 0.01070 | 0.01360 | 0.01390 | 0.01390 | 5819945.4 |
| writer | simulation_continue_batch_64 | 5 | 320 | 0.06550 | 0.01230 | 0.01500 | 0.01500 | 0.01500 | 4885496.2 |
| writer | snapshot_capture | 1 | 1 | 0.15550 | 0.15550 | 0.15550 | 0.15550 | 0.15550 | 6430.9 |
| writer | snapshot_serialize | 1 | 1 | 2.79370 | 2.79370 | 2.79370 | 2.79370 | 2.79370 | 357.9 |
| writer | structure_bind_place | 16 | 2000 | 0.15260 | 0.00940 | 0.01490 | 0.01490 | 0.01490 | 13106159.9 |
| reader | file_read | 1 | 1 | 0.14090 | 0.14090 | 0.14090 | 0.14090 | 0.14090 | 7097.2 |
| reader | simulation_continue_batch_64 | 5 | 320 | 0.10430 | 0.01280 | 0.05370 | 0.05370 | 0.05370 | 3068072.9 |
| reader | snapshot_deserialize | 1 | 1 | 2.57690 | 2.57690 | 2.57690 | 2.57690 | 2.57690 | 388.1 |
| reader | snapshot_restore | 1 | 1 | 0.47250 | 0.47250 | 0.47250 | 0.47250 | 0.47250 | 2116.4 |

### resident-1000 · repetición 2

Productor PID 5220 y lector PID 3844. Directorio `$LAB\benchmark-results\rep-2\resident-1000`.

| Proceso | Métrica | N | Operaciones | Total | p50 | p95 | p99 | Máx. | Ops/s |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| writer | create_ids | 16 | 500 | 0.00090 | 0.00010 | 0.00010 | 0.00010 | 0.00010 | 555555555.6 |
| writer | file_write_flush | 1 | 1 | 2.42190 | 2.42190 | 2.42190 | 2.42190 | 2.42190 | 412.9 |
| writer | knowledge_learn | 16 | 3000 | 0.38330 | 0.01500 | 0.06380 | 0.06380 | 0.06380 | 7826767.5 |
| writer | materialize_members | 16 | 500 | 0.00880 | 0.00020 | 0.00560 | 0.00560 | 0.00560 | 56818181.8 |
| writer | query_knowledge_project_find | 30 | 1920 | 0.27390 | 0.00920 | 0.01040 | 0.01210 | 0.01210 | 7009857.6 |
| writer | query_relations | 30 | 3840 | 0.19870 | 0.00640 | 0.00730 | 0.00770 | 0.00770 | 19325616.5 |
| writer | query_structure | 30 | 7680 | 0.20080 | 0.00650 | 0.00730 | 0.00730 | 0.00730 | 38247012.0 |
| writer | relation_insert | 16 | 2000 | 0.05160 | 0.00180 | 0.01020 | 0.01020 | 0.01020 | 38759689.9 |
| writer | simulation_batch_64 | 30 | 1920 | 0.35480 | 0.01140 | 0.01420 | 0.01430 | 0.01430 | 5411499.4 |
| writer | simulation_continue_batch_64 | 5 | 320 | 0.06670 | 0.01290 | 0.01530 | 0.01530 | 0.01530 | 4797601.2 |
| writer | snapshot_capture | 1 | 1 | 0.17730 | 0.17730 | 0.17730 | 0.17730 | 0.17730 | 5640.2 |
| writer | snapshot_serialize | 1 | 1 | 3.06150 | 3.06150 | 3.06150 | 3.06150 | 3.06150 | 326.6 |
| writer | structure_bind_place | 16 | 2000 | 0.17930 | 0.01100 | 0.01530 | 0.01530 | 0.01530 | 11154489.7 |
| reader | file_read | 1 | 1 | 0.14340 | 0.14340 | 0.14340 | 0.14340 | 0.14340 | 6973.5 |
| reader | simulation_continue_batch_64 | 5 | 320 | 0.09620 | 0.01230 | 0.05010 | 0.05010 | 0.05010 | 3326403.3 |
| reader | snapshot_deserialize | 1 | 1 | 2.65240 | 2.65240 | 2.65240 | 2.65240 | 2.65240 | 377.0 |
| reader | snapshot_restore | 1 | 1 | 0.39070 | 0.39070 | 0.39070 | 0.39070 | 0.39070 | 2559.5 |

### resident-10000 · repetición 1

Productor PID 25344 y lector PID 25916. Directorio `$LAB\benchmark-results\rep-1\resident-10000`.

| Proceso | Métrica | N | Operaciones | Total | p50 | p95 | p99 | Máx. | Ops/s |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| writer | create_ids | 157 | 5000 | 0.00740 | 0.00000 | 0.00010 | 0.00010 | 0.00010 | 675675675.7 |
| writer | file_write_flush | 1 | 1 | 4.58920 | 4.58920 | 4.58920 | 4.58920 | 4.58920 | 217.9 |
| writer | knowledge_learn | 157 | 30000 | 3.80040 | 0.01290 | 0.04510 | 0.35830 | 0.53820 | 7893905.9 |
| writer | materialize_members | 157 | 5000 | 1.84320 | 0.01220 | 0.02360 | 0.02590 | 0.03070 | 2712673.6 |
| writer | query_knowledge_project_find | 30 | 1920 | 0.37910 | 0.01280 | 0.01360 | 0.01390 | 0.01390 | 5064626.7 |
| writer | query_relations | 30 | 3840 | 0.27680 | 0.00920 | 0.00950 | 0.00950 | 0.00950 | 13872832.4 |
| writer | query_structure | 30 | 7680 | 0.30230 | 0.01010 | 0.01060 | 0.01070 | 0.01070 | 25405226.6 |
| writer | relation_insert | 157 | 20000 | 0.50950 | 0.00210 | 0.00610 | 0.04310 | 0.05440 | 39254170.8 |
| writer | simulation_batch_64 | 30 | 1920 | 2.84500 | 0.09540 | 0.11890 | 0.12500 | 0.12500 | 674868.2 |
| writer | simulation_continue_batch_64 | 5 | 320 | 0.54030 | 0.10850 | 0.14750 | 0.14750 | 0.14750 | 592263.6 |
| writer | snapshot_capture | 1 | 1 | 0.85080 | 0.85080 | 0.85080 | 0.85080 | 0.85080 | 1175.4 |
| writer | snapshot_serialize | 1 | 1 | 30.48280 | 30.48280 | 30.48280 | 30.48280 | 30.48280 | 32.8 |
| writer | structure_bind_place | 157 | 20000 | 1.66920 | 0.00710 | 0.03510 | 0.05700 | 0.06880 | 11981787.7 |
| reader | file_read | 1 | 1 | 0.80260 | 0.80260 | 0.80260 | 0.80260 | 0.80260 | 1246.0 |
| reader | simulation_continue_batch_64 | 5 | 320 | 0.64540 | 0.10350 | 0.25770 | 0.25770 | 0.25770 | 495816.5 |
| reader | snapshot_deserialize | 1 | 1 | 27.67380 | 27.67380 | 27.67380 | 27.67380 | 27.67380 | 36.1 |
| reader | snapshot_restore | 1 | 1 | 4.07350 | 4.07350 | 4.07350 | 4.07350 | 4.07350 | 245.5 |

### resident-10000 · repetición 2

Productor PID 18376 y lector PID 23596. Directorio `$LAB\benchmark-results\rep-2\resident-10000`.

| Proceso | Métrica | N | Operaciones | Total | p50 | p95 | p99 | Máx. | Ops/s |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| writer | create_ids | 157 | 5000 | 0.00740 | 0.00000 | 0.00010 | 0.00010 | 0.00010 | 675675675.7 |
| writer | file_write_flush | 1 | 1 | 6.86370 | 6.86370 | 6.86370 | 6.86370 | 6.86370 | 145.7 |
| writer | knowledge_learn | 157 | 30000 | 3.59820 | 0.01280 | 0.03000 | 0.33410 | 0.50650 | 8337502.1 |
| writer | materialize_members | 157 | 5000 | 1.81500 | 0.01290 | 0.02390 | 0.02650 | 0.02960 | 2754820.9 |
| writer | query_knowledge_project_find | 30 | 1920 | 0.30420 | 0.01000 | 0.01120 | 0.01130 | 0.01130 | 6311637.1 |
| writer | query_relations | 30 | 3840 | 0.27770 | 0.00920 | 0.00960 | 0.00980 | 0.00980 | 13827871.8 |
| writer | query_structure | 30 | 7680 | 0.29890 | 0.01000 | 0.01070 | 0.01070 | 0.01070 | 25694212.1 |
| writer | relation_insert | 157 | 20000 | 0.53680 | 0.00200 | 0.00610 | 0.04310 | 0.08240 | 37257824.1 |
| writer | simulation_batch_64 | 30 | 1920 | 2.83610 | 0.09480 | 0.11830 | 0.12470 | 0.12470 | 676986.0 |
| writer | simulation_continue_batch_64 | 5 | 320 | 0.58000 | 0.11300 | 0.15260 | 0.15260 | 0.15260 | 551724.1 |
| writer | snapshot_capture | 1 | 1 | 0.87500 | 0.87500 | 0.87500 | 0.87500 | 0.87500 | 1142.9 |
| writer | snapshot_serialize | 1 | 1 | 30.44480 | 30.44480 | 30.44480 | 30.44480 | 30.44480 | 32.8 |
| writer | structure_bind_place | 157 | 20000 | 1.63830 | 0.00700 | 0.03250 | 0.05170 | 0.05700 | 12207776.4 |
| reader | file_read | 1 | 1 | 0.86020 | 0.86020 | 0.86020 | 0.86020 | 0.86020 | 1162.5 |
| reader | simulation_continue_batch_64 | 5 | 320 | 0.53900 | 0.09060 | 0.18980 | 0.18980 | 0.18980 | 593692.0 |
| reader | snapshot_deserialize | 1 | 1 | 26.60890 | 26.60890 | 26.60890 | 26.60890 | 26.60890 | 37.6 |
| reader | snapshot_restore | 1 | 1 | 3.80340 | 3.80340 | 3.80340 | 3.80340 | 3.80340 | 262.9 |

### resident-100000 · repetición 1

Productor PID 468 y lector PID 27036. Directorio `$LAB\benchmark-results\rep-1\resident-100000`.

| Proceso | Métrica | N | Operaciones | Total | p50 | p95 | p99 | Máx. | Ops/s |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| writer | create_ids | 1563 | 50000 | 0.06530 | 0.00000 | 0.00010 | 0.00010 | 0.00010 | 765696784.1 |
| writer | file_write_flush | 1 | 1 | 21.73380 | 21.73380 | 21.73380 | 21.73380 | 21.73380 | 46.0 |
| writer | knowledge_learn | 1563 | 300000 | 37.62760 | 0.01490 | 0.03330 | 0.05180 | 3.89760 | 7972871.0 |
| writer | materialize_members | 1563 | 50000 | 24.69740 | 0.00530 | 0.10530 | 0.17470 | 0.20820 | 2024504.6 |
| writer | query_knowledge_project_find | 30 | 1920 | 1.26660 | 0.04080 | 0.05530 | 0.06930 | 0.06930 | 1515869.3 |
| writer | query_relations | 30 | 3840 | 0.67760 | 0.02200 | 0.02780 | 0.03600 | 0.03600 | 5667060.2 |
| writer | query_structure | 30 | 7680 | 0.65270 | 0.02110 | 0.02720 | 0.03160 | 0.03160 | 11766508.3 |
| writer | relation_insert | 1563 | 200000 | 6.67300 | 0.00310 | 0.00530 | 0.01240 | 0.59620 | 29971527.0 |
| writer | simulation_batch_64 | 30 | 1920 | 74.35530 | 2.38340 | 3.24130 | 3.38700 | 3.38700 | 25822.0 |
| writer | simulation_continue_batch_64 | 5 | 320 | 16.06740 | 3.16130 | 3.66220 | 3.66220 | 3.66220 | 19916.1 |
| writer | snapshot_capture | 1 | 1 | 10.51990 | 10.51990 | 10.51990 | 10.51990 | 10.51990 | 95.1 |
| writer | snapshot_serialize | 1 | 1 | 302.37580 | 302.37580 | 302.37580 | 302.37580 | 302.37580 | 3.3 |
| writer | structure_bind_place | 1563 | 200000 | 17.03410 | 0.00720 | 0.02340 | 0.05600 | 0.82930 | 11741154.5 |
| reader | file_read | 1 | 1 | 10.26930 | 10.26930 | 10.26930 | 10.26930 | 10.26930 | 97.4 |
| reader | simulation_continue_batch_64 | 5 | 320 | 15.20000 | 3.05730 | 3.55290 | 3.55290 | 3.55290 | 21052.6 |
| reader | snapshot_deserialize | 1 | 1 | 277.84660 | 277.84660 | 277.84660 | 277.84660 | 277.84660 | 3.6 |
| reader | snapshot_restore | 1 | 1 | 53.00650 | 53.00650 | 53.00650 | 53.00650 | 53.00650 | 18.9 |

### resident-100000 · repetición 2

Productor PID 13556 y lector PID 9244. Directorio `$LAB\benchmark-results\rep-2\resident-100000`.

| Proceso | Métrica | N | Operaciones | Total | p50 | p95 | p99 | Máx. | Ops/s |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| writer | create_ids | 1563 | 50000 | 0.06790 | 0.00000 | 0.00010 | 0.00010 | 0.00010 | 736377025.0 |
| writer | file_write_flush | 1 | 1 | 22.00180 | 22.00180 | 22.00180 | 22.00180 | 22.00180 | 45.5 |
| writer | knowledge_learn | 1563 | 300000 | 39.67920 | 0.01540 | 0.04010 | 0.09350 | 3.98750 | 7560636.3 |
| writer | materialize_members | 1563 | 50000 | 14.29680 | 0.00660 | 0.02570 | 0.04940 | 0.13140 | 3497286.1 |
| writer | query_knowledge_project_find | 30 | 1920 | 0.93130 | 0.02860 | 0.03400 | 0.07470 | 0.07470 | 2061634.3 |
| writer | query_relations | 30 | 3840 | 0.62120 | 0.02050 | 0.02370 | 0.02370 | 0.02370 | 6181584.0 |
| writer | query_structure | 30 | 7680 | 0.60560 | 0.01990 | 0.02290 | 0.02470 | 0.02470 | 12681638.0 |
| writer | relation_insert | 1563 | 200000 | 5.82070 | 0.00280 | 0.00390 | 0.00810 | 0.47930 | 34360128.5 |
| writer | simulation_batch_64 | 30 | 1920 | 71.93440 | 2.20670 | 3.22960 | 3.46680 | 3.46680 | 26691.0 |
| writer | simulation_continue_batch_64 | 5 | 320 | 13.14550 | 2.59770 | 3.02390 | 3.02390 | 3.02390 | 24342.9 |
| writer | snapshot_capture | 1 | 1 | 10.32190 | 10.32190 | 10.32190 | 10.32190 | 10.32190 | 96.9 |
| writer | snapshot_serialize | 1 | 1 | 292.19980 | 292.19980 | 292.19980 | 292.19980 | 292.19980 | 3.4 |
| writer | structure_bind_place | 1563 | 200000 | 16.90240 | 0.00660 | 0.02730 | 0.07750 | 0.76120 | 11832639.2 |
| reader | file_read | 1 | 1 | 9.95390 | 9.95390 | 9.95390 | 9.95390 | 9.95390 | 100.5 |
| reader | simulation_continue_batch_64 | 5 | 320 | 13.76040 | 2.60440 | 3.55120 | 3.55120 | 3.55120 | 23255.1 |
| reader | snapshot_deserialize | 1 | 1 | 274.57710 | 274.57710 | 274.57710 | 274.57710 | 274.57710 | 3.6 |
| reader | snapshot_restore | 1 | 1 | 44.57500 | 44.57500 | 44.57500 | 44.57500 | 44.57500 | 22.4 |

### latent-1000000 · repetición 1

Productor PID 27588 y lector PID 25576. Directorio `$LAB\benchmark-results\rep-1\latent-1000000`.

| Proceso | Métrica | N | Operaciones | Total | p50 | p95 | p99 | Máx. | Ops/s |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| writer | file_write_flush | 1 | 1 | 4.90090 | 4.90090 | 4.90090 | 4.90090 | 4.90090 | 204.0 |
| writer | latent_create_declare_bind | 1 | 1 | 0.00190 | 0.00190 | 0.00190 | 0.00190 | 0.00190 | 526315.8 |
| writer | latent_materialize_probe | 1 | 256 | 0.00060 | 0.00060 | 0.00060 | 0.00060 | 0.00060 | 426666666.7 |
| writer | query_latent | 30 | 1920 | 0.01680 | 0.00060 | 0.00060 | 0.00070 | 0.00070 | 114285714.3 |
| writer | snapshot_capture | 1 | 1 | 0.00430 | 0.00430 | 0.00430 | 0.00430 | 0.00430 | 232558.1 |
| writer | snapshot_serialize | 1 | 1 | 0.00580 | 0.00580 | 0.00580 | 0.00580 | 0.00580 | 172413.8 |
| reader | file_read | 1 | 1 | 0.06380 | 0.06380 | 0.06380 | 0.06380 | 0.06380 | 15674.0 |
| reader | latent_materialize_probe | 1 | 256 | 0.00050 | 0.00050 | 0.00050 | 0.00050 | 0.00050 | 512000000.0 |
| reader | snapshot_deserialize | 1 | 1 | 0.00960 | 0.00960 | 0.00960 | 0.00960 | 0.00960 | 104166.7 |
| reader | snapshot_restore | 1 | 1 | 0.00180 | 0.00180 | 0.00180 | 0.00180 | 0.00180 | 555555.6 |

### latent-1000000 · repetición 2

Productor PID 23696 y lector PID 26560. Directorio `$LAB\benchmark-results\rep-2\latent-1000000`.

| Proceso | Métrica | N | Operaciones | Total | p50 | p95 | p99 | Máx. | Ops/s |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| writer | file_write_flush | 1 | 1 | 5.79390 | 5.79390 | 5.79390 | 5.79390 | 5.79390 | 172.6 |
| writer | latent_create_declare_bind | 1 | 1 | 0.00170 | 0.00170 | 0.00170 | 0.00170 | 0.00170 | 588235.3 |
| writer | latent_materialize_probe | 1 | 256 | 0.00540 | 0.00540 | 0.00540 | 0.00540 | 0.00540 | 47407407.4 |
| writer | query_latent | 30 | 1920 | 0.01500 | 0.00050 | 0.00050 | 0.00060 | 0.00060 | 128000000.0 |
| writer | snapshot_capture | 1 | 1 | 0.00440 | 0.00440 | 0.00440 | 0.00440 | 0.00440 | 227272.7 |
| writer | snapshot_serialize | 1 | 1 | 0.00530 | 0.00530 | 0.00530 | 0.00530 | 0.00530 | 188679.2 |
| reader | file_read | 1 | 1 | 0.06530 | 0.06530 | 0.06530 | 0.06530 | 0.06530 | 15313.9 |
| reader | latent_materialize_probe | 1 | 256 | 0.00050 | 0.00050 | 0.00050 | 0.00050 | 0.00050 | 512000000.0 |
| reader | snapshot_deserialize | 1 | 1 | 0.00920 | 0.00920 | 0.00920 | 0.00920 | 0.00920 | 108695.7 |
| reader | snapshot_restore | 1 | 1 | 0.00190 | 0.00190 | 0.00190 | 0.00190 | 0.00190 | 526315.8 |

### timeline-4096 · repetición 1

Productor PID 25736 y lector PID 23340. Directorio `$LAB\benchmark-results\rep-1\timeline-4096`.

| Proceso | Métrica | N | Operaciones | Total | p50 | p95 | p99 | Máx. | Ops/s |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| writer | file_write_flush | 1 | 1 | 2.52560 | 2.52560 | 2.52560 | 2.52560 | 2.52560 | 395.9 |
| writer | snapshot_capture | 1 | 1 | 0.02430 | 0.02430 | 0.02430 | 0.02430 | 0.02430 | 41152.3 |
| writer | snapshot_serialize | 1 | 1 | 7.49610 | 7.49610 | 7.49610 | 7.49610 | 7.49610 | 133.4 |
| writer | timeline_advance_64 | 59 | 3776 | 7.14740 | 0.12240 | 0.16280 | 0.16740 | 0.16740 | 528304.0 |
| writer | timeline_schedule_64 | 59 | 3776 | 0.24890 | 0.00190 | 0.02860 | 0.05130 | 0.05130 | 15170751.3 |
| reader | file_read | 1 | 1 | 0.15430 | 0.15430 | 0.15430 | 0.15430 | 0.15430 | 6480.9 |
| reader | snapshot_deserialize | 1 | 1 | 7.29130 | 7.29130 | 7.29130 | 7.29130 | 7.29130 | 137.1 |
| reader | snapshot_restore | 1 | 1 | 4.43930 | 4.43930 | 4.43930 | 4.43930 | 4.43930 | 225.3 |
| reader | timeline_continue_one_call | 1 | 1856 | 2.44390 | 2.44390 | 2.44390 | 2.44390 | 2.44390 | 759441.9 |

### timeline-4096 · repetición 2

Productor PID 19512 y lector PID 21172. Directorio `$LAB\benchmark-results\rep-2\timeline-4096`.

| Proceso | Métrica | N | Operaciones | Total | p50 | p95 | p99 | Máx. | Ops/s |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| writer | file_write_flush | 1 | 1 | 2.63890 | 2.63890 | 2.63890 | 2.63890 | 2.63890 | 378.9 |
| writer | snapshot_capture | 1 | 1 | 0.03140 | 0.03140 | 0.03140 | 0.03140 | 0.03140 | 31847.1 |
| writer | snapshot_serialize | 1 | 1 | 8.28060 | 8.28060 | 8.28060 | 8.28060 | 8.28060 | 120.8 |
| writer | timeline_advance_64 | 59 | 3776 | 7.72870 | 0.12770 | 0.19740 | 0.23890 | 0.23890 | 488568.6 |
| writer | timeline_schedule_64 | 59 | 3776 | 0.27390 | 0.00180 | 0.02880 | 0.05660 | 0.05660 | 13786053.3 |
| reader | file_read | 1 | 1 | 0.16970 | 0.16970 | 0.16970 | 0.16970 | 0.16970 | 5892.8 |
| reader | snapshot_deserialize | 1 | 1 | 7.07300 | 7.07300 | 7.07300 | 7.07300 | 7.07300 | 141.4 |
| reader | snapshot_restore | 1 | 1 | 3.81030 | 3.81030 | 3.81030 | 3.81030 | 3.81030 | 262.4 |
| reader | timeline_continue_one_call | 1 | 1856 | 2.68670 | 2.68670 | 2.68670 | 2.68670 | 2.68670 | 690810.3 |
