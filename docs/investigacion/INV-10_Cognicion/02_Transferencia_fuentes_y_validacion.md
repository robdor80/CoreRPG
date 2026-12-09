# INV-10 — Ampliación cognitiva (B): fuentes, contraste, transferencia y validación

**Fecha:** 09/12/2026. **Estado:** investigación documental para auditoría; propuestas no autorizadas para implementar.  
**Original íntegro:** [INV-10-personalidad-identidad-conducta.md](../INV-10-personalidad-identidad-conducta.md).  
**Modelo conceptual completo:** [01_Arquitectura_inteligencia_aprendizaje.md](01_Arquitectura_inteligencia_aprendizaje.md).  
**Criterio de verificación:** enlace de fuente identificado y alcance declarado; sin pretender acceso al código propietario de videojuegos.

## 1. Registro de fuentes técnicas y científicas (R01–R21)

Convenciones: **[D]** descripción acreditada por documento primario/institucional; **[I]** extrapolación; **[P]** propuesta propia. Se distingue calidad de evidencia: **P1** publicación técnica/académica/autoría, **P2** documentación oficial de fabricante, **P3** preprint/prototipo, **P4** documento divulgativo o contextual. Un DOI/acceso bibliográfico acredita publicación, no lectura integral de cada experimento. Fuentes verificadas mediante búsqueda y contraste de títulos y resúmenes; profundidad desigual y sin replicación.

| ID | Fuente, enlace y tipo | Qué acredita y qué NO acredita |
|---|---|---|
| R01 | [OCDE, taxonomía de aptitudes cognitivas (2021)](https://www.oecd.org/en/publications/2021/11/ai-and-the-future-of-skills-volume-1_2f19d213/full-report/taxonomy-of-cognitive-abilities-and-measures-for-assessing-artificial-intelligence-and-robotics-capabilities_c2729d13.html) — P1 | CHC separa razonamiento fluido, conocimiento, memoria, procesamiento; **no** obliga a modelar toda la batería en juego. |
| R02 | [National Academies, Cognitive Aging (2015)](https://www.nationalacademies.org/read/21693/chapter/4) — P1 | Distinción capacidades fluidas/cristalizadas; envejecimiento no implica descenso uniforme ni trasladable directamente a criaturas ficticias. |
| R03 | [Metacognition and Confidence: A Review and Synthesis](https://doi.org/10.1146/annurev-psych-022423-032425) — P1 | Confianza y rendimiento son distinguibles; no ofrece calibración universal de NPC. |
| R04 | [Dill/Mark, Improving AI Decision Modeling Through Utility Theory, GDC](https://www.gdcvault.com/play/1012747/Improving-AI-Decision-Modeling-Through) — P1 | Curvas de respuesta y selección gradual; no define las ponderaciones de CoreRPG. |
| R05 | [Jeff Orkin, Three States and a Plan: The AI of F.E.A.R., GDC 2006](https://gdcvault.com/play/1013459/Three-States-and-a-Plan) — P1 | GOAP, A* para planificar acciones y replanificación de soldados en combate; no prueba un motor general de personalidad, memoria o aprendizaje. |
| R06 | [Ghallab/Nau/Traverso, HTN Representation and Planning (2025)](https://www.cambridge.org/core/books/abs/acting-planning-and-learning/htn-representation-and-planning/235F55B74A0CA86C9D8A9F0FEBDB313E) — P1 | Tareas jerárquicas y métodos; **adaptación al juego** propuesta. |
| R07 | [Rao y Georgeff, BDI Agents: From Theory to Practice (ICMAS 1995)](https://apice.unibo.it/bin/view/Publication/BdiIcmas95?language=en&mode=data) — P1 | Beliefs/Desires/Intentions como estados prácticos; no exige implementar una plataforma BDI formal completa. |
| R08 | [Colledanchise y Ögren, Behavior Trees in Robotics and AI (2017)](https://arxiv.org/abs/1709.00084) — P1/P3 | Árboles para selección/reactividad de tareas; no son por sí solos aprendizaje autónomo. |
| R09 | [Soar, sintaxis y producciones](https://soar.eecs.umich.edu/soar_manual/03_SyntaxOfSoarPrograms/) — P2 | Producciones y memoria de trabajo; su ejecución íntegra no es requisito. |
| R10 | [Aamodt y Plaza, Case-Based Reasoning (1994)](https://journals.sagepub.com/doi/10.3233/AIC-1994-7104) — P1 | Recuperar, reutilizar, revisar y retener experiencias; nuestra memoria CBR compacta es propuesta. |
| R11 | [Stanford Encyclopedia, Causal Models](https://plato.stanford.edu/entries/causal-models/) — P1 | Diferencia relación observada e intervención causal; no confundir correlación de alarmas con causa. |
| R12 | [Bayesian Networks: An Introduction (Wiley)](https://onlinelibrary.wiley.com/doi/book/10.1002/9780470684023) — P1 | Inferencia probabilística condicionada al modelo; requiere probabilidades y estructura justificadas. |
| R13 | [Soar, manual de arquitectura](https://soar.eecs.umich.edu/soar_manual/02_TheSoarArchitecture/) y [aprendizaje chunking](https://soar.eecs.umich.edu/soar_manual/04_ProceduralKnowledgeLearning/) — P2 | Memoria de trabajo, reglas, preferencias, aprendizaje procedural; no hay evidencia de beneficio coste para Core. |
| R14 | [ACT-R, institución CMU](https://act-r.psy.cmu.edu/) y [Anderson et al., Integrated Theory of the Mind](https://pubmed.ncbi.nlm.nih.gov/15482072/) — P1/P2 | Integración de módulos de memoria, percepción y metas; no es un plugin listo para 30k NPC. |
| R15 | [Ron Sun, CLARION: Extending Cognitive Modeling to Social Simulation](https://homepages.hass.rpi.edu/rsun/sun.clarion2005.pdf) — P1 | Sistemas explícitos e implícitos y motivación; inspirar separación sin importar arquitectura íntegra. |
| R16 | [Baars/Franklin, Global Workspace Theory and LIDA](https://pubmed.ncbi.nlm.nih.gov/17998071/) — P1 | Ciclos de atención y selección de contenidos; no justifica modelar conciencia de NPC. |
| R17 | [Sutton y Barto, Reinforcement Learning 2.ª edición (MIT Press)](https://mitpress.mit.edu/9780262039246/reinforcement-learning/) — P1 | Aprendizaje por recompensas; no implica que entrenar policies online sea adecuado a producción. |
| R18 | [Project Sid: Many-agent simulations toward AI civilization (2024)](https://arxiv.org/abs/2411.00114) — P3 | Arquitectura PIANO, modelos de otros agentes y especialización; simulaciones **>1000 excedieron capacidad y generaron agentes intermitentemente sin respuesta**; análisis cultural principal sobre **una** simulación de 500. No extrapolar escalabilidad ni reproducibilidad. |
| R19 | [Park et al., Generative Agents (2023)](https://arxiv.org/abs/2304.03442) — P1/P3 | Memoria, reflexión y planificación apoyadas en LLM; coste/fiabilidad de producción no probados para CoreRPG. |
| R20 | [Wang et al., Voyager (TMLR 2024)](https://mlanthology.org/tmlr/2024/wang2024tmlr-voyager/) y [arXiv](https://arxiv.org/abs/2305.16291) — P1 | Currículo de tareas, biblioteca de habilidades como código ejecutable y verificación iterativa basada en LLM; **Core no debe permitir ejecución de código generado por packs/LLM**, se transfiere solo concepto de biblioteca de procedimientos previamente autorizados. |
| R21 | [Georgeson y Child, Extreme AI Personality Engine, City University (2016; depósito 2019)](https://openaccess.city.ac.uk/id/eprint/21516/) y [documentación del fabricante](https://www.quantumtigergames.com/newAI.html) — P1/P2 | **Identificación resuelta**: Quantum Tiger Games, 30 facetas Five Factor, 39 respuestas en documentación del fabricante, adaptación durante partida y actitudes por individuo; no acredita inteligencia causal general, diagnóstico profesional ni aprendizaje de habilidades. |

### Precisión necesaria sobre Extreme AI
La v1 de INV-10 dejó Extreme AI como no identificado; **ese punto queda superado documentalmente sin modificar el original**. Hay una publicación atribuible a Georgeson y Child con origen en una tesis de personalidad y árboles de comportamiento. El fabricante afirma memoria actitudinal, evolución de perfiles y evaluación de respuestas; existe distinta profundidad de evidencia entre explicación académica y cifras comerciales. **No se ha comprado, ejecutado ni perfilado el motor.** No se propone incorporarlo como dependencia; aprovechar exclusivamente principios: facetas→reacciones, actitudes individualizadas, cambios más lentos en personalidad global y responsabilidad causal de experiencias. La «memoria de eventos» que la web del fabricante plantea como desarrollo futuro no debe darse por implementada por su simple mención.

## 2. Videojuegos y experimentos: evidencia específica, transferencia y límites

| Caso | Evidencia verificable | Mecanismo que interesa a CoreRPG | Límite/decisión |
|---|---|---|---|
| **F.E.A.R.** | [Orkin, GDC 2006](https://gdcvault.com/play/1013459/Three-States-and-a-Plan) | replanificar secuencias de acciones ante obstáculos, con A* y FSM mínima | [D] GOAP en combate; [P] búsqueda pequeña solo para problemas delimitados. No educación continua. |
| **The Sims 3** | [INV-10 original](../INV-10-personalidad-identidad-conducta.md) y [EA, producto](https://www.ea.com/games/the-sims/the-sims-3) | deseos/aspiraciones como generadores de oportunidades | [I] algoritmo interno exacto no verificado; no atribuir Utility AI concreto al producto. |
| **The Sims 4** | [EA, actualización autonomía 17/03/2026](https://www.ea.com/games/the-sims/the-sims-4/news/update-3-17-2026); [EA, 22/09/2026](https://www.ea.com/games/the-sims/the-sims-4/news/update-9-22-2026) | filtros por habilidad, rasgo y preferencia y correcciones de rutinas repetitivas | [D] comportamiento público y reglas mencionadas; no revelar ponderaciones internas inventadas. |
| **RimWorld** | [INV-03](../INV-03_RimWorld/01_Informe_tecnico_RimWorld.md) | necesidades y contextos; economía temporal | reutilizar estudio anterior, no suponer código de IA específico no citado. |
| **Dwarf Fortress** | [DFHack API](https://docs.dfhack.org/en/stable/docs/dev/Lua%20API.html), [INV-01](../INV-01_Dwarf_Fortress/INV-01_Dwarf_Fortress_Informe_Ampliado_2026-11-30.md) | atributos mentales, habilidades y personalidad diferenciadas, continuidad | [D] estructuras expuestas; no igualar datos estructurales a algoritmo cognitivo completo. |
| **Crusader Kings III** | [INV-06](../INV-06_Crusader_Kings_III/README.md) | consecuencias de actuar contra preferencias, rasgos y evolución vital | no equiparar estrés con inteligencia ni atribuir fórmula no publicada. |
| **Kenshi** | [INV-08](../INV-08_Kenshi/04_Arquitectura_y_validacion.md) | aprendizaje por práctica real, límites físicos y agenda | verificar concesión única de experiencia y causalidad, no extrapolar curvas exactas. |
| **Shadows of Doubt** | [INV-04](../INV-04_Shadows_of_Doubt/07_Autonomia_narrativa_y_arquitectura.md) | información, rutinas y evidencias situadas | «tiene pistas» ≠ «agente razona profundamente» sin verificación técnica. |
| **S.T.A.L.K.E.R. A-Life** | [entrevista al responsable Dmitriy Iassenev (2008)](https://www.gamedeveloper.com/game-platforms/interview-inside-the-ai-of-i-s-t-a-l-k-e-r-i-), [SDK: online/offline](https://sdk.stalker-game.com/en/index.php?title=Online_and_offline_alife) | simulación ligera offscreen, cambio de nivel, agendas/acción | [D] el modo offline omite animación/sonido e inventario fino. No demuestra sofisticación cognitiva de cada entidad. |
| **Fable clásico** | [análisis de guion original](https://grandtextauto.soe.ucsc.edu/2004/11/17/writing-fable-2/) | reacción social y reputación | solo evidencia contextual, no atribuir motor de IA cognitiva avanzado. |
| **Fable de Playground (aún no tomado como lanzamiento)** | [entrevista oficial Xbox Wire de 22/01/2026](https://news.xbox.com/en-us/2026/01/22/fable-interview-overview-details-developer-direct-2026/) | reputación dependiente de **testigos**, opiniones subjetivas, trabajos/rutinas y distancias | **prelanzamiento/declaraciones de desarrollo**, no certificación jugable ni confundirlo con Fable 2004. |
| **Creatures** | [Grand et al., Creatures Global Digital Ecosystem](https://pubmed.ncbi.nlm.nih.gov/10421678/) | red neuronal de cada Norn con aprendizaje hebbiano y modulación bioquímica | [D] investigación de vida artificial; [X] no copiar red/biología en motor multi-NPC base. |
| **Prom Week / Comme il Faut** | [McCoy et al., FDG 2013](https://www.fdg2013.org/program/papers/paper13_mccoy_etal.pdf) | reglas sociales y negociación con aceptación/rechazo | no equivale a planeador general ni prueba 30k individuos. |
| **Versu** | [Evans y Short, IEEE](https://doi.org/10.1109/TCIAIG.2013.2287297) | prácticas sociales, agentes eligen acción situada | costo de autoría; tomar patrones, no engine completo. |
| **Generative Agents** | [Park et al.](https://arxiv.org/abs/2304.03442) | experiencias→recuperación→reflexión→planes | el LLM está en el núcleo del prototipo, opuesto a dependencia cero requerida. |
| **Project Sid** | [Altera, arXiv 2024](https://arxiv.org/abs/2411.00114) | perfiles de otros agentes, metas sociales, reparto de roles, acción-awareness | 1000+ tiene problemas de servidor; pruebas puntuales y escalabilidad no homologables a CoreRPG. |
| **Voyager** | [Wang et al.](https://arxiv.org/abs/2305.16291) | biblioteca acumulativa y reevaluación tras fallos | genera/ejecuta código, mecanismo incompatible con packs declarativos; reutilizar planes aprobados. |
| **Extreme AI** | [Georgeson y Child](https://openaccess.city.ac.uk/id/eprint/21516/) | personalidad y actitud dependiente de interlocutor | personalidad adaptativa no es cognición/planificación general. |

**Lectura crítica transversal [I]:** los comportamientos convincentes de videojuegos no prueban una sola arquitectura interna ni equivalencia entre personalidad y aptitud. **Qué copiar** son relaciones causales y principios de diseño; **qué no copiar**: código propietario supuesto, benchmarks de marketing, complejidad investigadora completa o claims de escala extrapolados.

## 3. Mapa de transferencia a UD — propuesta NO normativa

Fuente de verdad del reparto: [anexo de control maestro UD](../../control/ud-roadmap-id-transfer.md), [control de I+D](../../control/ud-id-control-maestro.md). Se respeta la descomposición aprobada/candidata y la prioridad de las implementaciones activas. No se toca la PR #53.

| Incremento existente | Contenido candidato de INV-10 (sin modificar alcance ya ratificado) | Entradas y salida conceptual | Prioridad y puerta |
|---|---|---|---|
| **UD-03.05 I1** | cinco aptitudes de cognición compactas, motivaciones separadas, personalidad estable y capacidad de aprendizaje; cultura/especie parametrizadas por pack | identidad+perfil → parámetros consultables para decisiones | **Prioritaria**, auditar contra perfil y capacidad fisiológica INV-14 |
| **UD-03.05 I2** | conocimientos, memoria, creencias falibles, procedencia, hipótesis, casos, experiencia, cambios con fuente | observación autorizada + eventos → estado epistémico trazable | **Prioritaria**, no duplicar Knowledge/ObserverView |
| **UD-03.05 I3** | percepción de terceros, confianza por dominio, habilidades sociales, relaciones dirigidas y evidencia de desempeño de otros | informes/encuentros → creencias de primer orden, sin telepatía | **Prioritaria**, hereda INV-09 |
| **UD-03.06 I1** | evaluación de problemas, causas, alternativas y riesgos; Utility + filtros autoritativos, calibración e intención BDI ligera | creencias/recursos → objetivo/acción candidata | **Prioritaria**, depende .04/.05 |
| **UD-03.06 I2** | práctica profesional, aprendizaje acreditado, ocio/rutinas, mentoría, conversaciones semánticas y procedimientos simples | eventos de práctica → conocimiento/habilidad/casos | **Prioritaria**, no duplicar agenda ni eventos |
| **UD-03.06 I3** | profesión, credenciales, experiencia, expedientes y permisos; cooperación y mando/delegación | tareas de organización → reparto y evaluaciones observadas | **Prioritaria**, autoridad no se deduce de inteligencia |
| **UD-03.06 I6** | iniciativa, deseos frente a compromisos, objetivos propios/hitos, HTN simple y escalado al superior | oportunidad/orden → meta activa y plan con vencimiento | **Prioritaria**, respetar descomposición vigente |
| **UD-03.06 I7** | diagnóstico ante fracaso, replanificación por información nueva, recuperación tras interrupción y GOAP local opcional | plan inválido → revisión acotada o renuncia segura | **Recomendable** GOAP tras vertical mínima |
| **UD-03.07** | niveles cognitivos, límites de memoria/casos, índices dispersos, actualización selectiva, continuidad y persistencia | estado reducido ↔ detalle activado coherente | **Prioritaria** para escalabilidad |
| **UD-03.08** | escenarios integrados: equipos, conocimiento parcial, aprendizaje, observador pasivo, carga/replay, desempeño | trazas y métricas repetibles | **Prioritaria** como puerta de aceptación |
| **HOST** | gestos, expresividad, feedback de hipótesis y expedientes autorizados; LLM local/remoto únicamente optativo | evento semántico/vista filtrada → diálogo/renderizado | **Recomendable**, no Core→3D |

**UD-03.04 (solo dependencia):** agenda, hechos, tiempo, vencimientos, reservas e interrupciones. INV-10 **no introduce una segunda agenda** ni altera su contrato, aceptación G1 o la PR #53.

**Core/Pack/HOST:** Core conserva identidad lógica, hechos, permisos, decisiones y resultados; pack declara especialidades, métodos, umbrales de riesgo, especies y reglas de organización; HOST muestra y escucha. **No** incluir Starfleet ni medicina de ficción como subsistemas universales. Los Content Packs siguen sin ejecutar scripts ni código no confiable dentro de Core.

### Paquete conceptual mínimo a ratificar (no tareas nuevas autorizadas)
1. Diccionario de tipos: AptitudeProfile, BeliefEvidence, CognitiveCase, GoalCommitment, ProblemHypothesis y SkillEvidence como conceptos, **NO tipos C++ aprobados**.
2. Una vertical jugable multiproyecto: evento con información parcial → consulta/reparación/colaboración → verificación → experiencia acreditada → persistencia/replay.
3. Observabilidad: traza causal de «por qué eligió», con derivación de vista autorizada para jugador y diagnóstico privilegiado solo para desarrollo.
4. Escala: activar deliberación cuando cambia problema u oportunidad, no cada frame; no materializar personaje 3D para mantener causalidad.

## 4. Validación experimental: reutilizar X1–X4 de la PR #55

Los **64 protocolos E01–E64 de INV-09 siguen sin ejecutarse**; los cuatro X1–X4 iniciales también. Esta ampliación **reformula variables y medidas de los mismos cuatro X**, no crea un laboratorio nuevo ni incrementa el número de protocolos. Antes de ejecutar, Control Maestro deberá aprobar el conjunto mínimo, datasets, umbrales observables y hardware de referencia. Los criterios de invariantes de seguridad/determinismo son exactos; las métricas de calidad y rendimiento tienen **umbrales por preregistrar**, nunca inventados.

| Protocolo existente | Escenario y variables controladas | Métricas y aceptación conceptual | Fallos que invalidan |
|---|---|---|---|
| **X1 Perfiles y cognición diferenciada** | 30 perfiles con semillas; 5 contextos; ensayo factorial A: mismo conocimiento, personalidad y estado / distintas aptitudes; B: misma aptitud / distintos conocimientos; C: misma aptitud+conocimiento / distinta personalidad. Comparar baseline sin cognición. | Trazas de hipótesis, pruebas solicitadas, soluciones seguras, tiempos, diversidad intra/interperfil, errores comprensibles, coste. **Exigir diferencia atribuible a variable controlada** sobre baseline y estabilidad al replay; criterio estadístico predefinido por Control Maestro. | todos siguen mismo guion; diferencias solo por tirada final; «inteligente» conoce hechos no percibidos; overfitting. |
| **X2 Vida social, iniciativa y equipo** | Elenco con comedor/guardias, luego avería con tres competencias complementarias y roles; sin jugador, cámara presente o ausente, opción de negar colaboración, órdenes sin autoridad y rumores de fiabilidad distinta. | iniciativas legítimas, peticiones, rechazos, acierto/coste del equipo vs sus integrantes, obligaciones incumplidas, trazas de comunicaciones y privacidad. **Cero permisos transgredidos/cero telepatía**, equivalencia autoritativa sin intervención del jugador. | guion dependiente de cámara; todo NPC acepta; transmite secretos; cooperación forzosa con recursos inexistentes. |
| **X3 Aprendizaje, caso, expediente y guardado** | Práctica real y formación vs control sin práctica; casos relacionados/no relacionados; mentoría, fracaso y corrección; guardar/cargar antes/después de un paso, cambiar fatiga y fuente falsa. | ganancias de competencia específica, reducción de errores repetidos, generalización válida sin transferencia espuria, calibración, persistencia, procedencia de expediente, deduplicación de créditos. **Cero doble crédito, cero recuerdos inventados y replay idéntico con mismos inputs**. | mejora por simple menú; aprendizaje universal; olvidar credencial; plan repetido tras carga. |
| **X4 Rendimiento y continuidad** | 1k/10k/30k NPC lógicos; fracción activa graduada, contactos dispersos, evento raro urgente, tareas interrumpidas; dos modos de avance temporal, cargas repetidas. No exigir 30k L0. | CPU, p50/p95/p99 del trabajo cognitivo, bytes por NPC/caso/relación, backlog, eventos confirmados, throughput, latencia, determinismo y divergencia autorizada entre fidelidades. **0 eventos autoritativos omitidos, 0 duplicados y 0 divergencias de estado canónico en escenarios de equivalencia**; presupuestos de rendimiento a fijar antes. | colas que crecen sin límite; reordenación no determinista; LOD inventa acciones; memoria cuadrática. |

**Correspondencia sin duplicación con INV-09:**
- X1 extiende E01–E11 y la dimensión de personalidad observable en SC33–64, sin repetirlos.
- X2 usa E12–E24 (mentoría, social, urgencias) y E33–E64 (observador pasivo, encuentros y información parcial).
- X3 retoma E12/E21 (tutor), E42 (malentendidos) y créditos por práctica de INV-08.
- X4 usa la arquitectura temporal INV-11.01 y E de escalabilidad/persistencia en INV-09; no crear un segundo scheduler.

### Condiciones de ejecución futura (no autorización)
Registrar commit del Core, versión del pack, selección de NPC, eventos, reloj, RNG streams, presupuestos, perfil de hardware, modalidad de carga y criterios predefinidos. Medir desviaciones antes/después por estado observado y decisiones efectivamente confirmadas; no registrar estados privados en salidas públicas. Separar un fallo del algoritmo, de la falta de datos, del veto legal y de la imposibilidad material. No permitir que variación de LLM cambie el oráculo del experimento determinista. Si falla el mínimo de seguridad, suspender ampliaciones de planificación/IA generativa.

## 5. Evaluación de costes, mantenimiento y riesgos

| Riesgo | Probabilidad cualitativa / impacto | Señal que lo revela | Mitigación y decisión |
|---|---|---|---|
| Demasiadas dimensiones cognitivas | media / alta | atributos redundantes y decisiones indistinguibles | cinco aptitudes mínimas; medir ablaciones antes de añadir |
| Búsqueda combinatoria de GOAP | alta / alta en dominios abiertos | crecimiento de expansiones p95 | limitar profundidad, operadores, top-K; fallback seguro |
| Sobreajuste de Utility AI | media / media | mismo patrón o oscilación permanente | curvas auditables, histéresis y casos testigo |
| Telepatía por acceso a Core | alta si frontera se rompe / crítica | NPC sabe causa no observada | ObserverView, permisos y procedencia por sujeto |
| Aprendizaje fabricado o duplicado | media / alta | habilidad sube sin práctica | EventId idempotente y evidencia efectiva |
| Planes imposibles y compromisos zombie | media / alta | reintentos sin fin | TTL/invalidación por recursos, salida «consultar/renunciar» |
| Sesgos de perfiles/profesiones | media / alta | aptitudes asociadas rígidamente a cultura/origen | distribución configurable, pruebas de equidad, no determinismo cultural |
| LLM alucina o manipula estado | alta sin control / crítica | datos privados, acciones falsas | salida solo proposición, filtrado y Core validator |
| Crecimiento de casos y relaciones | alta / alta a 30k | RAM O(N²) | grafo disperso, consolidación, top-K |
| Expedientes injustificados | media / alta | puntuaciones sin evidencia | expediente fechado y atribuido, errores/recursos visibles |
| Cadena de autoridad incorrecta | media / crítica | subordinado ejecuta tarea sin facultad | permisos primero, peticiones/validación |
| Determinismo degradado por hilos/LOD | media / crítica | replays distintos | orden canónico, streams, entradas LLM serializadas |

**Costes relativos, no benchmark:** perfiles y criterios = bajo; memoria/casos y persistencia = medio; búsqueda local y coordinación = medio-alto en momentos de actividad; inferencia general probabilística y motores cognitivos integrales = alto; LLM por NPC continuamente = muy alto y de coste dependiente de proveedor/hardware. El mantenimiento de conocimiento por pack (procedimientos, predicados, fallos) puede superar CPU como riesgo real; preferir pocos problemas jugables ricos a miles de reglas vagas.

## 6. IA generativa: tres modalidades, misma autoridad

| Modalidad | Beneficio | Restricciones obligatorias | Dictamen |
|---|---|---|---|
| **Sin LLM** | offline, reproducible, coste definido; conversación semántica y planes de pack | representación textual mediante plantillas/variantes | **base obligatoria** |
| **Modelo local externo a Core** | mayor variedad expresiva y posible resumen narrativo | proceso opcional de HOST; no garantía de VRAM/latencia; entrada de hechos autorizados; resultados no autoritativos | **opcional** |
| **Servicio externo** | calidad de lenguaje potencial | coste variable, conexión, privacidad, latencia, fallos de servicio; nunca enviar secretos no visibles | **opcional** |

**Contrato conceptual de propuesta [P], no formato aprobado:** HOST puede solicitar una frase de respuesta o hipótesis alternativa usando solo hechos visibles y contexto limitado; el modelo devuelve **una propuesta estructurada**, con IDs de hechos/acciones **ya existentes**. Core comprueba su plausibilidad, permisos, objetivos, recursos, versiones y precondiciones. La validación no convierte en hecho cualquier narrativa; para afirmar un resultado se exige evento autoritativo. Si el LLM no está disponible, cae al mecanismo simbólico. El plan generado no puede ejecutar código, scripts, cambios de relaciones, créditos ni permisos. Se minimiza envío de estados; jamás Inspector o resultados privilegiados en prompt.

**Restricción de determinismo:** si una propuesta externa afecta a la decisión, primero debe convertirse en entrada explícita, validada, registrada y reproducible; si el proyecto exige reproducibilidad sin esta entrada, el resultado externo es únicamente expresión visual/lingüística. Evitar clasificar como «inteligencia» una explicación verbal fluida que no se corresponde con acciones posibles y evidencia de la partida.

## 7. Decisiones elevadas a Control Maestro

1. **Ratificar conceptual y provisionalmente** distinción entre cinco aptitudes funcionales y conocimientos/habilidades/experiencia, sin adjudicar aún tipos C++ ni números.
2. **Priorizar** utilidad contextual + intenciones/compromisos + procedimientos jerárquicos acotados, sin motor formal entero.
3. **Priorizar** resolución de problemas mediante recuperación de casos y diagnóstico con información parcial; permiso y verificación autoritativos.
4. **Priorizar** aprendizaje acreditado por práctica, formación y experiencia comprobable; guardado/replay sin dobles créditos.
5. **Priorizar** colaboración con observación parcial, comunicación por acontecimientos y reconocimiento de límites; autoridad institucional intacta.
6. **Recomendar** GOAP local cuando el catálogo de procedimientos no alcance y se demuestre utilidad sobre CPU/mantenimiento.
7. **Recomendar** medición mediante X1–X4 extendidos, preservando los 64 E y sin ejecución ahora.
8. **Reservar** Bayes, RL, creatividad generativa y metacognición avanzada por demanda; motores Soar, ACT-R, CLARION y LIDA íntegros **diferidos**.
9. **Descartar** LLM como núcleo autoritativo, IQ único, reentrenamiento neural masivo en partida y planificación infinita a 30k.
10. **Actualizar, tras auditoría**, la limitación antigua sobre Extreme AI: identificado documentalmente; los límites técnicos de su funcionamiento siguen vigentes.
11. **No modificar** UD roadmap, contratos, PR #53, certificaciones, código, HOST ni partidas hasta autorización específica.

## 8. Limitaciones declaradas

- Investigación documental con fuentes abiertas heterogéneas; algunas se basan en resúmenes, documentación institucional, entrevistas o claims del vendedor. No revisión sistemática ni acceso a código propietario.
- GOAP de F.E.A.R., Sim/CK3/RimWorld, A-Life y los demás títulos **no** garantizan capacidades fuera de las descritas en fuentes específicas; «parece inteligente» no equivale a aprendizaje.
- Extreme AI **sí identificado**; no probado su motor comercial ni comparado experimentalmente con CoreRPG; las cifras de rendimiento del fabricante son declarativas.
- Project Sid y Voyager son prototipos de investigación, no productos incorporables directamente: Sid tuvo dificultades >1000 agentes, y Voyager ejecuta programas generados a partir de LLM, incompatible con autoridad declarativa de Core.
- Ningún perfil, matriz de transferencia, coste, peso, umbral, capacidad máxima, curva de aprendizaje o criterio cualitativo se ha validado en laboratorio.
- El diseño puede requerir ajustes tras auditar contratos de UD-03.04 y el progreso de PR #53; expresamente no se ha interferido.
- No se propone implementar un sistema de medicina, psicometría o expediente real; los ejemplos son de ficción y diseño de juego.

**Conclusión:** el rasgo diferencial útil para el jugador no será que el NPC «calcule muchísimo», sino que **reconozca problemas desde la información que realmente posee, elija métodos adecuados a su competencia, solicite colaboración cuando proceda, cometa errores causales comprensibles y cambie su actuación tras experiencias acreditadas**. Esta arquitectura debe poder explicarse, probarse y persistir sin cámara, sin conexión ni LLM. Ninguna transferencia queda aprobada hasta dictamen de Control Maestro.
