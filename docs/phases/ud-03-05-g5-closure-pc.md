# UD-03.05 — Acta G5 de certificación física PC/headless
14/12/2026. Dirección Técnica por delegación del propietario.

**G5 RATIFICADA, P01–P24 PASS en el alcance acreditado CoreRPG PC/headless, perfil integrado indexado de referencia de 10.000 individuos. C07 físico PASS.** Cierre administrativo sujeto a incorporación del acta en main y CI correspondiente. No se certifica el videojuego ni 30k completos ni autonomía simultánea.

## Procedencia, integridad y alcance de auditoría

- Motor base G4 `c034730d53efe26069d458d2195303858fec9089`; ejecutor Cloud `d1dbc9c2a63f358b05a5213669098e92ce063f7b`; ejecutor físico congelado `160ea8b7e5d5bf0e92de6f964baf790f8aeeea6b`, árbol declarado `970b6d2f80eede9ac3244e554838d39573698e04`; cabecera precertificada `a793060265a12b892b7f130ba193268cc3dbc4ae`. [PR #70](https://github.com/robdor80/CoreRPG/pull/70), [precertificación](ud-03-05-g5-precertification.md), [dictamen Cloud](https://github.com/robdor80/CoreRPG/pull/70#issuecomment-7689562862).
- ZIP original recibido y auditado directamente: `CoreRPG-UD-03.05-G5-MSI.zip`, 282609 bytes, SHA-256 `b920c14a5f66ee6a7dc7b4b117ba82b42771ac32491da3841ede6a90962671d9`. 20 entradas sin duplicados, CRC correcto, cobertura exacta y 19/19 SHA-256 recalculados. SHA-256 del manifiesto `8b0d78fa041bd72f61ed0a95ca7a894f5448ac0cf1dcfc829c5a6c7f16354c60`, summary.json `304443756613ca3e9cf16384b6d0ff2773fd1f94fc5877d47098d784101d848c`. ZIP original conservado en MSI y conversación, no publicado en GitHub; se versiona acta derivada sin rutas personales. Puede incorporarse la evidencia original por vía autorizada sin repetir ensayo.
- Identidad del ejecutor y árboles de motor coinciden con expediente Cloud y guía. Se contrastaron ocho SHA-256 de fuentes del checkout físico frente al SHA Git congelado: CMakeLists, benchmark.cpp, metrics.hpp, run_g5.py, check_body.py, check_social.py, summarize.py coinciden tras conversión LF→CRLF; windows_metrics.hpp histórico coincide en bytes sin conversión. Diff de PR precertificada sin src/include; sin modificación funcional. Huella declarada binario MSVC `31dd76725d0286eab59f48ac1f4f79cf0846782b05dcf9be5c6b22d0232c9fb8`, binario no incluido; no recompilación independiente ni contraste exhaustivo de todas las fuentes.
- Entorno según metadata/logs: MSI Raider GE78 HX 14VGG, i9-14900HX, 32 GiB instalados, 32 lógicos, Windows 11 Pro build 26300, MSVC 19.51.36256.0 x64 Release, SDK 10.0.26100.0, CMake 4.4.3, Python 3.12.14, NVMe Samsung local, corriente, Equilibrado, afinidad por defecto, sin UE5, protecciones conservadas. RAM disponible declarada al inicio 20895120 KiB (~19,93 GiB); captura del runner 20789296 KiB (~19,83 GiB), carga instantánea declarada 22%, temperatura N/D. No afirmar coexistencia UE5 ni temperatura estable.
- Recalculados directamente de CSV 9140 filas (2187/3631/3322), 115 agrupaciones y 1265 campos derivados de resumen, sin discrepancias. Cuantiles por rango superior, p99 máximo de 40/30 muestras. Guardado suma captura+serialización+write+FlushFileBuffers por muestra; carga suma readback+restore cacheados. Working set pico incremental respecto a base del proceso, private commit incremental máximo muestreado distinto. No prueba de disco frío ni corte eléctrico.

## Resultado físico
Tiempos ms, RAM MiB. Comparar por perfil/operación, no atribuir causalidad a un componente del hardware.

| Perfil | Avance p95/p99 | Guardar p95/p99 | Cargar p95/p99 | Pico RAM incremental | Archivo normal B |
|---|---:|---:|---:|---:|---:|
| 1k profundo | 0,5038 / 0,5287 | 57,4457 / 59,1798 | 129,1440 / 134,3140 | 82,73828125 | 7597351 |
| 10k integrado | 0,3231 / 0,3513 | 162,8889 / 164,7626 | 382,0098 / 383,8235 | 227,3984375 | 21718701 |
| 10k control social | 0,5324 / 0,6230 | 144,9948 / 147,7533 | 340,1658 / 347,3556 | 200,19140625 | 19162525 |

| C07 a 10k integrado | Observado | Límite | Dictamen |
|---|---:|---:|---|
| Avance 64 p95 | 0,3231 ms | 10 ms | PASS |
| Avance 64 p99 | 0,3513 ms | 25 ms | PASS |
| Pico incremental working set | 227,3984375 MiB | 256 MiB | PASS |
| Guardado durable p95 | 162,8889 ms | 3000 ms | PASS |
| Carga p95 | 382,0098 ms | 3000 ms | PASS |
| Archivo normal / bajo presión | 21718701 / 21776997 B | 64 MiB efectivos (128 MiB referencia) | PASS |
| Sección tipada | 15987703 B antes de nuevas reservas | 16777216 B | PASS |

Cruces indexados 64 p95/p99: 1k 0,0434/0,0822 ms; 10k 0,0623/0,0693 ms. Prefijo 1k 95,8086/96,5794 ms, 10k 298,4601/310,2670 ms. Compromiso privado incremental muestreado 1k 61,13671875 MiB, 10k 166,515625 MiB. Las métricas de CPU corta en Windows pueden ser cero por resolución. Las cuotas tipada/agenda/orígenes/raíz 16/16/32/64 MiB respetadas en todas las filas auditadas. RAM: margen 28,6015625 MiB respecto a objetivo 256, no límite físico de RAM. Tipado: 721225 B de margen mínimo con reservas en lotes válidos; 347 pares adicionales admitidos y 1823 B libres al siguiente rechazo. 1k 11091571 B margen, 4916 pares, 539 B libres; control 10k 1611645 B, 740 pares, 133 B libres.

## Equivalencia y regresión acumulada
- Contrastadas huellas de la concatenación canónica de todos los campos lógicos CSV (excluidos únicamente los campos de medidas de proceso, FNV-1a 64): 1k `48b9717e784179dc`, 10k `aa216098077b65a8`, control `184c06bae36c59b5`. Coinciden con G5 Cloud; 1k y 10k coinciden además con ambas series G4. Las seis huellas SHA-256 registradas de persistencia normal/presión en tres logs coinciden con sus correspondientes logs Cloud; no se dispone de archivos binarios de campaña ni se hizo intercambio directo. 44 lotes y 44 tandas de 64 cruces por escala B4, 2816 cruces, 40 lotes válidos; control social sin B4. 10k 84259 episodios, 41250 valoraciones, 19999 objetivos, 10000 perfiles B4, 40000 celdas, 10001 anclas. No confundir IDs emitidos con individuos.
- CI de cabecera precertificada: [rama](https://github.com/robdor80/CoreRPG/actions/runs/49223610503) y [PR](https://github.com/robdor80/CoreRPG/actions/runs/49223617851) 12/12, 92 focales por trabajo verificados en logs PR, 668 Core-only, 789 integración Linux, Windows 788 + 1 SKIP histórico de permisos; ambos perfiles ASan/UBSan PASS. [Smoke nativo Windows](https://github.com/robdor80/CoreRPG/actions/runs/49223617850) 1/1 PASS. Matriz P01–P24, contrafactual A/B/A, privacidad, persistencia, reservas y fallos conservados de precertificación. No repetir toda la suite en MSI: banco físico ejecutado Core-only Release con BUILD_TESTING=OFF; pruebas funcionales acreditadas en CI.
- G5 Cloud 10k 1,009338/2,774070 ms, guardar/cargar p95 237,295652/548,904690 ms, pico 238,76171875 MiB; mismo perfil lógico y cargos. MSI reduce tiempo en estas operaciones, no inferir causalidad del hardware. 1k avance p95 físico superior a Cloud pero dentro de referencia. Se conserva anomalía histórica 1k I4 36,157005 ms pared y 0,836 ms CPU sin causa demostrada; no reproducida en G5. 30k completo rechazado en G4 por exceso 4833 B; alternativa parcial fuera de objetivos RAM/carga; no certificada, no repetida.

## Resolución y transferencias
G0–G5 y P01–P24 ratificados exclusivamente en el alcance acreditado. C07 físico PASS a 10k Core/headless con perfil indexado. Sin subsanación, sin modificar límites, codec o motor. Autorizar integración de acta y cierre administrativo tras CI. No declarar UDA08 productiva, 30k completos, UI/UE/HOST, Android, multiproyecto integrado, intercambio directo SO, disco frío ni actividad autónoma simultánea. .06 requiere orden propia tras cierre administrativo; estudiar 16→32 MiB provisional con compatibilidad, presupuesto conjunto y deuda trazada a .07, no modificar automáticamente. Incorporar en apertura la [PR #71 de relaciones interpersonales y declaración institucional](https://github.com/robdor80/CoreRPG/pull/71); .07 retención/segmentación, historia biográfica, ciclo vital y revisión de cuotas; .08 integración y certificación. INV14/14.01 completa permanece pendiente.
