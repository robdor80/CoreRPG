# INV-02 — Stanford y Google: Generative Agents

Fecha de inventario: 2026-11-30. **Archivo documental: recuperados los dos originales independientes, publicados íntegramente y verificados por identidad de blob Git.** Investigación documental realizada; no certificación técnica ni autorización de implementación.

## Inventario definitivo de esta entrega

| Documento | Estado y procedencia |
|---|---|
| [01_Informe_original_conversacion.md](01_Informe_original_conversacion.md) | Transcripción del informe visible, 12 apartados; fuentes, ejemplos, arquitectura, memoria, algoritmo y datos del simulador ilustrativo, relaciones, comparativas, niveles cognitivos, T01–T12, pruebas propuestas, riesgos y conclusiones. Visualizaciones convertidas a Markdown, no copia byte a byte del original interactivo. |
| [02_Transferencia_fragmentos_originales.md](02_Transferencia_fragmentos_originales.md) | Fragmentos visibles de las respuestas de transferencia y preparación de encargos, con cortes marcados; límites I2 y coordinación UD. |
| [03_Comunicado_tecnico_CoreRPG.md](03_Comunicado_tecnico_CoreRPG.md) | Texto del comunicado original para CoreRPG, seis apartados. |
| [INV-02_Diseno_implementable_Cognicion_CoreRPG_v1.md](INV-02_Diseno_implementable_Cognicion_CoreRPG_v1.md) | Original v1.0 recuperado por el propietario; especificación candidata, algoritmos, estructuras, 18 pruebas COG. |
| [INV-02_Prompts_Codex_por_fase_v1.md](INV-02_Prompts_Codex_por_fase_v1.md) | Original v1.0 recuperado por el propietario; bloque común y once encargos por fase. No ejecutar todavía. |
| README.md | Inventario, procedencia, carencias y enlaces. |

Conversación fuente: I+D «INV-02 -- Stanford y Google», 30/11/2026. Los ejemplos y fórmulas ilustrativos no son mediciones de CoreRPG ni resultados certificados del simulador. No se ejecutó el simulador ni un banco C++ nuevo en esta investigación. No se usa Codex para el archivo.

## Recuperación de los originales independientes — 30/11/2026

Los dos originales que faltaban en la PR #22 fueron recuperados y adjuntados por el propietario, y confirmados por dirección técnica de CoreRPG. Se publican sin reconstrucción ni modificación de su contenido. Huellas Git de los adjuntos cotejadas con los blobs de GitHub:

| Archivo | Git blob SHA-1 |
|---|---|
| INV-02_Diseno_implementable_Cognicion_CoreRPG_v1.md | `8eb6776e6acb485620c63cc43b16317ef2c09dbd` |
| INV-02_Prompts_Codex_por_fase_v1.md | `439d228cfe35e31619e200849b48e96b25c5e0db` |

Los originales conservan el estado histórico de su redacción; la PR #20 y su candidato I2 ya fueron fusionados y certificados en PC, según el [control maestro](../../control/ud-id-control-maestro.md). Las PR #21 y #22 también están fusionadas. No se actualizan los textos originales: el contrato UD-02, la planificación vigente y las puertas de certificación prevalecen al ejecutar los encargos. I3 sigue su alcance aprobado; los prompts son propuestas, no autorizaciones.

Carencias residuales: continuaciones de respuestas truncadas, imágenes/componentes interactivos originales, localizadores internos de citas y revisiones exactas de todos los ficheros Python consultados no recuperados. Se conservan el contenido técnico visible, los datos de las visualizaciones y ahora ambos Markdown originales independientes. No se certifica recuperación byte a byte de la interfaz de conversación ni auditoría exhaustiva de terceros. Los fragmentos anteriores se mantienen como registro histórico de recuperación.

## Fuentes originales y código

- [Park et al. — Generative Agents: Interactive Simulacra of Human Behavior (2023)](https://arxiv.org/abs/2304.03442) y [texto HTML](https://arxiv.org/html/2304.03442).
- [Repositorio de los autores](https://github.com/joonspk-research/generative_agents).
- [Google Research](https://research.google/pubs/generative-agents-interactive-simulacra-of-human-behavior/).
- [Generative Agent Simulations of 1,000 People (2024)](https://arxiv.org/abs/2411.10109), [repositorio](https://github.com/StanfordHCI/genagents), [Stanford HAI](https://hai.stanford.edu/policy/simulating-human-behavior-with-ai-agents).
- [Presentación técnica](https://www.youtube.com/watch?v=HPHwN5ZxF98).

La lista de archivos Python identificados y sus funciones está en el informe. No se incorpora código de terceros ni se afirma auditar una revisión íntegra de sus repositorios.

## Transferencia y coordinación sin duplicar PR #21

- [PR #21](https://github.com/robdor80/CoreRPG/pull/21), fusionada (merge `d341edac5c024e6c88d72eda1f4bce5efc498c28`).
- [Registro maestro — decisiones INV-01/02](https://github.com/robdor80/CoreRPG/blob/d69456ebcd4c5d8b858674a5e8198fd39d83db20/docs/control/ud-id-control-maestro.md).
- [Diseño de transferencia existente](https://github.com/robdor80/CoreRPG/blob/d69456ebcd4c5d8b858674a5e8198fd39d83db20/docs/proposals/inv-01-02-dwarf-fortress-implementation-design.md): modelos, algoritmos de referencia, estructuras, persistencia, riesgos, experimentos propuestos, gates y encargos Codex coordinados. Es documentación coordinada existente; no se duplica.
- [Roadmap de coordinación](https://github.com/robdor80/CoreRPG/blob/d69456ebcd4c5d8b858674a5e8198fd39d83db20/docs/roadmap.md).

Fases principales: UD-03.05 (psicología, memoria, relaciones y reflexión), UD-03.06 (objetivos, decisiones y planificación); previsión de extensibilidad en I3 sin ampliar su alcance. Dependencias .03/.04/.07/.08 y HOST UD-04 según UD-02 y registro maestro. El contrato normativo prevalece sobre toda propuesta de I+D.

Archivo inicial en [PR #22](https://github.com/robdor80/CoreRPG/pull/22), fusionada. Recuperación posterior en rama documental `docs/inv-02-reconstruccion-cognicion`, desde main posterior a #21 y #22. Sin modificaciones de código funcional, contratos, pins ni oráculos. Sin Codex. Fusión pendiente de autorización de dirección.
