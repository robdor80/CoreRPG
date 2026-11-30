# INV-02 — Diseño implementable de cognición, memoria y sociedad en CoreRPG

**I+D — CoreRPG y Universos Dinámicos | 30/11/2026 | v1.0**

**Estado:** especificación de ingeniería candidata, lista para revisión y ejecución diferida por incrementos. No es código compilado, ADR ratificado ni certificación. No se modifica la planificación UD, el producto, los pins ni los oráculos. Este documento complementa INV-01 (Dwarf Fortress/DFHack) e INV-02 (Stanford/Google), y se subordina a UD-02. Si hay contradicción, prevalece el contrato UD-02 vigente. Los nombres C++ siguientes son propuestas de interfaz, no declaraciones de APIs existentes.

## 0. Resumen operativo

Construir personajes persistentes con una cognición que funcione sin LLM: personalidad y necesidades → percepción autorizada → memoria y creencias → evaluación de experiencias → relaciones → objetivos → decisiones → acciones validadas → nuevas experiencias. CoreRPG conserva la autoridad y el reloj; las políticas de dominio compiladas y los packs determinan el significado; HOST coordina y, opcionalmente, utiliza IA para propuesta/redacción. UE/Godot representan resultados. No se necesita un segundo motor, reloj, base de datos autoritativa ni LLM por NPC.

En UD-03.05 se implementan la representación, consulta y actualización de la cognición. En UD-03.06, la iniciativa autónoma. UD-03.07 garantiza escala, consolidación y transición de niveles. Los cambios de identidad/generación y agenda corresponden a .03 y .04. No implementar social/LLM en .02-I3. Las dos investigaciones se fusionan en un único contrato, no dos subsistemas de recuerdos.

## 1. Evidencia de partida y compatibilidad

Fuentes de proyecto examinadas el 30/11:

- [UD-02 C01–C08 y UDA01–14](https://github.com/robdor80/Videojuego_StarTrek/blob/757f83c49018951a625502f2a60c9494a5385257/proyecto/docs/architecture/host/UD_02_CONTRATOS_UNIVERSO_DINAMICO_v1_2026-11-29.md): contiene las ocho subfases y reglas de autoridad, tiempo, cognición y escala.
- [CoreRPG PR #20](https://github.com/robdor80/CoreRPG/pull/20): observado abierta en esta consulta, candidato I2 `14dfb1855a55c74a7578124059a309ca96ae74fc`; no afirmar que ya sea main.
- [I2: API y límites](https://github.com/robdor80/CoreRPG/blob/14dfb1855a55c74a7578124059a309ca96ae74fc/docs/phases/ud-03-02-i2-typed-state-transactions.md), [typed_state.hpp](https://github.com/robdor80/CoreRPG/blob/14dfb1855a55c74a7578124059a309ca96ae74fc/include/corerpg/typed_state.hpp), [typed_schema.hpp](https://github.com/robdor80/CoreRPG/blob/14dfb1855a55c74a7578124059a309ca96ae74fc/include/corerpg/typed_schema.hpp), [plan I3](https://github.com/robdor80/CoreRPG/blob/14dfb1855a55c74a7578124059a309ca96ae74fc/docs/phases/ud-03-02-typed-state-effects.md).
- [README Core](https://github.com/robdor80/CoreRPG/blob/main/README.md), [ContextBuilder](https://github.com/robdor80/CoreRPG/blob/main/include/corerpg/context_builder.hpp), [frontera IA](https://github.com/robdor80/CoreRPG/blob/main/docs/ai-host-boundary.md). ContextBuilder selecciona hechos autorizados, no memoria episódica; límites actuales no se reinterpretan.

I2 candidato: `TypedState::activate/apply`, enrollment y ciclo vital, `Profile` con validador nativo, datos numéricos bool/i64/u64/fixed/enum/ref y colecciones homogéneas. No texto arbitrario ni registros recursivos. Límites: 65.536 entidades tipadas, 262.144 propiedades y 262.144 elementos de lista acumulados, 256 elementos/lista, 64 efectos/lote, 16 MiB sección tipada. Validador I2 de apply ve actor + afectados, no lecturas globales. SAVE v4 opt-in, CRPGTIME v2 con agenda vacía; History v1 incompatible con estado tipado. Las APIs legacy rechazan el modo tipado. I2 no aporta dedup durable ni proyección tipada autorizada. I3 debe resolver composición estructural/multi-entidad; .04 agenda; .05 proyección. No puentear guardias ni activar esto en HOST legado.

**Riesgo real:** 10k NPC × 30 propiedades = 300k, supera 262.144; 100k NPC supera enrollment; modelar cada recuerdo/arista como EntityId artificial multiplica el coste y corrompe la semántica de identidad. El staging actual copia tablas tipadas: más atributos no es gratis. Decisión candidata: atributos compactos de cognición y aristas/episodios como tablas especializadas integradas en el mismo estado/snapshot y protocolo transaccional, no entidades ni listas paralelas por propiedad. Tipado genérico para datos de dominio simples, no duplicar en ambas representaciones. Validar con mediciones y propuesta de formato; no aumentar cotas unilateralmente. Alternativa de prototipo pequeño usando TypedState sólo si no duplica autoridad y existe migración probada. Un único propietario de cada campo.

## 2. Qué adoptar y qué descartar

| Fuente | Mecanismo observado | Adaptación concreta |
|---|---|---|
| DF/DFHack | Rasgos, valores, ética, preferencias, necesidades, estrés, emociones, cambios de personalidad; recuerdos cortos/largos/fundamentales | Perfil compacto, estados dinámicos separados, memoria por retención, cambios de rasgo lentos y justificados |
| DF/DFHack | Figura histórica e historia causal, relaciones objetivas y percepciones subjetivas | Identidad emitida no reciclable, episodios derivados de eventos, vínculos persistentes, archivo sin borrar identidad |
| DF/DFHack | Simulación de mundo/poblaciones y detalle selectivo | UD-C07 S0–S3, eventos y agenda, no simular todos los individuos latentes |
| Stanford 2023 | Memory stream, retrieval, reflection, planning y replanning | Registro tipado, ranking entero acotado, inferencias con evidencia, utilidad y agenda |
| Stanford 2024 | Perfiles individuales enriquecidos por entrevistas, personalidad y respuestas diferenciadas | Biografía procedural coherente; perfil de valores no intercambiable con estereotipo cultural |
| Ambos | Interacciones que producen conducta emergente | Actividades reales, decisiones condicionadas por recuerdos y transmisión de información |

No copiar DF/DFHack binarios, layout interno ni su algoritmo exacto no publicado; no reproducir un LLM por agente, embeddings obligatorios, prompt libre como estado, recuerdos inventados como hechos ni deliberación por frame. Los pesos y umbrales de este documento son políticas de ensayo propias, no parámetros validados por los artículos. El objetivo es transferir ingeniería, no clonar juegos ni atribuir a una investigación nuestras propuestas.

## 3. Capas y ownership

| Capa | Posee / ejecuta | Prohibido |
|---|---|---|
| CoreRPG | Identidad, realidad, ciclo vital, estado cognitivo individual, relaciones, observaciones/creencias, episodios, vínculos causales, agenda y transacciones, validación, snapshots | Canon, proveedores, I/O, reloj de pared, dependencia UE/Godot |
| Extensión reusable de políticas (C++ puro, enlazada de confianza) | Evalúa necesidades, memoria, interpretación, objetivos, utility y efectos propuestos | Mutar directamente estado, leer fuera de su vista autorizada, red, RNG oculto |
| Content Pack | Datos declarativos de rasgos/dimensiones, cultura, profesiones, recetas, curvas, prioridades y parámetros | Scripts/callbacks no confiables, redefinir autoridad, almacenar instancia viva |
| HOST | Sesión/generación, permisos, único escritor, scheduling por API Core, coordinación, presupuestos, almacenamiento físico, LLM opcional | Segundo WorldState, decidir ascensos F11, darle al LLM APIs privilegiadas |
| Juego/presentación | Interacción, diálogo visible, animación, UI, reglas específicas y contenido | Alterar hechos desde Blueprint/Godot, recrear NPC al cargar escena |

Las funciones de política deben ser puras respecto de entrada, versión, reloj lógico y RNG explícito. El validador enlazado comprueba invariantes contra el candidato, no una aprobación booleana de cliente. La frontera pública siempre es una proyección autorizada, nunca Inspector, History raw o ActionResult. Identificadores públicos opacos y epoch de sesión según C08.

## 4. Contrato lógico de datos v1 (candidato)

Tipos básicos: `EntityId` existente, `CampaignId` existente, `Tick=u64`, `EventId/EpisodeId/GoalId/ActivityId=u64` no cero, por campaña y monotonía en su dominio. Identificadores de definición estables, versión/fingerprint del catálogo. Clave canónica por campos; no `std::hash`, direcciones, locales ni floats autoritativos. Todos los tamaños de estructuras C++ son dependientes de ABI; codec usa campos explícitos LE y orden canónico, no memcpy. Cantidades de ensayo: puntuaciones de rasgo/necesidad/confianza/afinidad 0..1000; valencia -1000..1000; tiempo en ticks, constantes convertidas por tick_scale del pack. Un ausente, un cero y un desconocido son distintos. Aritmética intermedia comprobada; overflow rechaza transacción; saturación sólo donde la política defina rango, no para conservar recursos.

### 4.1 Tablas lógicas especializadas

| Registro y clave | Campos mínimos v1 | Observaciones |
|---|---|---|
| `CognitiveProfile(owner)` | policy_version, recipe_version, rasgos base, valores, preferencias/aversiones, necesidades definidas, límites, anclas biográficas | Escalas y significado de pack; no perfil duplicado en TypedState |
| `CognitiveState(owner)` | necesidades actuales, afectos actuales, estrés, cambios de rasgos justificados, last_tick, reflection_due, salience_accumulator, next_decision | Registro dinámico; ausente en no individualizado; no actualizar todo cada tick |
| `SocialEdge(owner,target,dimension)` | valor, last_update_tick, cause_ref, policy_version | Arista dirigida y esparsa; baseline implícito versionado, no significa conocimiento |
| `Episode(owner,episode_id)` | observed_tick, learned_tick, kind, source_kind, source_ref si autorizado, participants visibles, event_ref opcional, tags, salience, valence, confidence, retention_class, evidence_refs | Tipos: observado/relato/acción propia/reflexión; no texto LLM como verdad; reflexión tiene esquema propio o discriminante cerrado |
| `Belief(owner,subject,predicate,object_or_value)` | stance, confidence, learned_tick, last_evidence_tick, evidence_refs, version, optional expiry | Estado epistémico subjetivo, no reemplaza Knowledge ni hechos; conflicto explícito |
| `Goal(owner,goal_id)` | kind, priority, state, created_tick, due/expiry, references, origin/cause | Estado proposed/active/satisfied/abandoned/expired; máximo acotado |
| `Activity(activity_id)` | actor, kind, participants, resources, window/start/duration, priority, cause, state, authority | Contrato .06; agenda .04 es único ejecutor |
| `HistoryAnchor(owner,anchor_id)` | event/episode/summary ref, classification, retention reason | Identidad de evidencia durable; no archivar individuo vivo |

Los nombres representan tablas lógicas, no obligación de nueve contenedores físicos. Los registros se validan y publican con mundo/RNG/reloj/agenda en el mismo commit. Los índices secundarios (owner, target, tag, due) son derivados, reconstruibles y verificables; no segunda autoridad. Evitar tablas anchas monolíticas y strings repetidos. Las referencias a episodios consolidados resuelven a un ancla/recibo estable; no exportar ID secreto como pista.

### 4.2 Perfil v1 de prueba (neutral, no canon)

Rasgos relativamente estables: apertura, responsabilidad, extraversión, cooperación, sensibilidad al estrés (5, 0..1000); valores: deber, honestidad, seguridad, autonomía, vínculo (5); preferencias por actividades y temas, definidas por enum de fixture. Necesidades: descanso, alimentación, afiliación, seguridad, propósito; no todos los tipos de seres necesitan todas. Afectos: valencia, activación y estrés, opcionalmente categorías de emoción del pack. Especies/culturas pueden modificar distribución y reglas, nunca obligar a un individuo a un estereotipo. Rango institucional se obtiene de F11/las reglas de juego, no se inventa desde personalidad.

Las biografías son hechos/anclas compatibles: edad, origen, familia cuando exista, formación, ocupación, logros, pérdida o cambio de destino si efectivamente se genera. Los personajes canónicos mantienen rasgos e historia protegidos por receta/pack. La biografía puede contener descriptores subjetivos separados. No generar pasado individual de quien nunca fue materializado como si hubiera sido simulado; los hechos iniciales admitidos deben etiquetarse como historia de origen y respetar cantidades/causas existentes.

### 4.3 Relaciones

Dimensiones de fixture: confianza, respeto, afinidad, afecto, conflicto, miedo, atracción, interés romántico, lealtad, compromiso; cada pack elige subconjunto. Vínculos objetivos (parentesco, contrato, cargo) se validan por reglas propias y no se deducen de puntuaciones. Reputación grupal es relación hacia grupo, no verdad global. A→B ≠ B→A. La orientación, los límites personales y la negativa forman parte de la política, no de una barra de aprobación. Atracción no implica reciprocidad ni consentimiento, tampoco rango o poder. No crear aristas para todos los pares. Las relaciones conocidas por terceros se proyectan sólo si observadas/autorizadas.

Actualización de prueba: `new=clamp(old+delta,0,1000)`; `delta=trunc(base_delta * appraisal_factor / 1000)` con `appraisal_factor` 0..2000 y signo en base_delta. Ejemplo colaboración cumplida: +80 confianza, +40 respeto; incumplimiento: -100 confianza, +60 conflicto. A y B evalúan por separado desde su percepción. No aplicar dos veces el mismo (event_id, owner, dimension, policy_version, effect_key). Aplicar decaimiento sólo si dimensión permite; pasos enteros (ver §6). Los compromisos no expiran por decaimiento de amistad. Valores de fixture no se trasladan automáticamente a producción.

## 5. Episodios: percepción, rumor y recuerdo

1. Una acción autorizada se confirma y emite un evento causal. Rechazar no simula éxito.
2. La política de percepción determina testigos, campo sensorial/canal y payload permitido. No todos los presentes ven lo mismo. Para cada observador se deriva una observación autorizada y, si pertinente, episodio de experiencia. Si los efectos son demasiados para un lote, evento + trabajo derivado durable en la misma unidad; aplicar percepción en unidades causales acotadas sin duplicación. No marcar derivación completa antes de concluir. No exponerla como instantánea si pendiente; orden/reintento definido por .04.
3. Un relato es una acción: hablante conoce o cree un contenido, decide compartirlo, receptor obtiene episodio `reported`, procedencia y grado de confianza. No ejecuta `learn_fact` objetivo por mera conversación. Las inferencias sólo actualizan creencias, no hechos del universo.
4. El observador revisa sus creencias cuando recibe evidencia contraria. Conserva distinción entre ausencia, no observable, recuerdo desactualizado, rumor, desconocido y observado. Una deducción no revela referencias ocultas. Los NPC pueden equivocarse.
5. Las decisiones consultan recuerdos desde una vista del dueño y permisos vigentes. Si se revoca una concesión, no aparece como actual; política C05 determina si el episodio aprendido legítimamente permanece como recuerdo. Nunca se promete borrar conocimiento ya entregado externamente.

### 5.1 Recuperación determinista de recuerdos

Entradas `retrieve(authorized_cognitive_view, query_tags, subjects, now, limits)`. Sólo episodios autorizados del owner. Consulta pura: no modifica last_access, RNG ni mundo; si reforzar recuerdo tiene efecto, publicar `RecallEpisode` explícito vía transacción. `TopK` estable, índices owner+tag/participant; incluir anclas relevantes y fallback acotado de recientes. Límite de candidatos antes de enumerar (propuesta: 256), K por defecto 8, máximo 16. Truncamiento explícito y cursor interno; el resultado no pretende cobertura total. No pasar recuentos globales a NPC/LLM.

Política baseline, enteros normalizados 0..1000:

```
age = max(0, now - learned_tick) // reloj válido, no futuro
bucket = min(8, age / half_life_ticks)
R = 1000 >> bucket
I = salience
L = floor(1000 * |query_tags ∩ memory_tags| / |query_tags ∪ memory_tags|)
// si ambos conjuntos vacíos, L=0; referencias de sujeto coincidentes pueden
// ser un tag fuerte en un vocabulario de consulta versionado.
score = 2*R + 3*I + 5*L
sort key = (-score, -learned_tick, episode_id ascending)
```

El uso de `learned_tick` en vez de modificar acceso en lecturas es una decisión nuestra. El factor por buckets evita exponenciales de coma flotante. `half_life_ticks` > 0, parametrizado por pack; probar 7 días en fixture. Etiquetas ordenadas, únicas, máximo 8 por episodio/consulta; desempate por ID. Ejemplo: recuerdo reciente banal (R=1000,I=100,L=0) da 2300; rescate antiguo (R=62,I=1000,L=1000) da 8124; rescate gana. Para recuperar por contenido sin embeddings basta catálogo de tags semánticos y sujetos. Extensión futura: embeddings externos sólo como sugerencia opcional, no como criterio canónico sin registrar versión/resultado y verificar límites/permisos.

### 5.2 Retención y consolidación

Clases `recent`, `consolidated`, `anchor`; inspiradas en recuerdos cortos/largos/fundamentales de DF. Propuesta inicial para banco: 32 episodios recientes + 64 consolidados por residente activo y hasta 16 anclas de alta resolución en cache/representación compacta. No son límites de pérdida de evidencia. Si se excede: consolidar grupos de episodios compatibles (mismo owner/tipo/sujeto/ventana/valencia, sin perder contradicciones); conservar causa y estadísticas, intervalos, conteos y anclas referenciadas. Anclas durables no se eliminan por presión. Si no hay capacidad ni consolidación sin pérdida de invariantes: deferir/retro-presión, no confirmar una acción cuyo efecto necesario se perdería. UD-03.07 decide archivo exacto y cotas durables por medición; History v1 no vale. Las referencias conservan identidad y se resuelven tras compactar. No borrar hechos objetivos ni promesas/compromisos activos. En .05 se prueba consolidación pequeña sin archivo de producto; .07 completa particionado y recuperación.

## 6. Afectos, evaluación y reflexión

Afectos y necesidades se actualizan por eventos o por avance a una fecha relevante, no por FPS. Política base entera por tiempo: `value=clamp(value + rate_per_quantum * completed_quanta)`, con multiplicación comprobada, `last_tick` y resto implícito o explícito persistido. Quantum y tasa por pack, mismo resultado troceado si no hay evento intermedio (y transiciones se programan en el tick en que cambian condiciones). Para decaimiento hacia baseline, cada quantum se acerca por paso fijo sin sobrepasarlo. Nunca recalcular desde reloj de pared. Estado emocional cambia rápido; rasgos persistentes cambian lentamente por experiencias relevantes y reflexión. No usar estrés como diagnóstico médico ni cambiar rasgos por cada comentario.

Evaluación estructurada `appraise(authorized_view, observed_episode, policy)` produce valencia, importancia, factor de valoración, propuestas de necesidad/emoción/relación. Ejemplo fixture: ayuda cumplida con valor cooperación alto aumenta confianza; amenaza aumenta estrés y conflicto. Importancia de base por tipo + modificadores acotados por rasgo/valores/consecuencias/relación. No usar el resultado real de un evento oculto para puntuar. Cotas y redondeo explícitos.

Reflexión inspirada en Stanford: acumular saliencia de nuevos episodios; por ejemplo umbral 1500 (escala propia), edad mínima desde reflexión 1 día, o evento crítico. Agenda .04 dedup; si umbral alcanza y aún no cumple cooldown, programar tick elegible. Obtener K≤8, seleccionar evidencias congruentes y contradictorias; aplicar reglas declarativas compiladas. Resultado `Belief/DispositionUpdate` con evidence_refs, no hecho. Regla de fixture: al menos 2 episodios de ayuda independiente + evidencia contraria ausente en conjunto evaluado → proponer confianza futura (creencia «cumple compromisos»), confianza inicial 700; evidencia contraria relevante revisa confianza en -200. No confundir ausencia en topK con certeza de ausencia de evidencia: indicar alcance y moderar confianza. Cambios durables de rasgo, si se habilitan, máximo ±10 por reflexión y límite temporal de pack; deben tener causa, no convertir cualquier estado emocional en personalidad. Salience accumulator consumido exactamente una vez en commit; episodios posteriores no se pierden. Si no hay inferencia válida, registrar evaluación sin cambio, respetar cooldown. IA externa opcional sólo propone resumen/hipótesis, y reglas comprueban evidencias/ámbito antes de aceptar.

## 7. Objetivos, actividad e iniciativa (.06)

Elegir inicialmente Utility AI + planes pequeños por plantillas, no GOAP general ni LLM obligatorio. El planificador obtiene sólo vista autorizada y estado propio, genera máximo 16 candidatos por decisión, precondiciones de actividad, costes y restricciones. Hard filters: capacidad, ciclo vital, consentimiento si aplica, autoridad, recursos, ubicación conocida/alcanzable, ventanas y compromiso incompatible. La comprobación definitiva vuelve a realizarse en transacción; una percepción desactualizada puede hacer que un candidato falle legítimamente. No filtrar por secretos del mundo en deliberación.

```
score = need*4 + goal*3 + relation*2 + evidence*2 - risk*3 - cost*2 - switch_penalty
```

Factores normalizados 0..1000, signed i64 comprobado, política versionada. `evidence` es estimación basada en recuerdos y creencias del actor, no realidad oculta. `relation` depende del tipo de actividad; no favorece a un desconocido por un ID. Desempate (kind, target opaque/internal canonical order, candidate_id) sin RNG; si se activa variedad, usar stream explícito por propósito y consumir sólo al commit (lectura no consume RNG). Incluir candidato `wait` válido, con próxima evaluación > now. Histeresis: conservar plan vigente salvo condición crítica o mejora ≥500 puntos en fixture (evita oscilación); replanificar ante precondición perdida, necesidad urgente, nueva información, cambio de recurso, orden válida o vencimiento. No ejecutar al recibir un texto. Plan máximo 4 pasos en fixture; cada paso tiene ventana, precondición y causa. Estado de actividad C06 y un único ejecutor .04.

Ejemplo de selección: A elige compañero para reparar equipo; B ayudó dos veces, C es menos conocido; A prefiere B si ambos están disponibles, con mismo coste. B puede rechazar, C puede estar ocupado, recurso reservado a otro. Intención `offer/help` → validación → aceptación/negativa → actividad → evento → recuerdos y aristas. Fallo produce terminal y replanificación legítima, no bucle inmediato. Dos NPC pueden conversar sin jugador; no se requiere un motor gráfico para probarlo.

## 8. Interacciones y permisos: transacciones

Efectos lógicos para .05/.06, NO variantes actuales de `typed::EffectOperation`: `InitializeCognition`, `RecordEpisode`, `UpdateBelief`, `AdjustSocialEdge`, `AdjustNeed`, `SetAffect`, `RecordReflection`, `CreateGoal`, `TransitionGoal`, `ProposeActivity`, `Accept/DeclineActivity`, `Reserve/ReleaseResource`, `Schedule/CancelDecision`. Introducir variantes mínimas por incremento; descriptor cerrado, tipos y límites, autorización y dedup durable .04. Actor y principal resueltos por HOST; efecto no es comando público. Un NPC no edita el estado de otro: los cambios derivados a participantes son efectos de dominio autorizados, no instrucciones de cliente.

Pseudoflujo:

```
validate_intent_and_scope();
prepare_candidate(world, rng, agenda, cognition, history);
apply_ordered_bounded_effects(candidate);
validate_references_lifecycle_authority_conservation(candidate);
validate_domain_with_bounded_read_set(before, candidate);
prepare_receipt_event_and_durable_derivations(candidate);
publish_one_unit_or_rollback_all();
```

Cotas actuales I2: 64 efectos, scope 65. No asumir soporte de nuevos efectos ni de lecturas arbitrarias. .05 define la integración después de I3/.04, manteniendo 64 como presupuesto inicial hasta revisión. Una observación retrasada se conserva como trabajo causal; no saltar un pendiente anterior al watermark. Rechazo no consume IDs/RNG, memoria ni aristas. Terminal de agenda rechazado puede existir sin éxito de efectos. Si la publicación física resulta incierta, bloqueo hasta recuperación de raíz. Duplicados exactos devuelven recibo, conflicto de misma clave con payload distinto rechaza. Invalidar sesión/tokens y respuestas IA tras SAVE/RESTORE/CLOSE según contratos de HOST aplicables, revalidar siempre cambios de contexto.

## 9. Proyección cognitiva y no omnisciencia

Nueva proyección autorizada, extensión de `ObserverView`/`ContextBuilder` según C05: no reinterpretar FactKind ni cambiar contrato anterior silenciosamente. Queries lógicas `query_self_profile`, `query_known_relationship`, `query_episodes`, `retrieve_memories`, `query_beliefs`; límites de examen, salida, bytes y cursor; paginación e indexación antes de enumerar. El dueño ve lo permitido de sí mismo y de sus recuerdos; tercero no ve emociones/atracción/memoria privada salvo regla/canal válido. Ausencia conocida no es falta de registro. `Inspector` social privilegiado de sólo lectura, sólo QA local: causas, conteos, trazas y rechazos; nunca datos para NPC, IA, UI de jugador o token público. Evitar fugas por errores, IDs, orden, conteos, cursor, proyección de referencias y revisiones globales; pruebas diferencial entre mundos. No prometer latencia constante absoluta.

Diálogo: actor y hechos autorizados → resumen y recuerdos seleccionados → texto de IA opcional; texto y citas de evidencia no conceden permiso. Aceptar únicamente esquemas cerrados de intentos; comprobar identidad, sesión, dedup, autoridad, expiry y revisión vigente, límites y ausencia de inyección operativa. Resultado externo semánticamente aceptado se registra como input (versión/payload limitado y validado) para replay; no llamar de nuevo al modelo al restaurar. El LLM no recibe raw WorldState/Inspector/History, no inventa ascensos, no escribe hechos, no cambia relaciones por texto. La conversación puede emitir una acción de habla/relato validada y consecuencias según política; sin IA se usa plantilla local del pack y el mismo sistema lógico. El adaptador reside en HOST UD-04, no en Core.

## 10. Niveles de simulación y rendimiento (.07)

Mantener nomenclatura normativa UD-C07: S0 agregado sin individualización; S1 individuo lógico fuera de escena; S2 alta resolución lógica; S3 representación visual independiente, no otro nivel de autoridad. No crear una segunda jerarquía 0–3 cognitiva incompatible. S1 preserva identidad y la misma historia; agenda menos frecuente por política; S2 permite más deliberación o detalle. Un amigo lejano puede ser S2, un actor visual no implica mayor conocimiento. Cambio de nivel por política versionada, relevancia y presupuesto reproducible; congelar el criterio en cada checkpoint. En promoción no regenerar personalidad, relaciones, recuerdos, compromiso ni recursos; en degradación no archivar vivo. Las poblaciones nunca individualizadas pueden tener estadísticas/eventos colectivos sin historia individual ficticia. Nacimientos/muertes/migraciones y tránsito conservan sumas e identidades. No garantizar misma trayectoria entre distintas fidelidades, sí invariantes y continuidad de hechos ya confirmados.

Coste: aristas esparsas O(E), no O(N²); recuperación por índices, candidatos acotados; agenda por próximos ticks y trabajo acotado, no escaneo global por frame. Índices se miden antes de elegir contenedor, staging completo inicial sólo si pasa presupuestos. Si hay regresión, considerar páginas/segmentos copy-on-write, staging de alcance o índices derivados con oráculos de rollback. Evitar paralelizar mutaciones hasta probar equivalencia de orden; lector immutable, único escritor. No usar un LLM para miles de agentes. Guardar anclas con procedencia y presupuestos de retención, snapshots consistentes; si falta soporte histórico, bloquear activación.

Presupuestos C07 ratificados como objetivos (no resultados): PC p95 lote de 64 ≤10 ms, p99 ≤25 ms, RSS incremental ≤256 MiB a 10k residentes, snapshot ≤128 MiB, save/load ≤3s, entrega UI ≤2ms p95; Android provisional a 1k p95 ≤20ms, RSS ≤128 MiB, snapshot ≤32 MiB, save/load ≤5s. 1k/10k/100k residentes y 1M latentes en escenarios separados; 10k/100k terminales; no afirmar 100k perfiles completos. Mantener banco .01 y su gate de regresión >10% reproducida en dos comparaciones; nuevo banco cognitivo separado. Medir ≥30 muestras/lotes, repeticiones por SHA, p50/p95/p99, RSS, bytes/episodio, arista, perfil, tiempo de catch-up y guardado, índice y staging, compiler/hardware/seed; separar UE y VRAM. Prueba Android real independiente.

Ejemplo de presupuesto no medido: 10k residentes × 96 episodios × 64 bytes de payload = 61.440.000 bytes (~58,6 MiB), excluyendo índices, referencias, buffers, anclas, overhead y staging. 10k × 20 aristas × 32 bytes = 6.400.000 bytes (~6,1 MiB). Son hipótesis para dimensionar, no tamaños ABI ni promesas. A 100k, el mismo detalle excedería rápidamente los objetivos: S1/S0 y retención son necesarios. Cotas duras de código y formato se fijan con evidencia, no con esta multiplicación.

## 11. Persistencia y migraciones

La sección cognitiva se incorpora a la siguiente versión de snapshot/envelope aprobada en .05/.07; no fijar a ciegas v5 si .03/.04 ya la usan. Manifest schema/pack/policy/recipe/codec, campaign, reloj, RNG, agenda, identidad, aristas, memoria, creencias, objetivos, dedup, referencias de causa y versiones exactos. Orden canónico (owner/id/dimension según tabla), límites antes de allocation, tags, checksum, rechazo de duplicados/futuro/corrupción, validar crossrefs y ciclo vital, restore atómico en proceso nuevo. Persistir next_due, restante temporal y decisiones externas aceptadas. Índices reconstruibles no autoridad. Lector anterior rechaza formato nuevo sin alterar destino. Migración explícita sobre copia, conservar bytes originales, no inventar cero/perfil histórico. No abrir perfil rico sobre History v1; partición nueva sin pérdida y pruebas .07/.08 antes de producto. No usar sidecar autoritativo. Compatibilidad legacy exacta, F04 conserva agenda vacía hasta adaptador autorizado; F11 emisor institucional no se toca. Nimroel V001 conserva su lector. Nuevos pins sólo UD-04 de consumidor independiente.

## 12. Plan de implementación incremental (no cambia UD)

| ID candidato | Fase | Entrega mínima |
|---|---|---|
| R-03 | .03 | Recetas de perfil/biografía deterministas, procedencia, claves y pruebas de admisión; no crear almacén psicológico provisional |
| R-04 | .04 | Agenda causal, terminales/dedup, publicación, reanudación, trabajo derivado; no introducir scheduler aparte |
| R-05A | .05 | ADR de ownership/almacenamiento, perfil y estado compacto, arista dirigida y actualización, persistencia vertical |
| R-05B | .05 | Episodio, evidencia/creencia, percepción y rumor, proyección autorizada, restore |
| R-05C | .05 | Retrieval, afectos/necesidades y reflexión, retención mínima, inspector QA, prueba memoria→decisión pura |
| R-06A | .06 | Objetivos, utility, plantilla de planes, agendas y reservas, rechazo/aceptación |
| R-06B | .06 | Vertical NPC–NPC sin jugador, sin IA, continuidad y replanificación; dos dominios |
| R-07 | .07 | S0–S3, retención/History, conservación y banco de escala |
| R-08 | .08 | Certificación integrada de Core, matriz histórica y dos consumidores, sin activar producto |
| R-HOST | UD-04 | Adaptador sesión/agenda/proyección/IA opcional y pin candidato tras gates |
| R-F12 | Star Trek | Políticas específicas de relaciones, interacción y presentación jugable, no reimplementar cognición |

Subdivisiones R son etiquetas de entrega para futuros tickets, no nuevas fases aprobadas. Cada una espera su dependencia certificada. Si UD avanza con diseño diferente, resolver por un pequeño diff de adaptación contra contrato actualizado; no hacer una investigación desde cero.

## 13. Matriz de aceptación específica

| ID | Oráculo mínimo | Gate |
|---|---|---|
| COG01 | Receta por clave idéntica al invertir visitas; readmisión no resetea rasgo cambiado; conflicto de versión atómico | .03 |
| COG02 | Dos perfiles reciben mismo evento, valoración distinta y reproducible; arista A→B cambia, B→A no salvo evaluación propia | .05A |
| COG03 | Unidades/rangos, ausente≠0; efectos extremos, rechazo tardío y fallo allocation conservan bytes/RNG/IDs/tick | .05A |
| COG04 | A testigo, B receptor de relato, C tercero: sólo vistas permitidas; rumor no cambia hecho; contraevidencia revisa creencia | .05B |
| COG05 | Mundos idénticos para observador salvo secreto: outputs/códigos/cursors equivalentes; consultas puras, no RNG/revisión | .05B |
| COG06 | Retrieval golden manual: 2300/8124, empate por ID, tags vacíos, half-life boundary, máximo candidatos y truncamiento | .05C |
| COG07 | Decaimiento mismo horizonte en lotes distintos; umbral y cooldown, evidencia contradice, una reflexión por causa | .05C |
| COG08 | Consolidar preserva anclas/causas/compromisos; restore en proceso nuevo y misma selección de recuerdos | .05C,.07 |
| COG09 | Dos NPC sin jugador/IA: ayudan, cambia vínculo y próxima elección; fixture contrafactual sin recuerdo cambia decisión | .06 |
| COG10 | Rechazo de invitación, capacidad ocupada, orden/delegación revocada; ningún efecto fantasma; replan no bucle | .06 |
| COG11 | Avance mismo horizonte con presupuestos 1/7/64, reinicio intermedio, misma traza; no watermark por delante | .04,.06 |
| COG12 | NPC desaparece de representación, viaja, pasa de S1 a S2 y regresa; mantiene ID, memoria, vínculo y compromisos | .07 |
| COG13 | 25 Smallville-neutral, 100 comunidad, 1k/10k/100k residentes y 1M latentes separados; medir p95/p99, RSS, bytes, catch-up | .07 |
| COG14 | Nacimiento/muerte/migración/tránsito conserva cantidades; fallecido no actúa, recuerdos ajenos siguen resolviendo | .07 |
| COG15 | Formato anterior/futuro/corrupto; inyección de fallo de publicación, recuperación; cross-platform golden y CI | .08 |
| COG16 | IA desconectada: mismo motor lógico; respuesta inválida, stale, inyección, actor suplantado y reintento duplicado rechazados; replay sin llamada | UD-04 |
| COG17 | F04/F11/H09 y Nimroel oráculos/pins/ABI intactos; integración opt-in separada, no activar QA en producto | .08,UD-04 |
| COG18 | Aceptación y negativa explícitas; atracción/rango/amigo no implica consentimiento ni permiso; sin reciprocidad automática | .05,.06,F12 |

Fixture vertical único y reutilizable: A/B/C en taller o guardia, recurso compartido; A observa colaboración B, C no la ve; B cuenta un relato a C, C cree parcialmente; A elige a B en actividad posterior, B puede negarse; C no recibe memoria privada. Guardar justo antes de elegir, restaurar en proceso distinto, comparar trazas. Ejecutar contrafactual con experiencia ausente o contraria manteniendo misma disponibilidad/semilla. Dos packs de prueba: guardia técnica y reparación/abastecimiento de aldea; producción Core no contiene nombres propios del juego. Fixture de 365 días y luego 10 años virtuales si presupuesto lo permite, no sustituye compatibilidad histórica de F04.

## 14. Condiciones de parada y definición de terminado

Parar y reportar si dependencia no certificada; contrato cambia, API faltante, necesidad de elevar límites/codec no aprobada; bypass de validadores, doble agenda/estado, pérdida de identidad/historia, fuga de secretos, no determinismo, pérdida de rollback, fallo histórico, CI no verde o regresión reproducida >10% sin justificación; no corregir oráculos para obtener PASS. Si se agota cuota, dejar PR Draft, SHA exacto, pruebas ejecutadas/pendientes, comandos y estado limpio; no declarar cierre parcial como certificación. Implementación funcional requiere autorización humana de fusión y CI postmerge. ChatGPT puede revisar el diff y resultados sin repetir investigación. Codex Local MSI para build/bench y cambios complejos; modelo recomendado GPT-6.2 High si disponible (Medium tareas acotadas), registrar selección efectiva. Cada PR se limita a fase y no toca consumidor/pins; no iniciar la siguiente antes del gate. Android físico pendiente hasta ejecución real.

## 15. Referencias de I+D y límites de este documento

- [Park et al., Generative Agents (2023)](https://arxiv.org/abs/2304.03442) y [implementación original](https://github.com/joonspk-research/generative_agents): memoria, recuperación, reflexión, planificación y sociedad. Los algoritmos enteros aquí son adaptación propia.
- [Park et al., Generative Agent Simulations of 1,000 People (2024)](https://arxiv.org/abs/2411.10109) y [genagents](https://github.com/StanfordHCI/genagents): perfiles individuales; no prueba escala en juego en tiempo real.
- [DFHack](https://github.com/DFHack/dfhack), [df-structures](https://github.com/DFHack/df-structures), [Dwarf Fortress Wiki Personality](https://dwarffortresswiki.org/index.php/Personality_trait): referencia de estructuras y conceptos, no especificación oficial de algoritmos internos.
- Investigación INV-01: `INV-01_Dwarf_Fortress_Informe_Ampliado_2026-11-30.md` y `INV-01.01_DFHack_2026-11-30.md` (nombres recuperados del historial; los archivos completos no se localizaron en la búsqueda de Biblioteca). Integración basada en las conclusiones recuperadas y en la investigación INV-02, no nueva auditoría exhaustiva de DFHack.

Decisiones propuestas aquí: ownership especializado compacto, escalas, recuperación 2/3/5, utility, clases de retención, límites de fixture, división R-05/R-06, contratos lógicos y matriz COG. No se han compilado, medido ni ratificado como ADR; parámetros se verifican en fixture y se calibran por pack. Detalles del codec, interfaz binaria, límites de producción, índices físicos y cambios respecto de I2 deben validarse contra la versión certificada al llegar a .05. El objetivo es evitar rediseño y reinvestigación, no eliminar la auditoría de integración imprescindible. Sin cambios GitHub ni Codex en esta entrega.
