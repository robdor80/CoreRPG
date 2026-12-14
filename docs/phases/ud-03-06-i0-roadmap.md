# UD-03.06 — Autonomía, actividades, organizaciones e iniciativa
Fecha: 2026-12-14. Dirección Técnica. **Propuesta de hoja de ruta, no contrato ratificado ni autorización de código.** Base main 128af3108bd3b6379ff1e6f008713bd1c8e6ef54. I0–I7; D01–D10; P01–P42; G0–G8. Los identificadores son locales a .06. Ninguna prueba nueva ejecutada.

## 1. Auditoría y fuentes de autoridad

Prevalece [UD-02 C01–C08 y UDA01–14](https://github.com/robdor80/Videojuego_StarTrek/blob/757f83c49018951a625502f2a60c9494a5385257/proyecto/docs/architecture/host/UD_02_CONTRATOS_UNIVERSO_DINAMICO_v1_2026-11-29.md). Consultados directamente en GitHub: [control maestro](../control/ud-id-control-maestro.md), [mapa de transferencia](../control/ud-roadmap-id-transfer.md), [arquitectura](../architecture.md), actas e informes de incrementos abajo, índice INV-00 y entregables de transferencia de las investigaciones de §4. Auditoría documental focal, no auditoría de todas las líneas de código ni reejecución. Los estados de PR/CI prevalecen sobre encabezados históricos.

| Base | Capacidad acreditada y fuente | Límite que .06 no debe ocultar |
|---|---|---|
| .01 | [Baseline](ud-03-01-baseline-compatibility.md), fixtures históricos, Core-only/JSON, Windows/Linux y compatibilidad histórica | No activar pins de consumidor |
| .02 | [Cierre PC](ud-03-02-closure-pc.md), esquema, estado, efectos compuestos, guardabilidad y reserva RNG explícita | History v1 fail-closed con tipado; no introducir sidecar o mutación directa |
| .03 | [Cierre](ud-03-03-closure-pc.md), P01–P20, identidad/procedencia, admisión y reservas | No generar persona por visita, relato o necesidad; materialización y ciclo vital avanzado .07 |
| .04 | [G5](ud-03-04-g5-closure-pc.md), agenda única, causas múltiples, recibos, continuaciones, cruces exactos, invalidación, reservas, checkpoints y etapas | Perfil indexado C07 PASS; barrido completo FAIL en latencia a 10k. No certificar variante de barrido ni crear scheduler |
| .05 I1–I4 | [I1](ud-03-05-i1.md), [I2](ud-03-05-i2.md), [I3](ud-03-05-i3.md), [I4](ud-03-05-i4.md): bloque personal compacto/disperso B, manifiestos y política pura; episodios, conocimiento, afectos, relaciones dirigidas, objetivos plurales, contrafactual, fisiología funcional B4, recibos por receptor y guardabilidad | No hay selector autónomo, protocolo de propuestas productivo, organización operativa, carrera, economía/logística integral o UDA08 productiva. No asumir que B4 equivale a gestación/fisiología avanzada |
| .05 G5 | [Acta definitiva](ud-03-05-g5-closure-pc.md), [PR #70](https://github.com/robdor80/CoreRPG/pull/70) fusionada en SHA base de este plan; [CI push posfusión](https://github.com/robdor80/CoreRPG/actions/runs/49239302377) completada success 6/6: GCC, MSVC, ambos Core-only Release, ASan/UBSan Core y ContentJson/pack externo | Cierre administrativo .05 favorable. C07 físico 10k integrado indexado headless; no 30k completos ni autonomía simultánea, UE/HOST, ARM64, intercambio directo SO o disco frío |

10k MSI .05: avance 64 p95/p99 0,3231/0,3513 ms; guardar/cargar p95 162,8889/382,0098 ms; working set incremental 227,3984 MiB; archivo 21.718.701 B normal, 21.776.997 B bajo presión; tipado 15.987.703 B y margen mínimo con reservas 721.225 B. Cloud 1,009338/2,774070 ms, guardar/cargar 237,295652/548,904690 ms, RSS incremental 238,7617 MiB. No extrapolar a cargas .06. 30k completo rechazado en G4 por 4.833 B; variante parcial fuera de RAM/carga; sin nueva prueba. B4 10k: 84.259 episodios, 41.250 valoraciones, 19.999 objetivos, 10.000 perfiles B4, 40.000 celdas, 10.001 anclas. Mantener perfil acumulado como control; no ganar margen eliminando estado ratificado. El ZIP MSI original permanece en su custodia previa; acta Git es fuente, no se reaudita ZIP ahora.

**Inventario de interfaz localizado en el árbol base (validación detallada D02):** include/corerpg/{typed_state,typed_schema,procedural,temporal,timeline,commitment,psychology,memory,social,physiology,campaign_persistence,persistence_limits,knowledge,visibility,context_builder,action,resource_definition,world_state}.hpp. Reutilizar, no presumir firmas. .04 CRPGTIME v7; .05 B1 SAVE6/TIME8, B2 SAVE7/TIME9, B3 SAVE8/TIME10 y B4 SAVE9/TIME11 optativos. D02 ha confirmado la pareja vigente SAVE9/CRPGTIME11 contra transcode y contrato I4; ver [auditoría D01/D02](ud-03-06-i0-d01-d02-audit.md). Los documentos previos de I+D que describen .04/.05 como futuras son históricos; prevalecen las actas de cierre.

## 2. Alcance y arquitectura candidata

MVP: un mundo que funciona sin jugador, cámara ni LLM, con individuos emitidos persistentes que eligen, aceptan/rechazan, trabajan, descansan, aprenden, se relacionan, cooperan, consumen/transforman/transportan recursos, plantean proyectos y reaccionan. Genérico para aldea, nave, taller o ciudad. No exigir que todos deliberen en cada tick. Juego cerrado/pausa no avanzan por wall-clock: HOST solicita avance autorizado conforme C04. El jugador puede intervenir con las mismas reglas de estado y autoridad, no tiene por qué usar el mismo selector de acciones.

Flujo lógico: evento/frontera/invalidation de .04 → vista autorizada .05 del actor → filtros duros (conocimiento, capacidad, autoridad, disponibilidad, tiempo/medios) → candidatos locales acotados → utilidad/elección BDI ligera determinista → propuesta versionada, nunca efecto directo → validación del dominio confiable y commit Core → agenda/actividad/reserva → recibo acreditado → conocimiento/experiencia/relación de cada receptor según reglas y ACK → siguiente frontera. Consultas puras; no consultar Inspector para decidir. Si no hay alternativa: bloqueo tipado no revelador, próximo wake por dependencia o tick futuro, no busy loop. Empates y aleatoriedad por propósito canónico, sin reroll al restaurar. Si se permite LLM, HOST propone con input autorizado, deadline lógico y fallback; input externo aceptado persistido para replay, nunca modifica estado.

Actividad propuesta: ID estable, tipo/versión, actor, participantes con aceptación individual, objetivo/causas, ámbito, ventana/duración, requisitos, prioridad, recursos, cursor de etapa/intento y estados C06. No duplicar la máquina de compromisos .04: D02 determina extensión/adaptación mínima. Reserva mínima de capacidad/intervalo, custodia, tránsito y ubicación únicos, llegada validada; propietario lógico independiente de pose o animación. Efecto de etapa y recibo son indivisibles; ACK posterior no repite efecto. Si múltiples receptores: cada recepción acreditada conforme .05; no prometer multi-receptor indivisible donde no existe, distinguir efecto de dominio atómico de entrega individual. Conservación de saldos/cantidades por transacción, excepción fuentes/sumideros explícitos del pack; prohibir negativos, duplicación y overflow. Representaciones derivadas reconstruibles; no segundo ledger, inventario, reloj, RNG, grafo social ni escritor. No fijar firmas/codec/valores numéricos ni dependencias nuevas ahora.

Core valida invariantes y posee estado/agenda; política confiable versionada (pack/reglas) declara semántica y alternativas; HOST orquesta avance, entradas autorizadas, proyección, I/O y reconciliación visual. Sin UE/Godot, scripts arbitrarios ni dependencias gráficas en Core. Política pura sin I/O/clock real. Pack define turnos, profesiones, anatomía, reglas legales, culturas, precios/monedas si los hay, catálogos, recursos, recetas, capacidades, grafo lógico y métodos. No imponer dinero, pareja, carrera jerárquica ni modelo humano universal. S0 agregado no emitido no tiene biografía individual; S1 vida individual sin actor 3D; S2 resolución lógica explícita; S3 representación no autoridad. Misma fidelidad, inputs y semilla ⇒ misma traza aunque cambie cámara; no exigir trayectoria idéntica entre fidelidades ni tras intervención real. Proteger identidad/efectos en todas.

## 3. I0 — hoja de ruta y estudios de viabilidad (D01–D10)

Esta PR entrega la hoja de ruta; los estudios profundos y prototipos sólo se abren mediante orden posterior. Prototipos de viabilidad aislados, si se autorizan, no son implementación productiva. Antes de G0:

| D | Resultado requerido / comparación / aceptación |
|---|---|
| D01 | Congelar SHA, contratos, suite y perfiles .05; matriz C01–C08/UDA y mapa de transferencias; clasificar implementado/propuesto/no existente. Comprobar cambios posteriores, .06 no depende de INV14 completa para permisos genéricos. |
| D02 | Inventario de API/codec/rutas reales .02–.05 con archivo/símbolo, ownership, recibo/ACK, transacción, reservas, conocimiento y validadores. Gap por P, estrategia de reutilización y rechazo; sin asumir RNG/composite o atomicidad multi-receptor. |
| D03 | Comparar Utility AI con BDI ligero (baseline recomendado filtros + utilidad + intención), FSM/procedimiento, HTN acotado y GOAP local opcional. Oráculo de decisión, topes candidatos/expansiones, desempate, motivo de bloqueo, estabilidad y coste. Elegir sólo tras contraste; no solver global. |
| D04 | Comparar estructuras dispersas/compactas en estado único: claves estables por actor/actividad/organización, índices inversos por capacidad/demanda/lugar/dependencia, estado de tarea y cursor. Comparar copia, staging, acceso, snapshot, cardinalidades y coste de reconstrucción; no una entidad por paso ni tabla N². |
| D05 | Presupuesto provisional decidido 64/64/32/256 MiB (§13); análisis histórico 16/32 (§6), guardabilidad en I1/G1 y deuda .07 sin tocar constantes ahora. |
| D06 | Contrato lógico de actividad/operación, tránsito, affordance, aprendizaje, cooperación y recibos, diagramas de transición y autoridad; matriz de fallos en reserva/etapa/ACK/restore. |
| D07 | Política de interacción y declaraciones #71: separación de cuatro vistas, consentimiento, privacidad, revocación, cese unilateral; contratos de organización, autoridad, expedientes y contribución. Fixture social adversarial. |
| D08 | Economía/producción/logística y proyectos: balances, custodia, reservas, recetas, permisos, déficits, objetivos/proyectos versionados; separar conocimiento, diseño y capacidad instalada. |
| D09 | Plan de perfiles/medidas y oráculos independientes, presión activa, campañas y no interferencia; escenarios neutral, nave, aldea; umbrales y cardinalidades antes del código, presupuestos de trabajo por tick, starvation y recuperación. |
| D10 | Dictamen G0 con decisiones del propietario, propuesta de contrato I1, interfaces .07/.08/HOST, riesgos y límites, cronograma por dependencia sin estimar fechas; pruebas P01–P42 y trazabilidad I+D. |

Ratificar la hoja de ruta en esta PR no equivale a G0 ni inicia I1. G0 exige entregables D01–D10, decisión explícita de propietario sobre cuotas/versionado/arquitectura si procede y nueva orden.

## 4. Transferencia de I+D y estado

Consulta directa de entregables de transferencia, no toda la bibliografía ni reejecución de protocolos. Selección documental no es certificación de implementación ni autorización de algoritmos o fórmulas. Las pruebas siguientes consolidan oráculos, no multiplican laboratorios.

| Investigación / evidencia | Estado y transferencia .06 / prueba |
|---|---|
| [INV-02 diseño](../investigacion/INV-02_Stanford_Google/INV-02_Diseno_implementable_Cognicion_CoreRPG_v1.md) | Archivada/evaluada #23. Cognición desde memoria autorizada, objetivos y plan, LLM opcional; I1/I2/I6, P01–12/P31–36. |
| [INV-03](../investigacion/INV-03_RimWorld/01_Informe_tecnico_RimWorld.md) | Favorable documental; RW01/04/05, RW06/09 integrados con INV11.01 como referencias de diseño. Prioridades/needs, aceptación independiente, trabajo y fronteras; I1/I2/I7. No atribuir algoritmos propietarios. |
| [INV-04 SHD30+](../investigacion/INV-04_Shadows_of_Doubt/07_Autonomia_narrativa_y_arquitectura.md) | Archivada #31/#32; compromisos, objetivos, hábitos, servicios, tránsito, reacción y privacidad; I1/I2/I3/I6, SH-E46/47 y vertical observador. |
| [INV-05 X4](../investigacion/INV-05_X4_Foundations/05_Ampliacion_final.md) | Cerrada documental #28/#30; X4-01–23, E01–14 y F01–11 no ejecutados; jerarquía, asignación, objetivo institucional, economía, logística, territorio/contingencias; I3–I7. Conservar evidencia parcial; no solver sectorial por defecto. |
| [INV-06 CK01–18](../investigacion/INV-06_Crusader_Kings_III/05_Fichas_transferencia.md) | Archivada #37; CK08–13 ausencia, puestos y sucesión, competencia y credencial, grupos, proyectos, elección; I1/I3/I6/I7. Sin ensayo. |
| [INV-07](../investigacion/INV-07_Caves_of_Qud/04_Diseno_transferencia_experimentos.md) | Cerrada documental #40, 25 protocolos pendientes; objetivo ambiental, capacidad corporal y receta, I1/I2/I4/I7; historia/ciclo vital .07. |
| [INV-08](../investigacion/INV-08_Kenshi/04_Arquitectura_y_validacion.md) | Archivada #43; K01–26 pendientes; aprendizaje por práctica real, vacancia, productividad, salud/capacidad, oportunidades causales; I1–I7. |
| [INV-09](../investigacion/INV-09_Estudios_Cientificos/08_Arquitectura_observador_validacion.md) | Narrativa archivada; hipótesis/SC01–64/E01–64 candidatas, no ejecutadas; observador pasivo, comunicación semántica, ocio/amistad/pareja, decisiones parciales, cooperación, diversidad; I1–3/I6–7. Las filas históricas «pendiente» significan validación no ejecución, no ignorar aportes. |
| [INV-10 A](../investigacion/INV-10_Cognicion/01_Arquitectura_inteligencia_aprendizaje.md) y [C](../investigacion/INV-10_Cognicion/03_Aficiones_intereses_comunidades.md) | Seleccionada documental #55, X1–X4 pendientes; BDI ligera, utilidad, hipótesis acotadas, aprendizaje, mentoría, competencia distinta de gusto, intereses múltiples, recomendaciones e invitaciones, círculos/club opcional, HTN/CBR acotados. I1–3/I6–7. |
| [INV-11.01](../investigacion/INV-11_Escalabilidad/INV-11.01/01_Informe_simulacion_temporal.md) | Archivada #26; fronteras exactas, equivalencia paso a paso, dependencia e índices, no tick global; I1–I7; .04 ya acredita infraestructura, no toda actividad nueva. INV11 general continúa; escala/segmentación .07. |
| [INV-11.02 dictamen](../investigacion/INV-11_Escalabilidad/INV-11.02/04_Dictamen_Control_Maestro.md), [transferencia](../investigacion/INV-11_Escalabilidad/INV-11.02/03_Transferencia_y_validacion.md) | Ratificada documental #57, transferencia #58 fusionada según INV00. OP01/04/05/06/11 I2; OP02/03/06 I3; OP07 I6/I7; OP08 HOST, OP09/10/11 .07/.08. V1–V5 no ejecutadas. Déficit explícito, cobertura efectiva, tránsito, affordance, handoff, efecto único. |
| [INV-14/14.01](../investigacion/INV-14_Fisiologia_Persistente/README.md) | #36 cerrada sin merge; documentación original conservada/regularizada en main. Planificada, no investigación científica completa; .05 B4 funcional certificado en su alcance. I2/I3/I7 señales de capacidad, cuidado, ausencia, permisos parentales genéricos, relevo/reincorporación; no asumir gestación, natalidad, anatomía compleja o normativa; .07/INV14 pendientes. |
| [INV-15 dictamen](../investigacion/INV-15_Innovacion_Autonoma/06_Dictamen_final_Control_Maestro.md), [viabilidad A1–A12](../investigacion/INV-15_Innovacion_Autonoma/05_Matriz_viabilidad_Core_y_oraculos.md) | Ratificada #57, transferencia #59 fusionada (metadatos GitHub, aunque índice antiguo diga pendiente). A1–A12 no ejecutados. I1 oportunidad por evidencia; I2 prueba/experimento con resultado incluso negativo; I3 equipo/revisión/autorización; I4/5 prototipo y medios reales; I6/7 proyecto e hipótesis/abandono. Recombinación modular sólo tras vertical válida, beneficio y coste medido; no progreso automático ni ciencia universal. |

Se preserva INV01 como referencia de identidad/vida emergente, sin nueva investigación. En cada contrato de incremento concretar IDs de protocolo y casos de prueba, sin declarar todos los protocolos históricos ejecutados por analogía.

## 5. Incrementos y paquetes verificables

Mantener los siete incrementos de Control Maestro, sin octavo social ni científico. Seis paquetes por incremento son cortes de trabajo/revisión, no seis PR obligatorias ni seis subsistemas. Cada P implica prueba positiva, negativa y donde aplique save/restore a ambos lados de frontera y regresión acumulada. Contrato de cada I ratificado antes de código. Dependencia lineal por interfaces: .03/.04/.05 → I1 → I2 → I3 → I4 → I5 → I6 → I7 → G8. I4/I5 pueden diseñarse conceptualmente pero no abrirse en paralelo a dependencia no ratificada. I7 consolida; las garantías de recuperación se exigen desde I1.

### I1 — Decisiones autónomas (G1; depende G0)
| P | Trabajo / prueba de aceptación |
|---|---|
| P01 | Contrato de vista y candidato: sujeto, objetivo, versión, requisitos, causas. A/B/A mundos con conocimiento diferente o secreto no observable; misma vista produce misma elección y error; lectura sin RNG ni mutación. |
| P02 | Filtros duros antes de utilidad: capacidad B4, competencias, permisos/autoridad, acceso conocido, disponibilidad, medios y compromisos. Opción de máxima utilidad pero prohibida nunca seleccionada; revocación revalidada. |
| P03 | Utility acotada/BDI ligera, objetivos plurales, necesidad y preferencia separados de competencia; pesos enteros/versionados, desempate y stream. Dos perfiles eligen distinto sin arbitrariedad; saturación/overflow/cero candidatos. |
| P04 | Wake selectivo por frontera/invalidation; urgencia, cooldown, inanición, límite de evaluaciones y cursor. No N por tick; comparar referencia completa en fixture pequeño, mismo horizonte/troceado, no avanzar watermark sobre trabajo pendiente. |
| P05 | Memoria causal y aprendizaje de decisión; hipótesis/creencia no verdad, oportunidad social/científica legítima; afinidad dirigida e interés unilateral no aceptación. Contrafactual con resto igual cambia decisión por episodio acreditado; rumor equivocado produce elección válida desde su vista. |
| P06 | Intención persistente y propuesta mínima validada, sin ejecutar actividad compleja; paridad con intención jugador. Restore/replay, repetición request, rechazo sin efectos; piloto 1k/10k con densidad fijada G0. |

### I2 — Actividades, rutinas e interacciones (G2; I1 + .04 compromiso)
| P | Trabajo / prueba de aceptación |
|---|---|
| P07 | Procedimiento declarativo pequeño, máquina C06, paso/cursor/intento, recibo; no doble crédito tras caída entre efecto y ACK, caducidad y rechazo; efectos indivisibles por etapa. |
| P08 | Rutinas y agenda de trabajo, descanso, comida, entrenamiento y ocio; ventanas, prioridad, disponibilidad, reserva mínima/afordancias. Dos actores/una plaza: sólo uno la obtiene; liberar al cancelar/expirar, necesidad B4 y consumo real acreditado. |
| P09 | Tránsito lógico con origen/destino/ruta/ETA/capacidad/revisión, llegada verificable, slot y custodia. Cierre de ruta o acceso revocado invalida, no teletransporte por LOD ni uso remoto inválido. |
| P10 | Aprender hechos por canal válido, habilidad por práctica/enseñanza acreditada, mérito/contribución separados de gusto/XP. Repetir lectura o restore no otorga experiencia; práctica fallida sólo feedback permitido; cambios B4 desde hechos. |
| P11 | Interacción semántica, invitación, aceptación independiente, negativa/retirada, conversación privada, familia, amistad/hostilidad, citas, convivencia, recomendaciones, actividades y ocio compartidos; sesión común, efectos por receptor, sin romance obligatorio. 0/1/2 aceptaciones, terceros no aprenden sin canal. |
| P12 | Vertical UDA08 primera: dos NPC sin cámara/jugador/IA realizan actividades, compiten por recurso, uno rechaza, hechos y memoria cambian siguiente decisión. Experimento/receta de prueba con negativo/inconcluso; restore proceso nuevo y contrafactual, observador ausente/presente, mismo input. |

### I3 — Organizaciones y carrera (G3; I2)
| P | Trabajo / prueba de aceptación |
|---|---|
| P13 | Identidad institucional/puesto independiente de titular, pertenencia, roles, ámbito/territorio, cadena contextual de autoridad y delegación acotada. Ciclos, amplificación, expiración y revocación rechazados; pérdida de superior no borra organización. |
| P14 | Demanda indexada, turnos/cobertura efectiva, vacantes, credenciales/disponibilidad y arbitraje único. Dos demandas simultáneas, candidato inelegible y déficit explícito; turno no implica cobertura si ausente. |
| P15 | Equipo, roles, barreras mínimas, contribución y evaluación; mismo procedimiento I2, un efecto compartido, crédito por aportación, no por pertenencia. Colaboración/investigación y revisión independiente, permiso de despliegue distinto. |
| P16 | Carrera: experiencia, competencia, credencial, mérito, evaluación, vacante, autoridad; formación, nombramiento/ascenso/destino, expediente autorizado, conflictos de interés; negativa válida. Ineligible nunca asciende por afinidad, cambio de puesto no altera identidad. |
| P17 | Ausencia, baja, permisos (incl. parentales genéricos), cuidado, relevo/suplencia, reincorporación; ausencia no igual vacante, delegación acotada; sin diagnóstico privado. Dos ausencias y relevo real, restauración y retorno sin asignación doble. |
| P18 | Registro institucional configurable #71: declaración/confirmación o acreditación legítima, pendiente/disputa/rechazo/expiración, alta/rectificación/cese, fechas efectiva y registro, autoridad/plazo, proyección autorizada. Dos expedientes derivan de una verdad registral, no de sentimientos. Vínculo no declarado invisible al mando sin evidencia; cese unilateral no bloqueado. |

### I4 — Economía y producción (G4; I2/I3)
| P | Trabajo / prueba de aceptación |
|---|---|
| P19 | Recursos/stock/custodia y unidades versionadas, conservación, fuente/sumidero explícito, reserva vs propiedad, política sin moneda y con moneda declarada. Rechazo de unidades incompatibles, overflow, inventario negativo y doble reserva. |
| P20 | Recetas/cadenas de transformación, entradas/salidas/subproductos, costes y capacidades, paso confirmado; reservar antes de consumir, fallo tardío atomicidad; no duplicar materia ni crear por lectura. |
| P21 | Productividad por instalación, medios, competencia, capacidad y tiempo; integración exacta entre fronteras sólo donde demostrable, trabajo compartido y rendimiento variable acreditado. |
| P22 | Demanda y déficit, asignación de recursos por autoridad y prioridad, capacidad productiva e instalaciones. Dos órdenes compiten; no stock futuro gastable ni doble contabilidad. |
| P23 | Prototipo/ensayo: hipótesis y diseño conocidos ≠ receta autorizada ≠ recursos ≠ instalación capaz. Resultados negativos consumen sólo lo ejecutado, revisión y producción autorizada. |
| P24 | Vertical taller/nave: producir, consumir, interrumpir, reanudar, verificar ecuación de balances por recurso y ledger derivado, replay/restore bajo presión. |

### I5 — Comercio y logística (G5; I4)
| P | Trabajo / prueba de aceptación |
|---|---|
| P25 | Oferta, petición, intercambio/transferencia autorizada, condiciones, cantidad/contraprestación si aplica. Actor no mueve stock ajeno; fracaso atómico y dedup. |
| P26 | Demanda y abastecimiento: búsqueda local/indexada, disponibilidad y coste, abastecer según prioridad, déficit sin alternativa. No mercado global omnisciente. |
| P27 | Transporte/manifest/custodia en tránsito, origen/destino, ETA/route, reserva en origen y capacidad destino; exacta conservación en tránsito y llegada. |
| P28 | Distribución y cadena de suministro acotada, entregas parciales con recibos diferenciados, stocks reservados, dependencia producción/transporte/recepción; ciclos de dependencia rechazados o bloqueo explícito. |
| P29 | Incidencia/revocación durante transporte, cambio de destino autorizado, pérdida explícita por regla, devolución/rechazo, sin teleport ni doble custodia; restaurar cada etapa. |
| P30 | Vertical multiubicación y multipack, producción→transporte→consumo, déficit, comercio sin y con moneda si fixture exige, balance global e identidad causal, prueba de escala activa. |

### I6 — Iniciativa, proyectos y misiones emergentes (G6; I1–I5)
| P | Trabajo / prueba de aceptación |
|---|---|
| P31 | Generar objetivo/propuesta desde necesidad, oportunidad observada, déficit o meta personal/institucional, idempotencia/cooldown; no misión prefabricada por cámara. |
| P32 | Intención persistente y descomposición jerárquica acotada (HTN/métodos declarados), nodos/roles/precondiciones, límite profundidad/expansión y fallo explícito. No duplicar selector/agenda; GOAP sólo condicionado. |
| P33 | Proyecto individual/colectivo, compromiso, autoridad, solicitud/negativa/delegación y coordinación por demanda; iniciativa no es permiso, ausencia de autoridad no fabrica misión aprobada. |
| P34 | Iniciativa afectiva/social, proyecto de vida, reuniones y círculos informales; club ligero sólo si justificado, propuesta al jugador o NPC sin tratamiento privilegiado, cada participante decide y puede retirarse. |
| P35 | Investigación/innovación: hipótesis legítima, experimentos/recetas, evidencia y revisión, autorización separada, recursos y contribución; descubrimiento no garantiza éxito ni capacidad. Modular opcional sólo con validación de fixture INV15 y beneficio medido; si no, diferir con decisión explícita. |
| P36 | Vertical emergente multipack: demanda real→objetivo→plan→equipo→actividad→resultado→consecuencia acreditada. Alternativas, negativa, abandono y efecto de experiencia posterior; rastrear causa sin fuga. |

### I7 — Adaptación, estabilidad y recuperación (G7; I1–I6)
| P | Trabajo / prueba de aceptación |
|---|---|
| P37 | Interrupciones y contingencias, orden normativo en empate, cancelación/preempción en frontera segura, conservar prefijo, revalidar permiso/recursos; no borrar terminal. |
| P38 | Replanificación acotada y casos de experiencia, backoff por dependencia, hipótesis rival y abandono; no espera infinita ni cascada ilimitada; déficit/resolución explicables sin secretos. |
| P39 | Handoff/relevo real con cursor e intento, titular nuevo sólo si elegible y disponible, liberar reserva anterior, ausencia/reincorporación; efectos/crédito por contribución no por reanudación. |
| P40 | Recuperación social: conflicto, reconciliación, separación unilateral, ajuste de compromisos/convivencia/cuidado/registro sin forzar aceptación ni borrar historial; privacidad, revocación y consecuencias institucionales competentes. |
| P41 | Fallos de asignación, presión de cuotas, save/restore entre procesos en todos estados, rechazo futuro/corrupto, compatibilidad histórica, incertidumbre de publicación conforme C08 y bloqueo de mutación; oráculo independiente, dedup/ACK y no interferencia. Pruebas de publicación física profunda .08. |
| P42 | Banco acumulado UDA08, trabajo/cuidado/ocio/producción/logística/proyecto e interrupciones simultáneas; 1k profundo/10k integrado activo + controles .05, equivalencia con referencia pequeña, cámara/LLM ausentes, presupuesto y evidencia para G8. |

## 6. Presupuesto provisional y escalabilidad (D05/D09)

Cuotas vigentes observadas en G5 .05: tipado 16 MiB, agenda 16, orígenes 32, raíz 64 MiB efectiva; C07 snapshot referencia 128 MiB. El 16→32 MiB es estudio, no modificación ni garantía de admisión. 15.987.703 B tipados cargados/comprometidos frente a 16.777.216 B (margen instantáneo aritmético 789.513 B; margen mínimo registrado con reservas 721.225 B ≈0,69 MiB). Con 32 MiB y mismos cargos mínimos quedarían 17.498.441 B ≈16,69 MiB; sólo aritmética. Las cuotas no son sumables como derecho de uso: 16+16+32=64 y 32+16+32=80 MiB antes de overhead. Raíz y reserva conjunta pueden rechazar antes; no elevar raíz, agenda, orígenes automáticamente.

D05 comparará A (16 actual), B (32 provisional), C (optimización compacta sin sacrificar semántica; combinar B si necesario). Matriz 1k/10k, 30k diagnóstico condicionado, fracciones activas y estados de propuesta/actividad/turno/recibo; cargo real por fila, índice, staging y reserva, cuotas y raíz ±1, ocupación concurrente y peores prefijos, compresión sólo estudio .07, pico working set/RSS, private commit, restauración/IO, tamaño serializado y tiempo de copia. Estudiar compatibilidad de lectores que rechazan exceso, versionado explícito, manifiesto/capability por perfil, migración de copia, no reinterpretar save antiguo, downgrade sólo cuando representable y validado; verificar lectores viejos fail-closed, archivo original intacto. No comprometer riqueza funcional arbitrariamente; si C07/guardabilidad no se cumplen, elevar propuesta con evidencia, no reducir semántica o subir límite silenciosamente. 32 GiB MSI y ~19,9 GiB disponibles en prueba headless no acreditan coexistencia UE5 ni autorizan romper objetivo 256 MiB.

Presupuesto de cómputo: medir D eventos, J invalidaciones, K candidatos, F efectos; objetivo coste proporcional a trabajo afectado (índices logarítmicos donde medidos), no escaneo por tick global ni N×J/parejas. Límite de candidatos, expansión, profundidad, longitud de planes, etapas, concurrencia, memoria/recibos y trabajo por lote se propone en D03/D09 y se ratifica antes de ejecutar. Cola equitativa con prioridad/edad acotadas según contrato y cursor estable; no sacrificar urgencias ni ocultar deuda de trabajo. Ningún cap inventado como límite normativo. Medir carga activa (residentes, actividades reales, proporción activa, densidad de relaciones, eventos, causas, reservas, demandas, etapas/actor, profundidad de cola y progreso); 10k residentes no equivale a 10k deliberaciones simultáneas. 30k avanzado no bloquea 10k, documentar rechazo/limitaciones; UDA10 y grandes latentes normativos siguen .07, no se derogan. Definir ticket de deuda D-06-STORE: revisión .07 I3/I4 de cuota temporal y snapshot, migración y consolidación; dueño Dirección Técnica, condición cierre tras equivalencia, continuidad y presupuesto ratificados, rollback seguro. No sidecar ni compresión como atajo.

## 7. Requisito transversal PR #71 y separación de datos

Fuente única de texto normativo de la decisión del propietario: [mapa reconciliado](../control/ud-roadmap-id-transfer.md#ud-0306--relaciones-interpersonales-e-institucionales--decisión-del-propietario-14122026). Se preserva literalmente el parche de cinco filas y la sección completa de #71, sobre main posterior, sin revertir cambios .05. Esta hoja lo operacionaliza en P05/P11/P18/P34/P40 y G8, no duplica normativa. Cuatro planos: realidad del vínculo (identidad, tipo/intervalo de vínculo voluntario), sentimiento/recuerdo y conocimiento individual dirigido, conocimiento social adquirido por comunicación/evidencia de cada observador, registro institucional por procedimiento. Propuesta, aceptación, relación formal y compromiso operativo son distintos. Ningún score, autoridad, convivencia o declaración concede consentimiento. Declaración formal configurable; obligación de informar no convierte al mando en Inspector ni impide terminar relación. Campo público autorizado mínimo, no sentimientos, orientación, diagnóstico, memoria íntima o causa secreta. Ausencia conocida/desconocido/no concedido distinguibles sólo internamente según C03; error público NOT_AVAILABLE. Probar contenido, conteo, errores, tokens, cursor, revocación y latencia diferencial (sin promesa de tiempo constante).

En Star Trek, S22 define obligación, categoría, plazo, excepciones, autoridad, procedimiento y garantías disciplinarias de comunicación entre integrantes de Flota; S05 consecuencias organizativas (alojamiento, destinos, guardias, permisos, conflictos); HOST proyección autorizada. No fijar normativa aquí ni modificar consumidor. La decisión institucional no puede alterar por sí sola el vínculo real. .07 retiene hechos/intervalos, filiación e historia; .08 prueba vertical social/profesional y paridad. Cierre de PR #71 después de fusión ratificada de esta hoja; no fusionarla por segunda vez, conservar historia.

## 8. Puertas, certificación y criterios comunes

| Puerta | Condición de apertura / entrega / ratificación |
|---|---|
| G0 | Tras aprobación del propietario de esta planificación y orden I0: D01–D10, decisión representación/cuotas/codec, fixture y contrato I1, criterios medibles, sin cambio normativo tácito. |
| G1 | G0 + I1 autorizado; P01–06; elección determinista desde vista, perfil y piloto acumulado. |
| G2 | G1 ratificada + contrato I2; P07–12, UDA08 primera vertical, persistencia y autoridad de actividad. |
| G3 | G2 + contrato I3; P13–18, cobertura/competencia y privacidad institucional. |
| G4 | G3 + contrato I4; P19–24, conservación/producción y resultado acreditado. |
| G5 | G4 + contrato I5; P25–30, transferencia/custodia y cadena. |
| G6 | G5 + contrato I6; P31–36, iniciativa real y proyecto acotado; decisión modular explícita. |
| G7 | G6 + contrato I7; P37–42, estabilidad y banco acumulado Cloud. |
| G8 | G7 ratificada; candidato exacto congelado y precertificación Cloud, autorización MSI específica; prueba física y auditoría de evidencia; dictamen y fusión sólo tras luz verde, CI posfusión para cierre administrativo. |

Cada gate G1–G7: PR separada, base y head SHA, contrato y pruebas registradas antes de implementación, diff revisión independiente, invariantes/no fuga, negativas y regresiones, CI completa en rama/PR aplicable, logs y CSV con manifiesto SHA-256, fallo/SKIP justificado sin convertir en PASS, golden independiente y paridad plataforma, presupuesto sin regresión injustificada; estado bloqueado si falla. No abrir siguiente I por calendario. Ratificación técnica no equivale a autorización de fusión; verificar árbol integrado y CI posfusión. Si cambios de codec/contrato o alcance, elevar al propietario; sin alterar histórico. Conservar fixtures, oráculos, pins y evidencias originales.

### Criterios de aceptación acumulados y estrategia

- UDA01–07: conservar suite histórica, carga/guardado, rollback sin RNG/IDs/tick ni éxito falso, admisión única, orden/revocación, recibos/ACK, no omnisciencia. UDA08 **obligatorio** .06: dos NPC sin jugador ni IA con conflicto de recurso, rechazo y decisión posterior causal por memoria; no sólo demo scripted. Repetir proceso nuevo y cambio de observador/representación. UDA09–14 permanecen en puertas normativas .07/.08/UD-04; .06 aporta fixtures, no ratifica aquellas.
- C07 perfil integrado 10k: avance 64 p95 ≤10 ms, p99 ≤25 ms; RSS/working set incremental ≤256 MiB; save durable y load p95 ≤3 s; snapshot ≤128 MiB contractual; raíz efectiva histórica 64 MiB, objetivo técnico provisional 256 MiB tras implementación autorizada; cuota tipada/agenda/orígenes/raíz y reservas vigentes. No reducir densidad .05 para pasar; declarar perfil activo .06 ratificado en G0 y distinguir medidas por unidad de trabajo. Comparar 1k profundo, 10k .05 control, 10k .06 integrado con fracción activa graduada y picos adversos; 30k opcional diagnóstico. Registrar RAM privada y working set por separado, latencia/throughput/catch-up día/año simulado, colas, coste por evento/actor activo, índice/staging/bytes por elemento, control de inanición, distribución y semilla. ≥30 muestras por escenario para percentiles; publicar datos crudos, método de cuantiles y máximo, carga/temperatura si disponible, compilador/Release y entorno. No atribuir mejora al hardware sin prueba.
- Oráculo independiente paso a paso para fixture reducido; a escala comparar huellas lógicas canónicas, bytes de misma versión, RNG, causas/terminales, prefijo y restauración en proceso nuevo, consultas intercaladas, troceado y empates. Replay de input externo aceptado sin llamar IA. Fallos antes/después de reserva/commit/ACK, corrupción/truncado, versión futura, cuota y asignación, revocación, no interferencia. Escenarios adversos de doble efecto, crédito, custodia, autoridad y relación. No comparar latencias como huella lógica ni exigir traza igual si inputs/fidelidad cambian.
- Consolidar INV10 X1–X4, INV11.02 V1–V5, INV15 A1–A12 y familias de INV09/03/04/05/06/07/08 en matriz de P con identificador/oráculo exacto en cada contrato; no afirmar ejecución por correspondencia temática. V1 procedimiento/transporte, V2 asignación/equipo, V3 observador/proyección, V4 recuperación y V5 escala; A1–A12 iniciativa/evidencia/resultado/recursos/autoridad/versionado/replay; conservar pendientes de .07/.08. Pruebas funcionales neutrales y dos catálogos de ensayo sci-fi/fantasía sin assets ni pins; no triplicar código.
- Cloud: GCC/MSVC, Core-only Release en ambos, ASan/UBSan y JSON pack externo (matriz 6), pruebas focales, integración acumulada y banco reproducible. Una revisión de informe por incremento; escalar sólo al detectar problema. Si CI falla, no ratificar. G8 Cloud congela SHA de motor y runner, valida matrices rama/PR y smoke MSVC. MSI sólo una campaña física final por defecto con autorización, sin UE5 y perfilado comparable, ZIP de CSV/logs/summary/metadata/SHA256SUMS, recalcular cuantiles y hashes; ejecución adicional sólo si un riesgo no resoluble en Cloud lo justifica y se autoriza. No afirmar coexistencia, ARM64, UI ni disco frío sin prueba; .08/UD-04 cubren. Certificación final de esta UD no es certificación del videojuego.

## 9. Delegación y modelo recomendado (futuro; no uso en esta PR)

| Intervención | Modelo/razonamiento recomendado | Motivo / escalado |
|---|---|---|
| I0 documental D01–D10 | ChatGPT, sin Codex salvo prototipo expresamente autorizado; para éste Sol Alto | Escalar Astra Alto sólo para D02/D04/D05 si implica contrato, codec, causalidad o presión conjunta no resuelta. |
| I1 | Sol Alto | selector y tests; Astra Alto sólo frontera vista/RNG/determinismo si se demuestra dificultad. |
| I2 | Astra Alto para P07/08/09 y compatibilidad de compromiso/codec; Sol Alto P10–12 | Recibos, fronteras y reservas son críticos; separar bloques si reduce consumo y no rompe atomicidad. |
| I3 | Sol Alto; Astra Alto focal P13/P18 si autoridad/privacidad/estado registral requiere cambio arquitectónico | reglas/casos, no LLM runtime. |
| I4 | Sol Alto; Astra Alto focal en conservación/atomicidad P19–20 si no reutilizable | no nuevo ledger. |
| I5 | Sol Alto | custodia, cadenas y casos; escalar únicamente bloqueo causal o transaccional. |
| I6 | Sol Alto; Astra Alto focal P32/P35 si búsqueda acotada o persistencia exige diseño complejo | no motor científico universal. |
| I7 | Astra Alto P37–41 cuando afecte causalidad/recuperación/codec; Sol Alto fixtures y P42 | mayor riesgo de prefijos y presión de escala. |
| G8 | Sol Alto para runner, bancos y documentación; Astra Alto sólo anomalía crítica demostrada | auditoría independiente por Dirección Técnica; MSI tras permiso. |

Modelos son recomendación según nomenclatura y disponibilidad de Codex del propietario, no garantía de selección, uso ni cuota; no Astra Ultra por defecto. ChatGPT dirige, prepara contratos, comprueba CI/diff/evidencia y ratifica cuando corresponda; propietario aprueba alcance, decisiones críticas, fusiones y MSI. No ejecutar Codex ahora.

## 10. Interfaces posteriores, riesgos y decisiones

| Destino | Transferencia obligatoria; condición de no adelanto |
|---|---|
| .07 I1 | ciclo vital, nacimiento/filiación, envejecimiento, demografía y migración; vínculo/permiso/cuidado y señales B4 con identidad estable, sin simular gestación/nacimiento desde .06. |
| .07 I2 | historia y retención: actividad/autoría, experiencia, vínculos/declaraciones y vigencia, expedientes, recibos/causas/ACK y versiones; no perder referencias a hechos acreditados, no inventar pasado. |
| .07 I3 | escala, latentes, índices reconstruibles, presupuestos de deliberación, D-06-STORE, medir coste por evento y actor, 30k diagnóstico/objetivos UDA10 sin rebajar C07. |
| .07 I4 | snapshot segmentado/incremental, compresión, consolidación, recuperación raíz única, compatibilidad/migración; equivalencia con snapshot monolítico, preservar pendientes, custodia, vínculos y proyectos. |
| .08 I1–I3 | vertical neutral/Star Trek/Nimroel, campaña 365/730 días, observador pasivo, paridad, investigación/operación, no interferencia, escala, recuperación/persistencia segmentada, golden y regresiones multiplataforma. |
| HOST UD-04 / packs | OP08, proyección, agenda F04/H09/ABI y compatibilidad histórica; actor visual reconciliado con ubicación/actividad lógica, no animación autoritativa. S05 turnos/carrera y S22 normativa/declaración; otros dominios del pack. Pins, código y aceptación visual/productiva independientes después de .08. |

| Riesgo | Control y condición de bloqueo |
|---|---|
| Doble autoridad/agenda/recibo | D02, C01/C04, P07/P37–41; cualquier duplicación bloquea gate. |
| Explosión de candidatos, planificación, memoria o relaciones | D03–05, índices, presupuesto/cursor, caso pequeño referencia, no N²; déficit explícito y medición activa. |
| Cuota tipada / raíz / RSS | D05, reserva previa, pruebas ±1, compatibilidad, D-06-STORE; no pérdida de semántica ni elevación automática. |
| Omnisciencia por conocimiento, expediente, error o LLM | P01/P05/P11/P18/P40, A/B/A y revocación; no inferir aceptación ni revelar secreto por enlace o metadata. |
| Doble consumo/crédito, custodia o recurso ficticio | P07–30 y P39–42, conservación, causa/recibo, autorización, reintento/restauración. |
| Inanición, bloqueo, oscilación o cascada | P04/P32/P37–39, urgencia y backoff, tope de búsqueda, cursores y próxima frontera; oráculo de progreso. |
| Acoplamiento Star Trek y simulador enciclopédico | fixtures multipack, reglas específicas fuera de Core; sólo mecanismos reutilizables con beneficio demostrable. |
| Compatibilidad codec o regresión histórica | versionado explícito y fixtures v1–actual, reject fail-closed, rollback original, CI y revisión antes de fusión. |
| Falsa certificación por carga ligera o por extrapolación Cloud | D09 perfil congelado, control .05, fracciones activas, métricas crudas, auditoría G8 físico. |

Decisiones a someter al propietario: (A) hoja de ruta I0–I7, P01–42, G0–8 y uso de PR separadas; (B) representación/selector y contratos concretos tras D02–D04; (C) si procede 16→32 y cualquier cambio de raíz, C07, codec o contrato, con deuda .07 y plan de migración; (D) cardinalidades, carga activa, umbrales y perfiles G0, 30k opcional; (E) alcance modular/HTN avanzado/GOAP/club y cualquier funcionalidad adicional sólo tras beneficio medido; (F) autorización de cada incremento, modelo escalado, MSI G8, fusión y cambios de producto. No interpretar aprobación de esta hoja como autorización D01–D10 completa, código, nuevo presupuesto o fusión.

Excluido/diferido: simulación de 100k residentes cognitivos como condición .06, población latente masiva y demografía avanzada (obligaciones normativas .07 permanecen); genética/gestación/anatomía avanzada y morfología 3D; motor romántico separado, detalles íntimos explícitos, código penal universal; solver económico/mercado/planificador global, ciencia general sin reglas, IA generativa autoritativa, diálogo natural obligatorio; navegación 3D, movimiento/animaciones/voz/UI/UE/Godot, modificación de pins; segmentación/compresión/retención profunda, integración de producto, certificación Android. No excluir mecanismos genéricos necesarios de vida fuera de escena, cooperación, carrera, recursos y proyectos.

## 11. Estado de entrega
Sólo planificación y conciliación documental #71. No código, Codex, MSI, cambio de contratos/cuotas/presupuestos/pins ni inicio I1–I7. Cierre administrativo .05 comprobado por CI posfusión; .06 permanece pendiente de aprobación de esta hoja y orden separada de I0. G0–G8 y P01–P42 son propuestos, no ejecutados. Conservar historial PR #71 y cerrar sólo tras integración ratificada. Cualquier divergencia futura se resuelve sobre main vigente y mediante dictamen explícito.

## 12. Orden del propietario y desarrollo I0 — 14/12/2026
Luz verde expresa para desarrollar I0 mediante ChatGPT, sin Codex. Sustituye el estado histórico de apertura pendiente de la §11, no autoriza I1 ni fusión.

- [D01/D02](ud-03-06-i0-d01-d02-audit.md): auditoría directa y brechas de API/codec. SAVE9/TIME11 vigente; compromiso actual singular, efecto cerrado.
- [D03–D05](ud-03-06-i0-d03-d05-architecture.md): arquitectura candidata Utility+BDI, B+C dispersa/derivada, comparación analítica 16/32 y presión de agenda independiente. Datos históricos Cloud 10k max_root_reserved=33.065.065 B y max_agenda=5.258.408 B. Viabilidad empírica no medida.
- [D06–D08](ud-03-06-i0-d06-d08-domain.md): contratos lógicos de actividad, relaciones, organización, recursos e iniciativa.
- [D09/D10](ud-03-06-i0-d09-d10-g0-i1.md): matriz de aceptación y perfiles, propuesta G0 y contrato lógico P01–P06. G0 permanece pendiente de decisiones y viabilidad; no se ha ejecutado ningún prototipo.

Se propone R3 10k con participación acreditada de todos durante horizonte definido, no 10k sólo residentes pasivos; 30k diagnóstico. Mantener C07 y todas las garantías. La ampliación de tipado no resuelve automáticamente terminales de agenda; estudiar conjunto antes de fijar. Sin cambios de motor, presupuestos, contratos ni pins. No fusionar hasta dictamen y autorización expresa.

## 13. Decisión D05 — prioridad funcional .06
El propietario acepta ampliar techos provisionales (tipado 64, agenda 64, orígenes 32, raíz 256 MiB), preservar perfiles históricos y posponer optimización profunda a .07. No piloto independiente; validación en preflight y pruebas ordinarias I1/G1. [Decisión y condiciones](ud-03-06-i0-d03-d05-architecture.md#decisión-del-propietario-d05--14122026). C07 intacto, incluida referencia de archivo 128 MiB; 256 MiB de raíz no es criterio PASS. Esta decisión sustituye las recomendaciones previas de estudio/piloto 16/32 de §§6/12. D01–D10 documentados, D05 cerrado documentalmente; G0 pendiente de dictamen y orden I1. Sin cambios funcionales ni fusión.
