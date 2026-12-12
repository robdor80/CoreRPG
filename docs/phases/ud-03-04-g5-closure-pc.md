# UD-03.04 — Acta G5 de certificación física PC/headless
Fecha 2026-12-12. Dirección Técnica por delegación del propietario.

**G5 PASS en alcance Core PC/headless con perfil indexado de referencia. P01–P24 ratificados en el alcance acreditado. C07 físico indexado PASS; barrido completo FAIL en latencia a 10k, conservado como alternativa funcional y fuera del perfil de rendimiento certificado.** No se rebajan umbrales. Cierre administrativo sujeto a incorporación del acta en main y CI correspondiente.

## Identidad, procedencia y custodia
Motor I4 definitivo `a3227ce69947b84cab32fe2ca6cb66decea3ece3`; merge `dfb1df03f06bad12bd835e4ea60ef7d40e6c7fed`; base congelada `e3071769432f3baeafb5ea5006f1fb98d3620e15`. Checkout físico `40505f85340fc8239e6bcb3d4902cad28ae21596`, árbol `13ca2a964e60696b5304aeda5c0540b5ed413eca`. [PR #63](https://github.com/robdor80/CoreRPG/pull/63). Diff desde base exclusivamente adaptador Windows, workflow smoke y expediente; ningún cambio de motor. SHA256 de run.py y windows_metrics.hpp de la revisión cotejados con el ZIP: 3d725a5f272aa6f7832ce079ed122e685a064d82618940b83abb40ce6a117d35 y 184007dfcec2eb0f5594a0a714a80e4709fe50fd635fac6f35e38ece03e80654. Identidades declaradas de fuentes generadas y ejecutables conservadas en summary.json; no recompilación independiente.

ZIP recibido y auditado directamente: CoreRPG-G5-MSI.zip, 118391 bytes, SHA-256 `92c53bb657d0a4d62fb6fa0ed5cda21987b639dc696a32ab86bc067d02dad558`. 81 entradas, CRC correcto, 80/80 hashes individuales recalculados, cobertura exacta del manifiesto. SHA-256 de SHA256SUMS `4095d4d60a4b3ef695e2ce352ba17ab7da929c18837ba192dcf90a5ae4797fec`; summary.json `6ce64da47fa98798f1c693dc6707552a4d4ded7568cefef8db712da11fdfc134`. Se versiona esta acta y una matriz derivada de los 37 escenarios. El ZIP binario original se conserva en MSI y en la conversación de entrega; no transferido al repositorio por el conector. No confundir matriz derivada con datos crudos íntegros. Puede incorporarse el mismo ZIP posteriormente sin repetir ensayos; verificar SHA exacto.

Recalculados 5939 filas, 269 agrupaciones escenario/fase, 3125 campos de resumen (incluyendo cuantiles, subseries de 64, throughput, máximos y conteos): cero discrepancias. Cuantiles por rango superior; p99 es máximo si n=32. No mezclar restore de 32 unidades, invalidación global de una orden, salto sin eventos o referencia discreta con latencia de lote de avance de 64.

Entorno acreditado por ZIP: Windows build 26300, Intel Core i9-14900HX 24 núcleos/32 lógicos, Visual Studio 18 2026 MSVC x64 Release 19.51.36256.0, 4 warmups, 32 muestras principales, semillas 3401/3404, afinidad no fijada, plan Equilibrado. Según informe de ejecución: MSI Raider GE78 HX 14VGG conectado a corriente, SSD NVMe local, Python 3.10.11 x64. Campos de sistema/disco incompletos en environment.txt; registro adicional mencionado no incluido en ZIP, no verificado independientemente. E/S durable con FlushFileBuffers, carga posiblemente en caché OS, no prueba de corte eléctrico ni publicación HOST.

[CI smoke](https://github.com/robdor80/CoreRPG/actions/runs/48999935049) 1/1 PASS, [CI PR](https://github.com/robdor80/CoreRPG/actions/runs/48999935069) y [CI push](https://github.com/robdor80/CoreRPG/actions/runs/48999931792) 6/6 PASS cada una verificadas en la revisión exacta. Posfusión I1–I4 y documentales 48/48; [precertificación](ud-03-04-g5-precertification.md). Suite I4 reportada 697/697. P01–P23 conservan actas G1–G4; UDA04 Core y UDA05 exclusivamente fixture Core. History v1 rechazo temprano de v5/v6/v7. No nuevos ensayos nativos de consumidores.

## Resultados C07 físicos
Lotes de avance comparables de 64 unidades; p95/p99 máximos por perfil. RAM de cargas tipadas, máximo archivo del perfil, E/S v7 tipada máxima. Tiempos ms, RAM y archivos MiB.
| Residentes | Perfil | p95 / p99 | Pico RAM tipado | Archivo máx. | Guardar / cargar máx. | Dictamen |
|---:|---|---:|---:|---:|---:|---|
| 1000 | indexado | 0,2249 / 0,2274 | 48,480 | 3,035 | 22,8016 / 42,8670 | informativo |
| 10000 | indexado | 0,2326 / 0,2368 | 56,371 | 3,619 | 29,7171 / 48,4590 | PASS |
| 10000 | barrido | 37,0173 / 37,5647 | 55,379 | 3,619 | 34,8029 / 56,9234 | FAIL latencia |
| 30000 | indexado | 0,2358 / 0,2411 | 74,258 | 6,075 (v6) | 47,6047 / 95,8017 | informativo |
| 30000 | barrido | 111,8111 / 116,4538 (v4) | 71,441 | 4,916 | 49,3007 / 80,0139 | informativo |

Corrección de alcance del resumen de Codex: incluyendo reservas neutrales v7, pico/archivo/E/S máximos del conjunto sin barrido: 1k 65,227 MiB / 4,077 MiB / 33,0218 y 45,3201 ms; 10k 65,285 MiB / 4,077 MiB / 29,7171 y 52,5172 ms; 30k conserva 74,258 MiB / 6,075 MiB / 47,6047 y 95,8017 ms. Los 65,285 MiB son incremento de pico working set, no RAM total del juego. Todos los archivos por debajo de 64 MiB efectivos de codec.

| Referencia C07 a 10k | Peor perfil indexado/neutral relevante | Umbral | Resultado |
|---|---:|---:|---|
| p95 / p99 avance 64 | 0,2326 / 0,2368 ms | 10 / 25 ms | PASS |
| Pico incremental RAM | 65,285 MiB | 256 MiB | PASS |
| Archivo máximo | 4275376 bytes (4,077 MiB) | 128 MiB y límite efectivo 64 MiB | PASS |
| Guardado durable máximo | 29,7171 ms | 3000 ms | PASS |
| Carga durable máxima | 52,5172 ms | 3000 ms | PASS |

Comparación homogénea v7 checkpoint tipado p95 índice/barrido 10k 0,2326/37,0173 ms (~159x), 30k 0,2358/106,3120 ms (~451x). Índice v7 0,2249→0,2358 ms p95 al multiplicar por 30 residentes (~4,85%): carga fija de 64 checkpoints sintéticos, no 30k NPC trabajando simultáneamente. Barrido v4/v5 10k p95 35,9575/35,4361 ms y p99 36,9906/36,0440 ms, ambos FAIL. No comparar máximos de fases distintas como si fueran speedup de una misma operación.

## Integridad funcional y seguimiento
- Digests v4/v5 ordinario y restore coinciden entre índice y barrido cuando ensayados (10k/30k); referencia discreta temporal ordinaria e indexada 10k: 11972017903994739942. Hashes finales de checkpoint v7 coinciden en índice/barrido 10k y 30k: `100ca9c9a37a7bbd045df7e6fde0756695591b6d00581cb39bee034b73a7b100` y `4f6135dfe8cd707a7a54814387a371784cb11e2291f88397d512930333a86fb8`. Restauración durable con igualdad canónica comprobada en ejecutor; archivos de checkpoint temporales retirados por éste según informe, no forman parte del ZIP.
- v5 restore índice 10k p95/p99 15,6537/16,6976 ms; 30k 48,1544/48,1606. v6 restore 10k 21,6160/22,0107; 30k 66,2393/66,5501. R-I3-01: no se reproduce en MSI la cola histórica Cloud 228,24/281,14 ms; entornos no comparables, causa histórica no demostrada. A-I3-01: coste transitorio histórico preservado; candidato cumple objetivos, sin atribución causal de parche en MSI. Pico v6 cruces ordinarios 10k p99 0,0336 ms. Invalidación global 30k 5,2658/5,2822 ms, una orden, no equipararla a lote de 64.
- Salto anual 525600 ticks sin fronteras vencidas a 1k/10k/30k: cero evaluaciones y asignaciones; latencia próxima a resolución del reloj. No equivale a simular un año de actividades completas. 10k terminales y reservas compartidas aprobados según invariantes del banco. No repetir 100k/1M por decisión del propietario; evidencia Cloud histórica conservada.
- Barrido O(N) inadecuado como ruta de alto volumen. Mantener alternativa correcta y validación íntegra; perfiles deben declarar proyecciones exactas y versionadas. Fallback legítimo implica presupuesto/continuación y diagnóstico, no garantía C07 ni omisión de validación. Si un futuro pack necesita barrido frecuente o cambian las cargas, reabrir medición en .07/.08. No optimizar ahora.

## Resolución
Se ratifica G5 y P24 físico exclusivamente en alcance Core PC/headless, perfil indexado de referencia. Se autoriza integración documental y cierre UD-03.04 tras CI. Se difieren UDA10, escala cognitiva, políticas de fidelidad .07, Android/ARM64 físico, UI HOST <=2ms, integración de producto, pins, ABI, History tipado, segmentación y certificación integral .08. El motor de dominio aún no está construido: entidades de fixture no equivalen a NPC completos. No nueva ejecución física, Codex ni cambios de motor o umbrales. UD-03.05 requiere encargo propio después del cierre administrativo.
