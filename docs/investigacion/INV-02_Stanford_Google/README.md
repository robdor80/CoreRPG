# INV-02 — Stanford y Google: Generative Agents

Fecha de inventario: 2026-11-30. **Archivo parcial: informe de conversación recuperado y publicado, dos ficheros originales independientes no recuperados.** Investigación documental realizada; no certificación técnica ni autorización de implementación.

## Inventario definitivo de esta entrega

| Documento | Estado y procedencia |
|---|---|
| [01_Informe_original_conversacion.md](01_Informe_original_conversacion.md) | Transcripción del informe visible, 12 apartados; fuentes, ejemplos, arquitectura, memoria, algoritmo y datos del simulador ilustrativo, relaciones, comparativas, niveles cognitivos, T01–T12, pruebas propuestas, riesgos y conclusiones. Visualizaciones convertidas a Markdown, no copia byte a byte del original interactivo. |
| [02_Transferencia_fragmentos_originales.md](02_Transferencia_fragmentos_originales.md) | Fragmentos visibles de las respuestas de transferencia y preparación de encargos, con cortes marcados; límites I2 y coordinación UD. |
| [03_Comunicado_tecnico_CoreRPG.md](03_Comunicado_tecnico_CoreRPG.md) | Texto del comunicado original para CoreRPG, seis apartados. |
| README.md | Inventario, procedencia, carencias y enlaces. |

Conversación fuente: I+D «INV-02 -- Stanford y Google», 30/11/2026. Los ejemplos y fórmulas ilustrativos no son mediciones de CoreRPG ni resultados certificados del simulador. No se ejecutó el simulador ni un banco C++ nuevo en esta investigación. No se usa Codex para el archivo.

## Originales no recuperados

- `INV-02_Diseno_implementable_Cognicion_CoreRPG_v1.md`: anunciado como especificación de aproximadamente 5.000 palabras, estructuras, pseudocódigo, persistencia, rendimiento y 18 pruebas. No se dispone del archivo ni se ha verificado su creación.
- `INV-02_Prompts_Codex_por_fase_v1.md`: anunciado como once encargos por fase. No se dispone del archivo ni se ha verificado su creación.
- Continuaciones de las respuestas truncadas, imágenes y componentes interactivos originales, localizadores internos de citas y revisiones exactas de todos los ficheros Python consultados no recuperados. Se conserva el contenido técnico visible y los datos de las visualizaciones; no se afirma recuperar los binarios o el diseño visual exacto.

Búsqueda realizada en archivos del entorno, biblioteca y contexto de conversación. No se encontraron los dos Markdown independientes. Si se recuperan después, incorporar los originales sin reemplazar esta evidencia ni presentar reconstrucciones como originales. No declarar completo el archivo de INV-02 mientras subsistan estas carencias.

## Fuentes originales y código

- [Park et al. — Generative Agents: Interactive Simulacra of Human Behavior (2023)](https://arxiv.org/abs/2304.03442) y [texto HTML](https://arxiv.org/html/2304.03442).
- [Repositorio de los autores](https://github.com/joonspk-research/generative_agents).
- [Google Research](https://research.google/pubs/generative-agents-interactive-simulacra-of-human-behavior/).
- [Generative Agent Simulations of 1,000 People (2024)](https://arxiv.org/abs/2411.10109), [repositorio](https://github.com/StanfordHCI/genagents), [Stanford HAI](https://hai.stanford.edu/policy/simulating-human-behavior-with-ai-agents).
- [Presentación técnica](https://www.youtube.com/watch?v=HPHwN5ZxF98).

La lista de archivos Python identificados y sus funciones está en el informe. No se incorpora código de terceros ni se afirma auditar una revisión íntegra de sus repositorios.

## Transferencia y coordinación sin duplicar PR #21

- [PR #21](https://github.com/robdor80/CoreRPG/pull/21), abierta Draft al comprobarla.
- [Registro maestro — decisiones INV-01/02](https://github.com/robdor80/CoreRPG/blob/d69456ebcd4c5d8b858674a5e8198fd39d83db20/docs/control/ud-id-control-maestro.md).
- [Diseño de transferencia existente](https://github.com/robdor80/CoreRPG/blob/d69456ebcd4c5d8b858674a5e8198fd39d83db20/docs/proposals/inv-01-02-dwarf-fortress-implementation-design.md): modelos, algoritmos de referencia, estructuras, persistencia, riesgos, experimentos propuestos, gates y encargos Codex coordinados. Es documentación existente, no los dos originales INV-02 perdidos.
- [Roadmap de coordinación](https://github.com/robdor80/CoreRPG/blob/d69456ebcd4c5d8b858674a5e8198fd39d83db20/docs/roadmap.md).

Fases principales: UD-03.05 (psicología, memoria, relaciones y reflexión), UD-03.06 (objetivos, decisiones y planificación); previsión de extensibilidad en I3 sin ampliar su alcance. Dependencias .03/.04/.07/.08 y HOST UD-04 según UD-02 y registro maestro. El contrato normativo prevalece sobre toda propuesta de I+D.

Publicación exclusiva en rama existente `docs/id-biblioteca-permanente`, [PR #22](https://github.com/robdor80/CoreRPG/pull/22), sin crear otra PR ni fusionar. No se modifican código funcional, contratos, pins ni oráculos. El archivo parcial debe ser evaluado por INV-00.
