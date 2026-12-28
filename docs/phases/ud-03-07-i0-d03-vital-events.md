# UD-03.07 · I0 · D03 — Fuente vital auténtica y trazabilidad
Candidato documental para G0. Base funcional afc9d7c727723ed6d67a330c80747de0bbc6042b. Depende de [D01](ud-03-07-i0-d01-inventory.md), [D02](ud-03-07-i0-d02-lifecycle.md), UD-02 C01–C08 y contratos .04–.06. Sin implementación ni cambio de formato. Responde a la transferencia de fuente vital productiva no certificada en G8.

## 1. Fuente y autoridad
Un acontecimiento vital auténtico es consecuencia de una transición validada y confirmada por Core en su única frontera de autoridad. No es una narración, observación, solicitud HOST, cruce previsto, resultado de prueba, ni inferencia posterior de una fotografía del estado. HOST aporta solicitud autorizada y procedencia; pack aporta reglas versionadas y parámetros; Core valida, decide, ejecuta y registra. No se crea un segundo motor de eventos, reloj, RNG ni registro mutable de verdad. Una notificación externa es una proyección de un hecho confirmado, nunca su origen. Sin dependencia de cámara, jugador presente, LLM o producto.

## 2. Catálogo semántico candidato
| Clase | Fuente y efecto mínimo |
|---|---|
| Admisión inicial | Admisión validada de identidad con procedencia authored/procedural; no acredita nacimiento previo. |
| Nacimiento | Resultado confirmado de proceso reproductivo autorizado (D04), identidad nueva, edad inicial cero, población y filiación coherentes; no materialización de latente preexistente. |
| Cambio de etapa | Cruce temporal vigente o transición autorizada por perfil, etapa anterior/nueva, efecto de elegibilidad. |
| Cambio de tasa vital | Regla y causa autorizadas, ancla previa y nueva, generación, continuidad del valor. |
| Inactivación/reactivación | Cambio tipado confirmado; no altera edad ni implica fallecimiento. |
| Fallecimiento | Transición terminal validada, causa y tick, barrera de actividad y obligaciones pendientes de resolución. |
| Migración | Cambio demográfico autorizado, no mera localización o fidelidad; D04 define balances. |
| Materialización/archivo | Operación de representación o retención con procedencia; no nacimiento/muerte. |
| Corrección de dato | Nuevo hecho autorizado que referencia el anterior; nunca reescribe el hecho histórico confirmado. No resucita ni modifica retrospectivamente el prefijo. |

Gestación, pérdida gestacional, filiación y cuidados serán concretados en D04; D03 solo exige fuente, causalidad y frontera comunes. Hechos sintéticos previos a campaña llevan procedencia explícita, no se promocionan a hechos auténticos por importación.

## 3. Identidad, causalidad y contenido
Identidad lógica candidata: campaña + identificador monotónico de acontecimiento confirmado (o identidad equivalente derivada sin colisiones de agenda/ordinal, a demostrar antes de fijar wire). Distinta de EntityId, request_id, identificador de intento y generación temporal. Clave de idempotencia estable de operación vital: campaña, origen autorizado, identidad de operación y ordinal semántico cuando proceda. No usar solo tick, sujeto o hash de contenido como identidad. Una operación puede emitir varios hechos ordenados. Identidades no se reutilizan tras archivo, fallo o migración de formato; no exigir continuidad sin huecos si se reservan IDs antes de commit, pero jamás exponer como confirmado un ID provisional.
Campos conceptuales mínimos: identidad, tipo/version, tick y orden causal, sujetos/roles, fuente y autoridad, regla/versión, referencias causales tipadas, revisión antes/después, resultado y datos mínimos para acreditar transición, huella canónica de solicitud y resultado. Datos privados separados de proyecciones públicas. Referencias a identidad emitida, no punteros de memoria. Causas requires_success y association mantienen semántica existente; una asociación no autoriza efectos. Causa anterior en orden total, sin ciclos ni referencias futuras; raíz autorizada explícita. Los hechos históricos sintéticos pueden tener fechas anteriores, pero su registro en campaña no retrocede reloj ni orden de confirmación.

## 4. Frontera transaccional
Secuencia lógica, no API:
1. Admitir solicitud, comprobar campaña, principal, autoridad, procedencia, versión, identidad de operación y huella; resolver duplicado antes de consumir RNG o reservar recursos.
2. Validar estado, generación, causas, precondiciones y límites; reservar presupuesto conjunto para efectos, recibo, hecho, dependencias y continuaciones. Rechazo de capacidad no debe dejar un hecho vital parcial.
3. Preparar candidato aislado con cambios de mundo, RNG, agenda, memoria objetiva/observaciones autorizadas, población, historia y recibos aplicables. Validar invariantes cruzados y consecuencias inmediatas.
4. Confirmar una frontera indivisible lógica. El hecho vital y el estado que lo acredita se publican juntos o ninguno; no publicar primero una notificación. Si se usa publicación durable, no declarar durabilidad hasta confirmación del mecanismo existente o su extensión validada.
5. Entregar proyecciones autorizadas después del commit; reintentos de entrega no repiten efectos. Las continuaciones de limpieza son operaciones causales independientes, acotadas y persistentes; no reabren la transición original.
Fallo previo a commit: estado, reloj de frontera, RNG, IDs confirmados y hechos sin cambio; el protocolo puede registrar rechazo neutral conforme a agenda sin convertirlo en acontecimiento vital. Un fallo de dominio válido puede tener efectos propios autorizados (p. ej. pérdida gestacional) y debe distinguirse de fallo técnico. Fallo tras commit antes de ACK: recuperar identidad/resultado confirmado y responder sin nueva ejecución. Publicación durable incierta: bloquear mutaciones y recuperar generación autoritativa; no volver a ejecutar ni escoger raíz antigua por conveniencia. No revertir prefijo confirmado. En avance por lotes, una frontera fallida no revierte fronteras anteriores.

## 5. Idempotencia y orden
Misma clave + misma huella canónica: devolver resultado previamente confirmado, sin nuevo ID, hecho, consumo RNG, crédito ni débito. Misma clave + contenido distinto: conflicto explícito, sin efectos. Intento técnico no confirmado puede reintentarse con misma clave; intento de dominio nuevo requiere identidad nueva y relación causal cuando proceda. No asumir que request_id de CompositeTransaction ofrece dedup durable. Conservar recibo o resumen verificable, huella y watermark de dedup al compactar; si una clave antigua no puede resolverse con certeza, rechazar de forma segura, no ejecutar como nueva. D05/D07 concretan retención y recuperación.
Orden total de ejecución existente AgendaKey(due,priority,id), más ordinal estable de hechos dentro de frontera. No introducir prioridad global de muerte que reordene perfiles históricos. Si muerte y actividad coinciden en tick, el orden autorizado determina resultado: actividad confirmada antes de muerte conserva efectos; después de barrera terminal no puede iniciar/continuar acto del fallecido. Muerte y cruce de etapa: aplicar únicamente cruces válidos antes de terminal; posteriores se cancelan/rechazan sin nuevo hecho vital. Cambio de tasa invalida cruces obsoletos por generación, no reescribe cruces confirmados. Nacimiento y pérdida gestacional incompatibles para la misma resolución: una única transición terminal del proceso, según precondición y orden. D04 fija el modelo de proceso. Los nuevos payloads deberán demostrar compatibilidad con prioridades existentes; no fijados aquí.

## 6. Consecuencias y visibilidad
La barrera terminal se confirma junto al fallecimiento. Toda ruta de acción/admisión/decisión/continuidad que pueda actuar por el sujeto debe consultar estado terminal, incluso con limpieza pendiente. Resolver reservas, cargos, compromisos, puestos, permisos y actividades mediante recibos y continuaciones .06; cada resolución con clave estable, causa y estado recuperable. No transferir bienes, tutela o autoridad sin regla y autorización. Efectos históricos anteriores permanecen. Si presupuesto impide confirmar barrera y obligación de limpieza conjuntamente, rechazar frontera sin efectos y reintentar conforme a política acotada; no admitir muerte parcial.
Registro objetivo no concede conocimiento a NPC. Proyectar solo observaciones autorizadas mediante mecanismos de conocimiento/memoria; rumor, testimonio y creencia conservan procedencia y pueden discrepar del hecho. Audiencia y permiso se validan en proyección; no revelar datos de filiación, salud o causa privada por índices, errores, IDs o dedup. La inspección técnica privilegiada no es vista de juego.

## 7. Contraste con código de base
- [timeline.hpp](../../include/corerpg/timeline.hpp), [agenda.cpp](../../src/agenda.cpp): AgendaKey, AgendaCause, AgendaReceipt, validación de causas anteriores y recibos, intentos y generaciones. Reutilizar semántica; no existe acreditación de payload vital productivo en G8.
- [composite_effects.cpp](../../src/composite_effects.cpp): valida request_id/principal/authority/provenance y prepara/publica estado tipado; reserva IDs en orden de efectos. No demuestra dedup durable ni atomicidad conjunta con historia, RNG y agenda; ampliar mediante frontera Core validada, no encadenar commits independientes.
- [history.hpp](../../include/corerpg/history.hpp), [history.cpp](../../src/history.cpp): HistoryFact actual representa selección cerrada de entidad, definición, relaciones y conocimiento, no un registro general de eventos vitales. HistoryArchive y CURRENT durable existentes, comprobación de generación y fallos antes/después de publicación. Extender/reutilizar sin alterar semántica de lectores anteriores; D07 decide layout.
- [temporal.hpp](../../include/corerpg/temporal.hpp): cruces con generación y causa; un cruce previsto no acredita transición consumada. [typed_state.hpp](../../include/corerpg/typed_state.hpp): Lifecycle terminal y transacciones; no presume cancelación transversal completa.
- D01 inventaría memory, knowledge, autonomy, commitments, organization, logistics y continuidad. Contrastar rutas completas en implementación; este documento no acredita cobertura de todos los escritores.

## 8. Oráculos candidatos (NOT_RUN)
| ID | Escenario | Resultado |
|---|---|---|
| VE01 | Solicitud sin autoridad, perfil incompatible o causa falsa | Rechazo sin efecto vital ni fuga. |
| VE02 | Admisión adulta/materialización/archivo | No emiten nacimiento o muerte falsos. |
| VE03 | Nacimiento confirmado con varios efectos y fallo inyectado antes de frontera | Todo o nada, sin ID visible parcial, RNG ni balance alterados. |
| VE04 | Misma operación repetida antes/después de save y ACK perdido | Un resultado y conjunto de hechos, mismo ID y huella. |
| VE05 | Misma clave con payload diferente | Conflicto sin mutación. |
| VE06 | Causa futura, ciclo, causa fallida requires_success | Rechazo causal, sin transición; association no concede permiso. |
| VE07 | Cruce obsoleto por cambio de tasa | Sin efecto ni hecho vital duplicado. |
| VE08 | Muerte/actividad/cruce en mismo tick, ambos órdenes autorizados | Prefijo conservado, barrera terminal, resultados deterministas. |
| VE09 | Limpieza de reservas interrumpida y restaurada | Una resolución por obligación, sin acto del fallecido. |
| VE10 | Fallo antes/después de CURRENT y ACK durable incierto | Recuperar raíz confirmada o bloquear; no fallback silencioso. |
| VE11 | Compactación seguida de replay antiguo | Dedup conservado o rechazo seguro, causas resolubles. |
| VE12 | Observador no autorizado, rumor contradictorio | No fuga; creencia no modifica verdad. |
| VE13 | Lote partido/continuo y cámara presente/ausente | Mismo prefijo de hechos, RNG y estado con igual modelo/entradas. |
| VE14 | Presupuesto agotado, overflow, múltiples hechos | Rechazo atómico o continuación válida; no saltar causas ni duplicar. |
| VE15 | Nacimiento y pérdida incompatibles, recuperación entre intentos | Única resolución del proceso y balance coherente (D04). |
Referencia independiente pequeña, pruebas de fallo multiproceso y regresiones acumulativas .04–.06; D08 concreta matrices y métricas. Mantener C07/D05 y UDA09/UDA10, sin elevar límites. Ninguna prueba ejecutada.

## 9. Decisiones y límites
Candidatos: registro causal objetivo de transiciones confirmadas, clave estable con huella, barrera terminal inmediata y limpieza acotada, orden existente de agenda, proyección posterior autorizada. No fijar wire, algoritmo de hash canónico, asignador definitivo de EventId, prioridades nuevas, política reproductiva, segmentación ni retención física. D04–D08 pendientes. Contraste focal de interfaces y cuerpos relevantes, no auditoría exhaustiva de escritores ni prueba de atomicidad existente. G0 conjunta conforme PGAD; Control Maestro ratifica. No fusionar ni iniciar D04.
