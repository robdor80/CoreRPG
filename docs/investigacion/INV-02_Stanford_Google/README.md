# INV-02 — Stanford y Google: Generative Agents

Fecha de inventario: 2026-11-30. Estado: investigación recibida y evaluada favorablemente por CoreRPG; recuperación del texto íntegro pendiente. Este archivo no es el informe técnico original.

## Procedencia y recuperación

Conversación I+D «INV-02 -- Stanford y Google», 30/11/2026. Recuperar la investigación técnica completa, su comunicado de transferencia, referencias de código, experimentos propuestos y diseños sin reemplazar el original por una síntesis. No se ha localizado un Markdown independiente en el repositorio durante la recuperación inicial.

Los registros de la conversación identifican propuestas INV02-T01 a INV02-T12 y niveles cognitivos 0–3. Sus definiciones completas deben recuperarse del original; este inventario no las reconstruye ni certifica.

## Fuentes originales identificadas en INV-00

- [Park et al. — Generative Agents: Interactive Simulacra of Human Behavior (arXiv:2304.03442)](https://arxiv.org/abs/2304.03442).
- [Repositorio público de los autores](https://github.com/joonspk-research/generative_agents).
- [Google Research — ficha de publicación](https://research.google/pubs/generative-agents-interactive-simulacra-of-human-behavior/).

El registro de la conversación menciona los archivos associative_memory.py, retrieve.py, reflect.py, plan.py, scratch.py, perceive.py, persona.py, spatial_memory.py, converse.py y reverie.py. Pendiente recuperar las rutas exactas, revisión de código, análisis y evidencias originales. La lista de arriba no se presenta como bibliografía exhaustiva verificada en esta PR.

## Transferencia y coordinación

- [Registro maestro — decisiones INV-01/02](https://github.com/robdor80/CoreRPG/blob/d69456ebcd4c5d8b858674a5e8198fd39d83db20/docs/control/ud-id-control-maestro.md).
- [Diseño de transferencia existente](https://github.com/robdor80/CoreRPG/blob/d69456ebcd4c5d8b858674a5e8198fd39d83db20/docs/proposals/inv-01-02-dwarf-fortress-implementation-design.md).
- [PR #21](https://github.com/robdor80/CoreRPG/pull/21).

Las fases principalmente relacionadas son UD-03.05 (psicología, memoria, relaciones y reflexión), UD-03.06 (objetivos, decisiones y planificación) y las comprobaciones de extensibilidad de I3, según dirección. Consultar el registro para las dependencias de .04/.07 y HOST UD-04. No anticipar implementaciones de psicología en I3 ni crear arquitectura paralela.

## Pendientes documentales

Recuperar informe original íntegro, análisis de memoria y recuperación, reflexión, planificación, autonomía, información social, costes y límites; comparación con CoreRPG, propuestas T01–T12, experimentos, riesgos y encargos. Conservar fechas, fuentes y revisión de código. No declarar experimentos ejecutados, resultados ni fórmulas sin evidencia recuperada. Incorporar decisiones por referencia al control maestro, bajo dirección de CoreRPG.
