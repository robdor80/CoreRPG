# INV-15 — Conciliación B06, evidencia y fuentes
11/12/2026. **Lectura documental focal, sin pruebas ejecutadas.**

## Matriz ST001–ST018
Fuente primaria interna: [plan B06](https://github.com/robdor80/Videojuego_StarTrek/blob/main/proyecto/docs/roadmap/procedural_science_technology_discovery_plan_v0.1.md) y [contrato B06](https://github.com/robdor80/Videojuego_StarTrek/blob/main/sistemas/universe/generation/science_technology_discovery_reference_contract_v0.1.json).

| ID | Referencia B06 ya documentada | Diferencial INV-15, no implementado |
|---|---|---|
| ST001 | Core única autoridad; HOST/UE/IA no escriben WorldState | Generador de propuestas sin autoridad |
| ST002 | Contexto/era y ausencia de progreso predeterminado | Espacio tipado de candidatos por pack |
| ST003 | Identidad, versiones, semillas | Hash de diseño y semilla de experimento |
| ST004 | Instituciones, investigadores, permisos | Selección autónoma de equipo/proyecto |
| ST005 | Sujeto/fenómeno preexistente | Oportunidad por evento observado |
| ST006 | Instrumento, calibración, recursos | Selección de prueba factible |
| ST007 | Procedencia de observaciones | Recibos de experimentos y dependencias |
| ST008 | Hipótesis rivales y contradicción | Revisión de creencias, falsación y retractación |
| ST009 | Coste finito | Competencia por agenda y presupuesto |
| ST010 | Revisión independiente | Distinguir independencia de fuentes vs personas |
| ST011 | Evaluación institucional y seguridad | Puertas de aprobación por alcance |
| ST012 | Ingeniería y compatibilidad de era | Recombinación acotada de diseños tipados |
| ST013 | Astillero, presupuesto, tiempo, nave | Prototipo/obra y consumos efectivos |
| ST014 | Ensayo, activación, difusión | Adopción por instalación y competencia |
| ST015 | Crédito compartido y legado | Contribución verificable, disputa y sucesión |
| ST016 | Proyección de conocimiento y clearance | Enseñanza, comprensión y difusión gradual |
| ST017 | Replay, LOD, migración, aislamiento | Agenda selectiva y restauración a mitad |
| ST018 | CI y límite de referencia | Protocolos diferenciales sin certificación |

**Límite decisivo:** el contrato B06 dice `REFERENCE_ADAPTER_NOT_CORERPG_RUNTIME`; sus entradas `facts`, `allocations` y `authorities` son **preaceptadas en fixture**, no atestadas por Core real. Sus operaciones `start/observe/validate/review/engineer/order_refit/complete_refit/trial/recognize/share` son eventos aportados; **no** planificación autónoma de NPC. El contrato reconoce explícitamente ausencia de persistencia runtime, integración HOST/UE5, astilleros efectivos y sensores reales. Por tanto INV-15 reutiliza el protocolo causal y sus rechazos, pero no puede afirmar que el motor científico exista.

## Contraste con Core: límite de esta lectura
La orden exige cotejar ADR-0004/0005, RFC-0001, contratos, código y evidencias Core, más adaptador, fixture, pruebas y acta B06. **Esta entrega todavía no acredita una inspección línea a línea de todos ellos.** No se infiere que una capacidad esté implementada sólo por existir un contrato o una planificación UD. La frontera propuesta es Core dueño de hechos/tiempo/identidad/recibos/inventario/autoridad; packs dueños de reglas científicas; HOST proyecta y valida comandos según contrato real. Cualquier API concreta queda pendiente de verificación.

## Bibliografía de partida: qué sustenta y qué no
- **King et al., Nature 2004**, DOI https://doi.org/10.1038/nature02236. Robot Scientist: automatización de hipótesis/experimentos **en dominio restringido**, no creatividad científica general. Tipo: **D** (referencia bibliográfica; artículo completo no cotejado en esta entrega).
- **Langley et al., Scientific Discovery (1987)**, https://mitpress.mit.edu/9780262620525/scientific-discovery/ . BACON: reconstrucción computacional de patrones/leyes en espacios representados; no motor libre de física. Tipo **D** (referencia bibliográfica).
- **Settles, Active Learning Literature Survey (2009)**, https://burrsettles.com/pub/settles.activelearning.pdf . Selección de observaciones informativas; supone oráculo/modelo y costes que el pack debe concretar. Tipo **D** (referencia bibliográfica).
- **Pearl, Causality (2009)**, https://doi.org/10.1017/CBO9780511803161 . Modelos causales y distinción observación/intervención; no obliga a integrar inferencia causal completa. Tipo **D** (referencia bibliográfica).
- **Rogers, Diffusion of Innovations, 5ª ed. (2003)**. Difusión/adopción no instantánea; no especifica permisos o recursos de un juego. Tipo **D** (referencia bibliográfica).
- **B06 plan y contrato**: fuentes primarias internas leídas para esta entrega, tipo **D**. Las propuestas de algoritmos y límites son **P**; la extrapolación de principios a juegos es **I**. No se afirma acceso al código propietario de RimWorld, Civilization, Stellaris o Factorio.

**Leyenda:** D=documentado en fuente consultada; I=inferencia; H=hipótesis pendiente de prueba; P=propuesta de diseño. Las fuentes científicas externas anteriores son puntos de partida, **no contraste independiente exhaustivo**. No hay benchmarks, experimentos ni métricas verificadas en esta entrega.
