# UD-03.07 · I1.P01.6 — Ejecución focal, regresión y entrega de P01

Fecha 29/12/2026, Europe/Madrid. Orden expresa del propietario: P01.6 exclusivamente. PGAD v1.0, [D08](ud-03-07-i0-d08-acceptance.md), [P01.2 §6](ud-03-07-i1-p01-2-contract.md), [P01.5](ud-03-07-i1-p01-5-fixtures.md). PR #85 abierta en borrador. BASE main `afc9d7c727723ed6d67a330c80747de0bbc6042b`; P01.4 funcional ratificado `0cdf5604e44fbefabea5a0d9bf6808ba3bd78bd3`; fuente y pruebas de ejecución `c6d1d7923175d15b09d0ca2c0a18efd02e2646ba`, [acta P01.5](https://github.com/robdor80/CoreRPG/pull/85#issuecomment-8193798664). Delta de entrega: evidencias, documentación y ajuste exclusivo de descubrimiento MSVC. No modificaciones funcionales, de wire, oráculos, presupuestos, tolerancias, workflow o parámetros de ejecución de tests. No se inicia P02 ni G1.

## 1. Ejecución autorizada

Se recompila el ejecutor focal GCC 14.2 C++20 −O1 −DNDEBUG enlazando con biblioteca del HEAD funcional ratificado, cuya huella coincide con P01.5. Verificación de huellas de fuente, inventario y evidencia P01.5 PASS. Se utiliza un directorio de trabajo aislado y se ejecuta una vez la secuencia acumulativa. No se recompila el motor local, porque el binario previamente fingerprinted permanece intacto y las seis compilaciones ordinarias exactas se acreditan con CI. No se sustituye CI por esta ejecución focal.

| Control | Resultado real |
|---|---|
| Ejecutor C++ CoreVitalSource completo | PASS: TIME19, TIME20, fuente temporal y de dominio, perfil/manifiesto/sello, cruces, orden/recibos, capacidad, restauración, H1 nativa activo/inactivo |
| TIME20 restore en proceso nuevo | PASS |
| Oráculo binario independiente | 11 líneas PASS, incluida cadena/custodia y delta de hechos de los cuatro casos REV-04 y las dos variantes P01.5 |
| Tabla vital y escritores legados | 50 comparaciones y 14 transiciones PASS; cercado, terminal mixto, replay y restore |
| TIME17/18 | Transcript byte a byte idéntico al histórico |
| H1 | 13 escenarios de preflight, 33 frames, CSV histórico idéntico, 33 negativas lector anterior / CRC, oráculo y writer PASS |
| Recuperación multiproceso | 11 escenarios bond, autoridad histórica y revocación: PASS |
| Inventario y reproducción | 129/129 entradas originales byte a byte: 61 REV-03 (incluidas las 11 históricas/regresión), 40 REV-04 y 28 P01.5. Manifiestos internos verificados por inventario. No duplicar ZIP de fixtures |
| Catálogo P01.5 | 15 familias: 13 PASS_FOCAL y 2 REFERENCE_ONLY, con trazabilidad D08 y puerta restante por fila |

El primer intento de ejecutar la parte H1 se interrumpió en el arnés local al no existir el subdirectorio `frames` del directorio nuevo (FileNotFoundError al escribir un fixture, no una aserción). Se creó el directorio, se retomó exclusivamente desde ese punto y el resto de la secuencia terminó con código 0. Se conservan ambos logs. Reproductor incluye mkdir previo y compara todos los miembros con sus originales; el reproductor consolidado fue comprobado sintácticamente, sus comandos constitutivos ejecutados por separado y su comparación independiente ejecutada. Sin ocultar ni reinterpretar un fallo funcional.

## 2. CI y P2 CORE-P01-MSVC-DISCOVERY

La matriz exacta de P01.5 ya finalizada se recuperó por HEAD y se revisaron las 12 conclusiones, los pasos Build/Test y los logs de los 12 trabajos. [Push #852](https://github.com/robdor80/CoreRPG/actions/runs/52570456329) · [PR #853](https://github.com/robdor80/CoreRPG/actions/runs/52570470003). 6/6 PASS en cada una; tres trabajos de 926 y tres de 805 por flujo, 5.193 ejecuciones por flujo (10.386 con ambos, no casos únicos). En cada trabajo constan LifecycleFences, CoreVitalSource, IndependentVitalRecovery, CoreVitalOracle y los seis tests de proceso/autoridad PASS. Los cuatro trabajos MSVC completaron Build y Test sin error de descubrimiento. I5/I6 históricos skipped por alcance, no PASS inventado. [CSV](../evidence/ud-03-07-i1/p01-6/ci-p01-5.csv) y [extractos](../evidence/ud-03-07-i1/p01-6/ci-p01-5-excerpts.log) incluyen referencias de job y resultados originales.

P2: se recuperó el [job histórico fallido 162157295258](https://github.com/robdor80/CoreRPG/actions/runs/52421189463/job/162157295258) que identificó Data el 29/12. CMake GoogleTestAddTests terminó el descubrimiento de `corerpg_action_allocation_tests.exe` por timeout de 5 s; el proceso ya había emitido nombres de pruebas. No es una aserción de motor. El mismo HEAD histórico tuvo PR verde y el HEAD vigente no reproduce el error, pero la incidencia real de infraestructura justifica una prevención estrictamente localizada. En `tests/CMakeLists.txt` se configura `DISCOVERY_TIMEOUT 30` **solo para ese ejecutable y solo MSVC**; otros descubrimientos, el comando de ejecutor, pruebas, límites de ejecución y criterios funcionales quedan idénticos. No se ignoran errores ni se añade reintento automático. El cambio no constituye prueba de que cualquier futuro timeout sea imposible. [Extracto histórico](../evidence/ud-03-07-i1/p01-6/msvc-discovery-historical.log).

Nuevo HEAD de publicación: el acta de entrega fijará el SHA. **CI del nuevo HEAD pendiente al preparar esta documentación**; la matriz anterior demuestra regresión del mismo código funcional, pero no sustituye la comprobación de la modificación de infraestructura. Se conservarán las CI automáticas ordinarias, sin lanzar otra campaña manual. P2 mitigado en el candidato; cierre sujeto a Build/Test MSVC y matriz nueva verdes. La eventual ratificación corresponde al Control Maestro.

## 3. Alcance y transferencia

P01.6 ejecuta únicamente comprobaciones focales previstas por P01.2/P01.5, no el oráculo integral de G1. [Resultados por familia](../evidence/ud-03-07-i1/p01-6/results.csv) preserva las 15 familias y los estados de referencia; ningún ID D08 global se declara PASS por asociación. La matriz histórica conserva 131 filas, estados y hashes, sin promoción de pendientes. Profiling/bancos C07/D05, privacidad diferencial C08 y tolerancias previas, causa común multisujeto con H1 y asiento independiente, cruce/END simultáneos, oportunidad social viable, altas/nacimiento/migración/multihijo, consecuencias P06, custodia durable y fallos de CURRENT/ACK, escala, persistencia segmentada, regresión P35 y reservas R1–R5 permanecen en puertas originales G1–G6. Sin certificar rendimiento ni producto, no MSI ni Codex, no fusión. P01.6 está entregada para verificación CI y ratificación parcial, sin declarar cerrado G1; P02–P06 permanecen pendientes. Auditoría independiente Data integral I1/G1 obligatoria tras su entrega, conforme D08/PGAD; no duplicar REV-01–04 de P01.4 ni solicitar una auditoría de un acta.

## 4. Evidencias

[Logs locales](../evidence/ud-03-07-i1/p01-6/local-logs.zip) · [129 reproducciones](../evidence/ud-03-07-i1/p01-6/reproduced.csv) · [Comandos](../evidence/ud-03-07-i1/p01-6/reproduce.sh) · [Comparador](../evidence/ud-03-07-i1/p01-6/verify-reproduced.py) · [Entorno](../evidence/ud-03-07-i1/p01-6/environment.txt) · [Huellas](../evidence/ud-03-07-i1/p01-6/SHA256SUMS). Los extractos de CI no son logs completos: los originales permanecen en GitHub Actions en los jobs citados.
