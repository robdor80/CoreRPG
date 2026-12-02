# INV-07 — Diseño candidato, transferencia y protocolos
Fecha 2026-12-02. P = propuesta, no API ni encargo funcional. Todos los experimentos son pendientes. Consultar UD-02 y control maestro; no cambiar I1 ratificado ni I3 certificado.

## 1. Contraste y aportación diferencial
| Investigación | Ya resuelto/estudiado | Diferencial CQ |
|---|---|---|
| INV-01 Dwarf Fortress | Historia causal, población y conservación de referencias | CQ01 evita simular pasado completo; mantener causalidad real desde inicio de campaña |
| INV-02 Stanford/Google | Memoria episódica, reflexión y planificación | CQ17/18 añaden soporte histórico y contexto de origen, no segundo almacén cognitivo |
| INV-03 RimWorld | Rutinas, modificadores, continuidad y preempción | CQ08/21 generan cambios de elegibilidad a partir de estado corporal/ambiental |
| INV-04 Shadows of Doubt | Hogares, empleo, pruebas, identidad y conocimiento | CQ04 añade dependencia declarativa entre zonas antes de su admisión; reutilizar SHD-07/12 |
| INV-05 X4 | Economía, iniciativa de facciones, logística y distancia | CQ19 enlaza objetivos a necesidad real y a un plan previo de destino; no sustituye economía |
| INV-06 CKIII | Genealogía, herencia, reputación y política institucional | CQ07 anatomía funcional independiente de herencia; CQ11 cultura no equivale a genotipo |
| INV-11.01 | Integración temporal, agenda única, determinismo | CQ02 distingue generación de ejecución; CQ21 usa fronteras ambientales |
| INV-14/14.01 (#36) | Origen/estado adquirido, fisiología, gestación y proyección | CQ07–09 aportan estructura anatómica y dependencias de capacidad; no implementar metabolismo ni permisos aquí |

Fuentes: [control](../../control/ud-id-control-maestro.md), [UD-03.03](../../phases/ud-03-03-procedural-admission.md), [UD-02](https://github.com/robdor80/Videojuego_StarTrek/blob/757f83c49018951a625502f2a60c9494a5385257/proyecto/docs/architecture/host/UD_02_CONTRATOS_UNIVERSO_DINAMICO_v1_2026-11-29.md), [INV-01](../INV-01_Dwarf_Fortress/README.md), [INV-02](../INV-02_Stanford_Google/README.md), [INV-03](../INV-03_RimWorld/README.md), [INV-04](../INV-04_Shadows_of_Doubt/README.md), [INV-05](../INV-05_X4_Foundations/README.md), [INV-06](../INV-06_Crusader_Kings_III/README.md), [INV-11.01](../INV-11_Escalabilidad/INV-11.01/01_Informe_simulacion_temporal.md), [INV-14 propuesta #36](https://github.com/robdor80/CoreRPG/pull/36). Lectura focalizada de documentos e inventarios, no revisión completa de todos los originales.

## 2. Arquitectura lógica y pseudocódigo
### Historia sintética
Tipos ilustrativos: HistoricalKey (namespace/region/class/local key según política C02 si se admite entidad); AntecedentRecord(key, date_interval, type, participant_refs, prior_refs, origin_kind, rule_version, typed_delta, source_ref); Account(key, speaker_or_artifact, subject_refs, claimed_date, claim_kind, claimed_payload, optional_authorized_fact_ref); HistoricalPlan(version, input_manifest, events, projection, digest). Los registros históricos no necesitan todos EntityId; no inventar IDs para personas no emitidas. Referencias entre antecedentes resuelven por clave en catálogo o staging; estado vivo solo por IDs emitidos. Intervalos históricos se ordenan por calendario versionado y reglas de incertidumbre, no reloj de campaña. Dos tipos de procedencia nunca intercambiables: synthetic_baseline y runtime_committed. No ampliar semántica EventId de C04 para backdating.

Algoritmo P:
1. Fijar anclas autorales, época, catálogo y restricciones; ordenar por clave estable.
2. Generar candidatos de hitos con seed por propósito según C02, no RandomStreams vivo. Elegir sólo tipos elegibles y cotas de años/eventos. Para cada hito, enlazar causas anteriores plausibles o declarar motivo desconocido; aplicar delta a candidato temporal. No insertar causas ficticias para un hecho real ni reescribir canon.
3. Validar cronología, vida/participantes, relaciones, conservación donde aplique, precedencia, unicidad y capacidad actual. Si falla, reintento acotado y determinista o fallback autoral/rechazo explícito. Nunca publicar media historia inconsistente.
4. Proyectar estado inicial en recetas de admisión por dependencias acotadas; almacenar procedencia suficiente, no todo el simulador hipotético. Después del inicio sólo intenciones C03/C04 modifican mundo.
5. Generar relatos bajo filtro de observador y fuente. Un documento falso es un objeto válido con una afirmación falsa; no un hecho nuevo. No copiar texto libre a estado autoritativo.

Coste modelo O(H log H + R + V), H hitos, R referencias, V coste de reglas/validadores, más intentos acotados; no prometer linealidad si resolver restricciones globales exige búsqueda. DAG topológico O(H+R) si orden de entrada ya canónico. Alternativa mínima: tres anclas autorales y un conjunto de hitos por región.

### Plan de regiones y anclaje de objetivos
Tipos P: RegionPlan(region_key, recipe_ref, manifest, entries, dependency_refs); PlannedAnchor(logical_key, owner_region, origin_payload, required_by, version); QuestIntent(id, template_ref, source_fact, actor_or_org, target_key_or_id, requirements, reservation_ref?, state). Un PlannedAnchor es dato de propuesta confiable, no entidad viva, no promesa de reserva. No añadir almacén autoritativo paralelo al WorldState. Para plan persistente futuro justificar representación en .07; antes, inputs fijos y regeneración pura exacta de propuestas, no regeneración de vivos.
- Generar plan lógico de origen/destino en función de entradas pinneadas, resolver requisitos y claves independientemente de visita. Si un objetivo debe estar disponible antes del emisor, su origen se admite en la unidad válida pertinente bajo C02. No crear objeto especial por duplicado al aceptar misión.
- Al comprometer intención, resolver destino emitido o proponer admisión autorizada; si no existe ni es admisible, no ofrecer. Validar acceso, ruta lógica, capacidad, necesidad vigente, autoridad y reservas. Si el destino fue visitado, consultar su estado real, incluso transferido, destruido o consumido.
- Registrar causa y terminal, reevaluar en agenda única ante pérdida/revocación. Ofertas no equivalen a órdenes. Si una misión se satisface por otro actor, cerrar necesidad y revalidar compromisos; no otorgar recompensa a quien no ejecutó la acción. No convertir necesidad artificial en hecho. Limitar ofertas por causa y destinatario, dedup por llave de política aprobada.
- Identidad no depende de la cámara; si se visita B antes que A, se comparan claves y referencias lógicas con escenario A antes que B, sin dinámica intermedia. Nunca exigir mismos EntityId si orden de admisión difiere. Probar con eventos vivos intermedios que las diferencias legítimas no se corrigen por regeneración.

### Anatomía y capacidades
BodyDefinition(version, stable_slot_paths, parent_dependencies, type, affordances, equipment_constraints), BodyState(profile_ref, sparse_overrides, modifications, injuries), CapabilityProjection(version, current_values, provenance) son nombres lógicos. No duplicar definición por individuo; evitar guardar valores derivados salvo caché invalidable. Una ranura lógica no es hueso visual. Grafo acíclico para dependencias estructurales, otras relaciones pueden ser cíclicas si la regla las admite. Resolver orden topológico y recalcular sólo subgrafo afectado; alternativa mapa de capacidades sin partes para especies/casos simples.
- Al perder soporte lógico, resolver dependientes, equipo y restricciones mediante efectos validados. Si el objeto equipado no puede pasar a inventario, usar destino autorizado o rechazar/planificar según regla; no evaporarlo. Invalidar futuras actividades afectadas con evento causal, respetando atomicidad por unidad y fronteras.
- Implantar prótesis requiere capacidad, recursos, actor autorizado y compatibilidad conjunta; restaurar capacidad parcial no restaura automáticamente órgano natural ni competencias. Revalidar tamaño, acceso y permisos. Partes no reutilizan claves de instancia si se reemplazan físicamente; separar posición/slot del componente equipado. Identidad de persona permanece.
- Capacidad de ejecutar tarea = intersección de habilidad, disponibilidad anatómica/funcional, herramientas, entorno y autorización; no reducir permisos a fuerza. HOST proyecta cambios sin escribir de vuelta. Integrar tasas y exposición por INV-14 e INV-11.01, una única agenda. No implementar órganos por NPC ni simulación médica si no aporta mecánicas visibles.

### Recetas y ambiente
Resolver herencia de definiciones en catálogo confiable; topología DAG, precedencia explícita, detectar ambigüedad y claves desconocidas; fingerprint del resultado. Precompilar índices de candidatos (tags/definición/contexto) sólo si coste medido justifica. Filtrar restricciones duras, sumar pesos enteros con overflow comprobado, sorteo determinista acotado con política .03, déficit si sin elegibles; no cambiar versión de receta implícitamente. No scripts de usuario.
Exposición por compartimento/entidad: estado fijo o tasa exacta con ancla, siguiente frontera, reglas de propagación y dependencias; eventos en agenda única, efectos de dominio sobre organismo/material. Usar categoría simple cuando suficiente. Si cascada alcanza presupuesto, conservar cursor y frontera; no avanzar tiempo sobre pendientes. No CFD, no termodinámica universal. Capacidad ambiental inactiva implica cero trabajo propio, sin falsos campos de estado.

## 3. Mapa UD y decisiones de dirección
| Puerta | Propuesta mínima y límite |
|---|---|
| .03 I1 | No modificar diseño ratificado; contrastar que identidad, catálogo, perfiles y procedencia sirven a CQ02/07/11/14–16. |
| .03 I2–I4 | Añadir fixtures candidatos de referencias a planes no admitidos, objetivos entre regiones, recetas compatibles y canon/historia como entrada. No ejecutar misiones, fisiología, historia tipada ni segmentación; si requiere contrato nuevo, elevar decisión. |
| .04 | Dependencias, invalidación de compromiso, exposición por umbral y frontera causal sobre agenda única; consolidar INV-11.01, no segundo scheduler. |
| .05 | C05, cultura/afiliación, capacidades personales y conocimiento histórico; reutilizar INV-04 e INV-14. |
| .06 | Actividades y objetivos por necesidad real; validación cuerpo/entorno, autoridad, reservas y recuperación. |
| .07 | Historia tipada y sintética, retención, identidad histórica, materialización y persistencia segmentada/incremental. Prototipar sólo tras autorización. |
| .08 | Integración, perfiles activos/inactivos, seguridad de conocimiento, orden de visita, continuidad y restore. |
| HOST UD-04 | Proyección lógica–visual y narrativa autorizada, textos localizados, representación de cuerpos; no autoridad nueva. |

Priorización: G03-CQ1 conservar frontera de plan vs entidad; G03-CQ2 origen/estado adquirido y compatibilidad de catálogo; G04-CQ1 invalidación por cambios anatómicos/ambientales; G06-CQ1 objetivos interregionales por necesidad; G07-CQ1 antecedentes sintéticos con procedencia explícita. Son puntos de revisión de puertas, no ampliación de alcance certificada. No bloquear I1 por estas propuestas. Perfil Star Trek básico: hitos de colonias y capacidad/lesiones funcionales, misiones logísticas; Nimroel: historia de asentamiento, reputación gremial y anatomías distintas si necesita; futuros productos eligen capacidades declaradas y dependencias. Opcional: no forzar evolución cultural ni física compleja. 

## 4. Protocolos experimentales (no ejecutados)
Todos usan fixtures originales neutralizados, seeds y versiones fijadas, inputs y orden registrados, dos plataformas PC y banco .01 cuando se autorice, hashes de trazas canónicas, bytes de SAVE, p50/p95/p99, RSS pico, almacenamiento, conteos de intentos/rechazos, coste de validación y recuperación. Comparar misma política/horizonte con baseline; no declarar medición ni fijar hardware adicional. Gate cuantitativo de regresión según .01 (>10% reproducido requiere revisión), no cifra inventada de rendimiento absoluto.
| ID | Método / criterio de aceptación |
|---|---|
| E01 | 100 semillas, 10/100/1000 hitos, ventanas 100/500/1000 años; cero fechas fuera de intervalo, referencias inválidas, ciclos causales o contradicciones de anclas. Comparar coste con 3 hitos escritos y simulación por días sólo como referencia pequeña. |
| E02 | Inyectar muerte anterior, canon conflictivo, causa futura e imposibilidad de recurso; rechazo/fallback documentado, sin modificación parcial ni causas retroactivas en campaña viva. |
| E03 | Proyectar asentamiento desde hitos; cambio de versión no altera campaña previa; mismo input produce mismo resultado canónico, diferencias debidas sólo a reglas versionadas. |
| E04 | Visita A/B y B/A de 2/10/100 regiones sin eventos vivos; equivalencia por clave, referencias normalizadas y origen; mismo orden, bytes exactos. |
| E05 | Admitir, descargar actor visual, modificar estado lógico, restaurar y volver; mismo ID, cambios y obligaciones preservados, nunca reset. |
| E06 | Fallar lote en última referencia/SaveBudget; mundo, RNG, IDs, revisión y orígenes intactos; staging de plan externo no emite entidades. |
| E07 | Recoger objeto objetivo antes de visitar emisor; cuando se genere petición, reconocer objeto existente y estado legítimo; cero duplicados. |
| E08 | Destino imposible, actor sin autoridad, objeto destruido o fuera de acceso; no ofrecer o revalidar por regla, sin teletransporte ni recreación. |
| E09 | Dos actores compiten por objetivo, uno lo satisface; reservar sólo una vez cuando proceda, terminales coherentes, reintentos tras restore idempotentes. |
| E10 | Render de tres versiones textuales y localizaciones; mismo hecho/estado, no fuga de claves secretas ni cambios de RNG de simulación. |
| E11 | Humanoide, criatura sin manos, alada, sintética; sólo ranuras/capacidades compatibles, cero dependencia de asset; jugador/NPC paridad. |
| E12 | Pérdida de soporte anatómico con equipo y tarea; objeto conservado, capacidad y dependencias actualizadas, sin parte fantasma; fallo tardío atómico. |
| E13 | Prótesis compatible e incompatible, reparación parcial; origen e identidad invariantes, nueva capacidad no concede autoridad, restore exacto. |
| E14 | Lesión/recuperación fuera de escena, tasa cambia durante intervalo; mismo horizonte y entradas producen misma traza al trocear, usando INV-14. |
| E15 | Temperatura/atmósfera con cambio de tasa, umbral y simultaneidad; comparar pasos con integración exacta; no saltar alarma, C04. |
| E16 | Individuos de misma especie y culturas distintas; afiliación no deduce personalidad/autoridad ni propaga información; perfiles sin cultura no añaden trabajo. |
| E17 | Cambio institucional/reputación con evento raro; fanout acotado, sin matriz N² ni herencia automática de relaciones, persistencia. |
| E18 | Recetas con ciclo, conflicto de mixin, unidad incorrecta y versión distinta; rechazo determinista; definición resuelta reproducible. |
| E19 | 100 semillas, distribución por pesos predefinidos y combinaciones prohibidas; cero incompatibilidades, déficit explícito, límite de intentos; contraste greedy y oráculo offline pequeño. |
| E20 | Dos testigos discrepantes, archivo destruido, fallecido referenciado; proyección por observador no revela verdad oculta, recuerdos no se borran por destruir soporte, referencias históricas resuelven. |
| E21 | Necesidad real resuelta por NPC sin jugador; no misión fantasma ni recompensa doble; registrar terminal y continuidad tras restore. |
| E22 | Cascada ambiente de 1/100/1000 dependencias; preservar frontera y continuación al agotarse presupuesto; comparar categoría simple y modelo detallado antes de proponer este último. |
| E23 | Historia 1k/10k/100k hitos: medir bytes por hito, índice, query y carga; retención no deja referencias rotas; comparativa monolítico/segmentado con raíz única sólo .07. |
| E24 | 1k/10k/30k/100k entidades emitidas si límites autorizados; perfiles mínimo y ampliado, memoria, CPU, SAVE, restore; pruebas de 100k condicionadas a evolución de límites actuales, no subir constantes; latentes no son individuos. |
| E25 | Restauración entre procesos, pérdida de segmento, versión desconocida, fallo antes/después de raíz y reentrada de zona; validar íntegro o rechazar, no mezcla de checkpoints ni regeneración de vivos. |

## 5. Modelo de coste y decisión de no sobrediseñar
Estimación ilustrativa, no layout: 100k hitos * 64 B de registro fijo = 6,4 MB decimales, sin contar payload variable, índices, catálogo ni staging; 10k NPC * 32 B de override corporal = 0,32 MB, sin otros campos. Comparar con cuerpo completo por NPC y almacenamiento de relatos duplicados. Cotas son escenarios de benchmark, no compromiso de tamaño ni autorización de límites. Índice inverso de referencias proporcional a aristas reales, no matriz. Coste de admisión incluye copia/staging y serialización, no sólo muestreo. Conservar exactitud de origen y referencias aun si compactación no compensa. Si coste real no justifica complejidad, preferir hitos escritos, capacidades funcionales, plantillas pequeñas y ambiente categórico. 
Riesgos principales: incoherencia histórica, semilla como sustituto de SAVE, sobrecarga de retención, falso conocimiento, explosión combinatoria, inventario perdido por lesión, misiones imposibles y autoridad paralela. Controles: C01–08, límites SaveBudget, validación por perfil, pruebas E01–25 y revisión humana. No proponer nuevas fases sin dirección. No ejecutar experimentos ni Codex sin autorización. No certificar Qud ni CoreRPG por lectura documental.
