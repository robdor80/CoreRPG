# INV-06 — Crusader Kings III
2026-12-02 — Entrega documental inicial ampliada, revisión independiente pendiente. No cierre científico ni implementación. Base main 3788a019e2968266f675491183276dac7f707396. ChatGPT sin Codex.

## Inventario
- [01_Informe_integral.md](01_Informe_integral.md): análisis A–L y transferencia de mecanismos.
- [02_Fuentes_evidencia.md](02_Fuentes_evidencia.md): fuentes consultadas, trazabilidad y límites.
- [03_Arquitectura_y_algoritmos.md](03_Arquitectura_y_algoritmos.md): modelos, pseudocódigo, memoria, rendimiento y persistencia.
- [04_Contraste_CoreRPG.md](04_Contraste_CoreRPG.md): auditoría estática focalizada, comparativa, matriz UD y conflictos.
- [05_Fichas_transferencia.md](05_Fichas_transferencia.md): 18 fichas CK01–CK18, prioridades, dependencias, costes y criterios.
- [06_Experimentos_riesgos_decisiones.md](06_Experimentos_riesgos_decisiones.md): 20 protocolos pendientes y recomendaciones.
- Este README.
## Comunicación urgente
P0: reserva de coherencia de admisión por hogares/genealogía/puestos (.03), calendario por acción y suscripción selectiva (.04), snapshots de lectura y commit determinista (.04; paralelismo efectivo posterior), representación dispersa y retención con referencias (.03/.04/.05/.07), frontera de fisiología/obligaciones (.03/.04), catálogo declarativo acotado y costes de consultas. No son cambios aprobados. DD187 (2025) y DD6 By God Alone (2026) son evidencia primaria de prácticas de optimización; no acreditan equivalencia temporal ni 100k en CoreRPG.
No modificar control maestro, contratos, código, pins ni oráculos. INV-04 consultada en PR #31, no en main; INV-11.01 referenciada por control y #26; revisión íntegra de ambas y extracción vanilla pendientes. No se ejecutó CK3 ni se midió CoreRPG. No fusionar sin autorización.

## Ampliación exhaustiva autorizada — 02/12/2026
Conservación: entrega inicial e303fe470e5fc73bd4f20a9bfbe125673f720d2b, PR #37 (CI inicial success; 6/6 comunicado por dirección). Los informes 01/03 no se modifican; 02/04/05/06 y este README conservan su contenido original y añaden anexos. No nueva rama/PR ni fusión.
- [07_Ampliacion_exhaustiva.md](07_Ampliacion_exhaustiva.md): herencia, genética configurable, fisiología, psicología, redes y carrera institucional.
- [08_Rendimiento_CK16_CK17_CK18.md](08_Rendimiento_CK16_CK17_CK18.md): actualización mínima, opinión bajo demanda, prefiltrado, readset, agenda, persistencia y banco común.
- [09_Definiciones_modding_y_procedencia.md](09_Definiciones_modding_y_procedencia.md): 11 documentos de wiki fijados por SHA/blob, fuentes históricas, campos reales, limitaciones y protocolo vanilla.
- [10_Diferencias_sinergias_y_puertas.md](10_Diferencias_sinergias_y_puertas.md): resumen diferencial, contraste INV-11.01/SHD/X4/RW y puertas de alcance mínimo.
- Anexos en 02 (S21–35), 04 (matriz UD revisada), 05 (CK01–18 refinadas; CK19/20 nuevas), 06 (E21–32 y riesgos R13–20). Total 20 fichas, 35 grupos de fuentes incluyendo referencias reiteradas, 32 protocolos pendientes.
Prioridad: CK03/16 — no programar cada variación de opinión si basta fórmula exacta; CK09/18 — prefiltrar antes de score, cache sólo si compensa; CK17 — semántica serial/ronda, readset completo y commit ordenado, hilos sólo tras benchmark; CK19 — separar origen hereditario, expresión y desarrollo con perfil mínimo; CK20 P3 sin ruta crítica. CK08 política institucional de permisos/ausencias, no atribuirla a CK3. Unificación con INV11.01 (informe localizado y consultado en #26); sin segundo scheduler ni planificador.
No se ejecutó juego, benchmark, Codex o extracción vanilla. Fuentes de genética discrepantes, ausencia de C++ propietario y de archivo específico gobierno en revisión consultada, no auditoría integral de todos los repositorios o conferencias. No afirmar resultados experimentales. Investigación documental ampliada pendiente de segunda auditoría; código/contratos/pins/oráculos/control maestro intactos. Fusión no autorizada.
