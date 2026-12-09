# INV-10 — Personalidad, identidad psicológica y expresión conductual de NPC
**Investigación documental · 08/12/2026 · Candidata para Control Maestro · No implementada**

## 0. Alcance, trazabilidad y método
Esta entrega es una **revisión técnica narrativa focalizada**, no una revisión sistemática ni una demostración experimental. Se contrastan fuentes primarias accesibles y antecedentes de CoreRPG; los detalles internos de juegos propietarios no publicados se mantienen como desconocidos. Etiquetas: **[D]** documentado por fuente identificada; **[I]** inferencia razonada; **[H]** hipótesis pendiente de prueba; **[P]** propuesta original para CoreRPG. Las cifras de rendimiento y tamaños de memoria son **objetivos experimentales**, nunca mediciones.

Antecedentes reutilizados sin copiar: INV-09 (PR #45, 64 fichas SC01–SC64, referencias S01–S76 y protocolos E01–E64, no ejecutados); regularización PR #54; mapa UD PR #50; INV-03 RimWorld, INV-04 Shadows of Doubt, INV-05 X4, INV-06 CK3, INV-08 Kenshi e INV-11.01 tiempo diferido. Revisar los documentos consolidados antes de convertir recomendaciones en contratos. No se alteran esos documentos ni sus estados. La PR #53 (UD-03.04) permanece ajena a esta investigación y no se presume aprobada.

## 1. Fuentes y evidencia
| ID | Fuente y enlace | Hecho respaldado y límite |
|---|---|---|
| F01 | EA, manual de The Sims 4: https://eaassets-a.akamaihd.net/eahelp/manuals/the-sims-4-ps4-na.pdf | [D] Los rasgos influyen en ánimo, diálogo, disfrute y reacciones; hay incompatibilidades. No revela algoritmo de puntuación. |
| F02 | EA, guía de The Sims 4: https://cdn-assets-ts4.pulse.ea.com/Guide/TheSims4_PlayersGuide_ENGLISH.pdf | [D] Aspiraciones y categorías de rasgos. No demuestra profundidad emergente. |
| F03 | EA, actualización autonomía 17/03/2026: https://www.ea.com/games/the-sims/the-sims-4/news/update-3-17-2026 | [D] Preferencias, rasgos, condiciones y cooldowns regulan comportamientos autónomos concretos; evita acciones repetitivas. |
| F04 | EA, ajustes de autonomía 2026: https://www.ea.com/games/the-sims/the-sims-4/news/laundry-list-may-5-2026 | [D] La autonomía requiere límites y correcciones de contexto. |
| F05 | Paradox, CK3 Dev Diary #58: https://store.steampowered.com/news/posts/?appids=1158310&enddate=1622550664&feed=steam_community_announcements | [D] Conexión entre rasgos, acciones, eficacia y estrés; no especifica todas las funciones internas. |
| F06 | McCoy et al., Prom Week: Designing past the game/story dilemma (FDG 2013): https://www.fdg2013.org/program/papers/paper13_mccoy_etal.pdf | [D] CiF ordena intercambios sociales, determina aceptación/rechazo y elige una representación contextual. El alcance publicado se centra en un elenco pequeño. |
| F07 | McCoy et al., Prom Week: Social Physics as Gameplay (FDG 2011), DOI: https://doi.org/10.1145/2159365.2159425 | [D] Modelo de interacción social como mecánica jugable; no prueba escalabilidad masiva. |
| F08 | Evans y Short, Versu—A Simulationist Storytelling System (IEEE 2014): https://doi.org/10.1109/TCIAIG.2013.2287297 | [D] Prácticas sociales como planes conjuntos reactivos que ofrecen acciones; elección final autónoma mediante utilidad. |
| F09 | Emily Short, presentación de Versu: https://emshort.blog/2013/02/14/introducing-versu/ | [D] Interacción interpersonal y evolución del paisaje social como centro del diseño. |
| F10 | Costa y McCrae, modelo de cinco factores: https://doi.org/10.1037/10433-000 | [D] Referencia psicométrica del enfoque de cinco factores; no es por sí mismo un motor de decisiones. Referencia bibliográfica; texto íntegro no auditado aquí. |
| F11 | Ashton y Lee, HEXACO: https://hexaco.org/ | [D] Marco alternativo de seis dimensiones, incluida honestidad-humildad; su traslado a reglas de juego es propuesta, no equivalencia científica. |
| F12 | Park et al., Generative Agents (2023): https://arxiv.org/abs/2304.03442 | [D] Arquitectura experimental de memoria, reflexión y planificación; resultados de prototipo, sin garantía de coste ni determinismo de producción. |
| F13 | The Sims 3, página oficial: https://www.ea.com/games/the-sims/the-sims-3 | [I] Referencia comparativa de rasgos, deseos y vida autónoma; arquitectura interna específica no acreditada en esta revisión. |
| F14 | RimWorld, wiki de modding: https://rimworldwiki.com/wiki/Modding_Tutorials | [I] Puerta de entrada al estudio de definiciones y código de modding; no se atribuyen aquí algoritmos internos concretos sin revisión directa. |
| F15 | CoreRPG, arquitectura y límites: https://github.com/robdor80/CoreRPG/blob/main/README.md | [D] Core autoritativo, Content Pack declarativo, HOST presentacional, RNG explícito, ObserverView y persistencia versionada. |
| F16 | CoreRPG PR #45: https://github.com/robdor80/CoreRPG/pull/45 | [D] Investigación previa INV-09 con ampliación SC33–64, sin experimentos ejecutados. |
| F17 | CoreRPG PR #54: https://github.com/robdor80/CoreRPG/pull/54 | [D] Conciliación documental de INV-09/14; preservar transferencia y evitar duplicación. |
| F18 | CoreRPG PR #50: https://github.com/robdor80/CoreRPG/pull/50 | [D] Antecedente del mapa de transferencia UD. |

**Extreme AI:** denominación ambigua; no se ha establecido con seguridad producto, autor, versión y documentación técnica inequívocos. **Excluido de atribuciones técnicas** hasta identificación verificable. Los Sims 3 y RimWorld se mantienen como fuentes de contraste y como antecedentes INV, no se presume acceso a código propietario ni se inventa una función interna.

## 2. Comparativa y extracción de mecanismos
| Enfoque | Aporte aprovechable | Límite | Dictamen |
|---|---|---|---|
| Sims 4 [D] | Rasgos/preferencias alteran reacciones, actividades y conversación; cooldowns | Repetición y autonomía errática requieren ajuste; algoritmo propietario | **Prioritario**: preferencias y antirrepetición |
| Sims 3 [I] | Deseos, necesidades y estilo vital como inspiración | Falta evidencia interna específica en esta entrega | **Recomendable** como contraste, no implementación literal |
| RimWorld [I] | Convivencia, rasgos y estado situacional ya estudiados en INV-03 | No duplicar catálogo ni extrapolar su algoritmo | **Prioritario** reutilizar INV-03 |
| CK3 [D] | Decidir contra preferencias puede producir coste emocional | Estrés no es equivalente a toda la psicología | **Recomendable** coste de disonancia contextual |
| CiF / Prom Week [D] | Motivos, normas, relación, aceptación/rechazo y puesta en escena desacoplada | Escala pequeña; autoría de intercambios | **Prioritario**: negociación social bilateral |
| Versu [D] | Prácticas sociales como oportunidades; agentes conservan decisión | Coste de autoría y combinatoria de roles | **Prioritario**: prácticas reusables y selección local |
| Big Five [D/P] | Ejes continuos legibles y distribuciones controladas | Correlación estadística no implica conducta única | **Recomendable** base dimensional configurable |
| HEXACO [D/P] | Honestidad-humildad útil en mundos de intriga | Dimensión adicional y complejidad | **Opcional** según paquete |
| Agentes generativos [D] | Memoria/planificación/expresión contextual | Dependencia de LLM, latencia, coste, variabilidad | **Opcional** sólo como presentación no autoritativa |
| Extreme AI | Sin identificación fiable | No atribuible | **Descartado provisionalmente** |

## 3. Modelo conceptual [P]
**Identidad persistente**: NPCId; semilla/versión de generación; temperamento dimensional relativamente estable; valores/principios; motivaciones; intereses y aversiones; hábitos; preferencias profesionales; estilo expresivo; límites personales; historial de cambios justificados. Las especies, culturas y profesiones son **parámetros declarativos de Content Packs**, nunca estereotipos deterministas universales. Muestreo procedural reproducible con distribuciones configurables, restricciones de compatibilidad sólo cuando haya contradicción lógica, correlaciones auditables y variedad dentro de grupos. No equiparar edad, origen o sexo con competencia, moralidad o rasgos fijos.

**Estado dinámico**: necesidades, fatiga, estrés, emoción, confianza contextual, obligaciones, oportunidades, compromisos, relaciones dirigidas y recuerdos con procedencia. No reescribir identidad estable ante cada emoción. Actualización lenta y acotada de disposiciones únicamente tras evidencia repetida o acontecimientos vitales relevantes; registrar causa y revisión. Diferenciar personalidad propia, reputación pública y percepción parcial que cada observador tiene del NPC.

**Selección de conducta** (esquema, no API): 1) recuperar vencimientos/acontecimientos; 2) obtener oportunidades realmente accesibles y autorizadas; 3) filtrar seguridad, roles, recursos, espacio y compromisos; 4) valorar necesidad, objetivo, rasgo, vínculo, memoria, riesgo, normas y costes; 5) aplicar variación determinista de stream específico y penalización de repetición; 6) seleccionar acción, reservar recursos y compromisos; 7) someterla a validación autoritativa; 8) registrar resultado y consecuencias; 9) emitir evento semántico para HOST. **La personalidad influye, no sustituye permisos ni física.** Las puntuaciones y pesos quedan abiertos a calibración; prohibido fijarlos como contratos antes de experimentos.

**Interacción bilateral**: una invitación genera intención, no aceptación automática. El destinatario evalúa disponibilidad, confianza, interés, privacidad, obligaciones y límites; puede aceptar, declinar, posponer, interrumpir o ignorar. Un saludo, conversación, comida, discusión, cooperación o actividad compartida es una **práctica social declarativa** con participantes, roles, precondiciones, etapas, resultados y terminación. Las normas de mundo son configurables. Conversaciones semánticas sin LLM: intención, tema conocido, postura, respuesta y efecto; HOST elige líneas/voz/gestos compatibles sin inventar hechos.

**Expresión**: Core emite intención y resultado (saludar cordialmente, evitar conversación, responder seco, asumir mando, expresar incertidumbre); HOST representa animación, tono, postura y diálogo. Un mismo gesto puede tener diferentes variantes sin alterar estado. Nunca inferir estados privados a partir de la cámara; jugador ausente no detiene la causalidad.

**Profesión**: competencia demostrada, certificaciones, historial de misión, evaluaciones observadas, fiabilidad y disponibilidad son variables diferentes de personalidad. Rasgos afectan preferencias y reacción a presión, pero **no sustituyen habilidades ni generan discriminaciones automáticas**. Expedientes son vistas autorizadas, fechadas, con autor, observación, fiabilidad, posible contradicción y alcance de acceso; no incluyen atributos privados omniscientes. Ejemplo: el capitán elige desembarco por cualificación, experiencia, equipo, riesgos y evidencia psicológica disponible; el NPC puede disentir o informar de limitaciones.

## 4. Ejemplos falsables [P/H]
**Mismo conflicto**: A (responsable, conciliador) propone negociar; B (impulsivo, protector) interviene de inmediato; C (reservado, prudente) pide datos. Diferencia sólo válida si acciones disponibles y antecedentes lo permiten; no imponer siempre el mismo resultado por rasgo.

**Comedor sin jugador**: dos compañeros se saludan y comparten mesa por vínculo y disponibilidad; un tercero prefiere leer solo; otro rechaza una invitación por guardia próxima. Un conflicto previo altera la probabilidad de acercamiento y la conversación posterior. El registro causal permite reproducir el resultado sin cámara.

**Cambio vital**: tras varios fracasos documentados, un oficial pierde confianza en una tarea específica, no se convierte súbitamente en otra persona. Experiencias positivas posteriores pueden recuperarla. Un recuerdo conocido por el jugador no se revela automáticamente a otros.

**Expediente**: evaluación antigua «buen liderazgo bajo presión», observación reciente «fatiga tras tres guardias», origen y fecha visibles; el capitán no ve pensamientos privados ni datos no autorizados.

## 5. Escalabilidad, coste y determinismo [P/H]
Cuatro niveles: (L0) protagonistas/recurrentes, estado rico y evaluación al evento; (L1) relevantes, detalle al activarse; (L2) secundarios, agenda y decisiones selectivas; (L3) distantes, compromisos y agregados persistentes con materialización justificada. **No** actualizar continuamente todos los rasgos, emociones ni relaciones; índices por vencimiento, colas de eventos y evaluación por cambios relevantes. Conservar identidad, obligaciones, relaciones importantes, eventos causales y semillas al degradar nivel. Reconstruir estados derivados a partir de tiempo transcurrido y eventos sin inventar encuentros.

Coste esperado cualitativo: vector compacto de rasgos = bajo; relaciones densas entre todos los NPC = prohibitivo O(N²); vínculos dispersos y memoria resumida = preferibles; práctica social local = coste proporcional a candidatos y participantes; LLM por NPC = incompatible con presupuesto base. Top-K de oportunidades, presupuestos de trabajo y prioridades por urgencia; ningún límite puede eliminar silenciosamente un evento autoritativo. Orden canónico, RNG separado, desempates estables, snapshot y replay; igualdad de resultados para el mismo estado/eventos/semillas independientemente de cámara, salvo diferencias de granularidad formalmente definidas. No prometer equivalencia perfecta de integración temporal antes de demostrarla.

**Riesgos**: oscilación de objetivos, comportamientos repetitivos, sociabilidad excesiva, telepatía informativa, cambios de personalidad abruptos, explosión de relaciones, compromisos imposibles, divergencia tras carga, sesgo de generación y coste oculto de diálogo. Mitigaciones: histéresis/cooldowns, permisos, trazabilidad, límites por relación, caducidad de ofertas, pruebas metamórficas y separación semántica/presentación.

## 6. Transferencia candidata, sin modificar contratos
| Destino | Propuesta | Prioridad | Dependencia |
|---|---|---|---|
| UD-03.04 | Vencimientos de compromisos, interrupciones y hechos causales; no añadir psicología a agenda | Prioritaria | Contratos y dictamen G1 vigentes, PR #53 fuera de alcance |
| UD-03.05 | Perfil estable, estado afectivo, recuerdos/procedencia, relaciones dirigidas y evolución lenta | Prioritaria | Modelo de identidad y autorización |
| UD-03.06 | Selección de acciones, prácticas sociales, rechazo/aceptación, rutina y profesión | Prioritaria | 03.04–05 y acciones validadas |
| UD-03.07 | Activación selectiva, vínculos dispersos, degradación/restauración coherente | Prioritaria | Instrumentación y costes medidos |
| UD-03.08 | Escenarios integrados observador pasivo, persistencia, causalidad y diversidad | Prioritaria | Incrementos anteriores |
| HOST | Realización audiovisual/diálogo contextual, expediente filtrado, animaciones | Recomendable | Eventos semánticos y ObserverView |

**Frontera multiproyecto**: Core = estado y validación genéricos; Content Pack = profesiones, especies, culturas, normas, plantillas y opciones; HOST = representación y UI. La Flota Estelar, rangos, Star Trek y sus voces son exclusivamente del paquete/juego.

## 7. Experimentos mínimos propuestos (NO ejecutados)
**X1 — Personalidad observable y diferenciación**: 30 perfiles con semillas fijas; 5 contextos idénticos y variaciones controladas. Registrar distribución de elecciones, razones causales y estabilidad al repetir. Criterio: diferencias observables entre perfiles y coherencia intra-perfil; umbrales de aceptación fijados antes de ejecutar, no fabricados.

**X2 — Vida social pasiva y conocimiento**: pequeña tripulación con turnos, comedor y ocio; ejecutar sin jugador y con cámara en otra zona. Comprobar encuentros, negativas, conversaciones, compromisos, ausencia de telepatía y equivalencia causal. Validar que la cámara no modifica el mundo.

**X3 — Evolución, guardado y expediente**: experiencias repetidas, evaluación profesional fechada y conocimiento parcial; guardar/restaurar en mitad de interacción. Verificar cambios graduales explicables, idéntico replay y filtrado por permisos.

**X4 — Escala y tiempo diferido**: 1k/10k/30k NPC con topologías dispersas, medir memoria, CPU, cola atrasada, percentiles de latencia, eventos omitidos y equivalencia al avanzar tiempo. 100k sólo como ensayo opcional condicionado al resultado de 30k. No imponer población máxima ni presupuestos inventados.

Estos cuatro ensayos deben reutilizar, no duplicar, los 64 protocolos pendientes de INV-09 y los experimentos temporales INV-11.01. **No se autoriza ejecutarlos en esta PR**.

## 8. Recomendaciones para Control Maestro
1. **Priorizar** perfil compacto + necesidades/objetivos + memoria parcial + relaciones dirigidas + acciones semánticas con aceptación bilateral.
2. **Priorizar** prácticas sociales reusables y eventos fuera de escena; calidad del comportamiento sobre cantidad de atributos.
3. **Recomendar** OCEAN como parametrización opcional y no como diagnóstico clínico; considerar HEXACO si un juego lo necesita.
4. **Recomendar** expedientes profesionales basados en evidencias observadas y permisos, separando capacidad, conducta y opinión.
5. **Opcional** LLM para formulación verbal o variación expresiva, siempre con hechos filtrados y sin autoridad.
6. **Descartar** relaciones completas todos-con-todos, simulación psicológica por fotograma, generación libre de recuerdos y cambios arbitrarios de personalidad.
7. **Aplazar** Extreme AI hasta identificación fiable; no atribuir algoritmos internos a Sims 3/RimWorld sin fuente técnica concreta.
8. Solicitar auditoría documental, contraste fino con las fichas INV-09 y con los contratos UD antes de aprobar cualquier transferencia. Esta investigación no acredita implementación, CI funcional ni rendimiento.

**Estado:** propuesta documental para revisión. Ningún código, contrato normativo, certificación o estado de producción modificado.
