# INV-02 — Encargos Codex preparados por fase UD

**30/11/2026 | v1.0 | NO EJECUTAR TODAVÍA.** Complemento de `INV-02_Diseno_implementable_Cognicion_CoreRPG_v1.md` (en adelante ESPEC). Estos encargos son candidatos ejecutables, condicionados a la versión certificada del repositorio en el momento de iniciarlos. No son órdenes de modificar Core hoy. Copiar ESPEC al contexto de Codex (adjuntar o conservar ruta local explícita); el prompt solo no sustituye el contrato detallado. Si hay una revisión posterior ratificada de ESPEC, usarla. No lanzar todos a la vez.

## Modo de utilización

1. En la conversación correspondiente a UD, comprobar cierre y SHA de la dependencia, entregar ESPEC y elegir el encargo de abajo. No usar el SHA I2 de noviembre como base fija para trabajos futuros.
2. Abrir Codex Local con el repositorio de la fase, elegir GPT-6.2 High si está disponible para trabajo crítico (Medium para encargos acotados), anotar modelo efectivo. Pegar el bloque común y un bloque de encargo. La autorización de implementación/fusión seguirá el protocolo UD.
3. Cada encargo termina en PR Draft y evidencia. El propietario autoriza la fusión funcional; comprobar CI postmerge. Si no se dispone de dispositivo o dependencia, declarar bloqueo. No consumir cuota en repetir el estudio.

## BLOQUE COMÚN — pegar al inicio de cada encargo

```text
Actúas como desarrollador de CoreRPG/HOST según el repositorio y la fase indicados. Modelo recomendado GPT-6.2 High (Medium para tarea acotada si se especifica); registra el modelo realmente disponible/seleccionado. Lee AGENTS.md aplicable, contrato UD-02 vigente, documentación certificada de la dependencia, y el documento adjunto INV-02_Diseno_implementable_Cognicion_CoreRPG_v1.md (ESPEC). No confíes en nombres propuestos como APIs existentes. Verifica main/HEAD exacto, árbol limpio, PRs/dependencias certificadas y formato actual. Si ESPEC contradice contrato posterior ratificado, informa del diff mínimo necesario y detente si altera autoridad, compatibilidad, límites o semántica. No rediseñes los fundamentos desde cero.

Alcance: únicamente el bloque de encargo que sigue. No tocar pins de producto, ABI, oráculos históricos, datos QA de producción, ni otras fases sin autorización. C++20 portable, Core sin red, I/O externo, reloj de pared, motores gráficos o LLM. Un WorldState, RNG explícito, reloj y agenda autoritativos; un escritor. Content Pack declarativo y validador de dominio enlazado de confianza. No segundo almacén de verdad ni bypass legacy. Toda mutación validada, acotada y atómica. Las consultas de NPC/IA pasan exclusivamente por proyecciones autorizadas, no Inspector/History raw. Si hace falta cambiar formato, límites o contrato, documenta y solicita autorización antes del cambio incompatible. No aumentar límites para hacer pasar un fixture.

Implementa tests positivos y negativos primero o junto a la vertical. Conserva bytes de versiones anteriores, oráculos y fixtures de UD-03.01; ejecuta la matriz aplicable y el banco permanente sin alterar su protocolo. Mide banco nuevo aparte si corresponde. Fallo de asignación, revisión stale, permisos, referencias, duplicados, rollback y restore en proceso nuevo se cubren cuando el alcance los afecte. CI Windows/Linux Core-only y JSON/pack, ASan/UBSan, consumidores conforme gate, no simular PASS de Android físico. Si el p95/RSS histórico empeora >10% reproducido dos veces, documenta evidencia y detente para decisión. No fusionar por calendario ni modificar expectativas para ocultar fallo.

Entrega PR Draft separada o incremento explícitamente autorizado, título con fase/ID, SHA base y final, archivos modificados, pruebas PASS/FAIL/SKIP, comandos exactos, entorno, versiones, evidencias y riesgos. Documenta los COG/UDA satisfechos y pendientes. Si faltan dependencias, autorización, recursos o cuota, detente con estado exacto recuperable y sin declarar certificación. Limpia laboratorios temporales según política del repo, preserva manifiestos/evidencias. No fusionar sin autorización humana ni activar perfil rico en consumidor. No inicies siguiente encargo.
```

## R-03 — UD-03.03, admisión procedural y origen de perfil

**Repositorio:** robdor80/CoreRPG. **Dependencia:** UD-03.02-I3 certificada. **Modelo:** Medium o High si composición/codec complejo. **Alcance de I+D:** complementar la tarea principal .03, no abrir una fase independiente.

```text
Desarrolla R-03 como parte del alcance de UD-03.03. Implementa la infraestructura de recetas/admisión procedural conforme C02 y ESPEC §4.2: identidad por clave, semilla por propósito/version, atributos iniciales coherentes y anclas de origen con procedencia. Incluye fixture neutral de perfil personal (rasgos/valores discretos), no el almacén cognitivo de .05. Si no existe tipo de perfil final, devuelve candidato puro versionado y conserva la procedencia admitida; no crear estado social provisional que luego se duplique. Los atributos dinámicos nunca se regeneran al readmitir. Verifica A→B/B→A, payload idéntico, conflicto de versión, restore, reserva 50→2+48 y ausencia de IDs/RNG consumidos en rechazo. COG01/UDA03. No implementar emociones, relaciones cognitivas, memoria, LLM ni scheduler.
```

## R-04 — UD-03.04, agenda causal y derivación durable

**Repositorio:** CoreRPG. **Dependencia:** .02 certificada y orden de fases aprobado; base actual .03 si es la secuencia vigente. **Modelo:** High.

```text
Desarrolla la agenda conforme a UD-C04 y el diseño certificado de .04. Incorpora las necesidades de cognición de ESPEC §§5,6,8: evento confirmado con causas, orden estable por tick/prioridad/secuencia, trabajos derivados durables y acotados, dedup persistente, expiración/cancelación y reanudación por prefijo. Fixture sintético: evento emite dos trabajos de observación sin acceso a secretos; no es memoria real ni lógica social todavía. No dar por finalizado un evento si faltan derivaciones obligatorias, definir watermark y semántica de terminal. Prueba >4096 terminales, causa consolidada, revocación, empates, restauración y misma traza con presupuestos 1/7/64. COG11/UDA04/05. Respeta agenda vacía y oráculos F04 legacy; no desplegar dos schedulers ni tocar pin del HOST. No implementar perfiles ni emociones.
```

## R-05A — UD-03.05, estado cognitivo y relaciones dirigidas

**Repositorio:** CoreRPG. **Dependencias:** .02/.03/.04 según UD vigente, especialmente transacción multi-entidad y agenda certificadas. **Modelo:** High.

```text
Implementa el primer incremento de .05 conforme ESPEC §§1,3,4,8,11. Primero audita propiedad de datos y coste del staging actual. Propón ADR acotado para tablas esparsas compactas integradas en el único snapshot/transacción; justifica por qué no usar una entidad artificial por episodio/arista ni duplicar estado tipado. Si el codec, la capacidad o el ownership requieren decisión no ratificada, para después del ADR y medidas preliminares, no alteres contrato. Tras autorización, implementa perfil/estado personal mínimo y aristas dirigidas dimensionadas por pack, actualización determinista entera, lifecycle/referencias, efectos validados y persistencia vertical con compatibilidad histórica. No exponer lectura privilegiada como API NPC. Dos fixtures neutrales muestran diferentes valoraciones, asimetría, no reciprocidad, respeto distinto de afinidad y ausencia distinta de cero. COG02/03/18, UDA02/06. Incluye golden independiente y restore entre procesos, fallo al final tras varios efectos, prueba dedup si ya soportada. No implementar memoria episódica ni reflexión todavía. Estado tipado legacy no cambia de significado.
```

## R-05B — UD-03.05, memoria episódica, creencia y percepción autorizada

**Repositorio:** CoreRPG. **Dependencia:** R-05A certificado. **Modelo:** High.

```text
Implementa ESPEC §§4.1,5,8,9,11: episodios con owner, ticks observado/aprendido, tipos, fuente, importancia/valencia/confianza, referencias autorizadas, evidencia causal; creencias separadas de hechos; recepción de relato explícita y revisión por evidencia contraria. Reutiliza agenda y dedup de .04 para derivación acotada y commit atómico. Extiende proyecciones autorizadas sin reinterpretar legacy FactKind ni exponer Inspector. Límites antes de enumerar, paginación, desconocido≠ausente, memoria privada, revocación y stale. COG04/05, UDA06/07. Fixture testigo A, receptor B, tercero C, mundos con secretos distintos y proyección indistinguible para C; rumor no cambia hecho; restore conserva la procedencia y no reemite observación. Evalúa casos de efectos derivados mayores que límite por lote, con cursor y causalidad persistentes. Prueba negative por referencias ocultas y errores. No incorporar LLM, no inventar embeddings, no implementar planificador.
```

## R-05C — UD-03.05, recuperación, estados afectivos y reflexión

**Repositorio:** CoreRPG. **Dependencia:** R-05B certificado. **Modelo:** High.

```text
Implementa ESPEC §§5.1,5.2,6,9: retrieve puro desde vista autorizada, ranking entero 2*R+3*I+5*L, buckets por half-life, similitud tags, desempate estable, presupuestos y truncamiento; golden 2300/8124. No tocar last_access/RNG al leer. Necesidades y afectos por eventos y quanta de tick, mismo resultado troceado, salience accumulator, umbral/cooldown y reflexión estructurada con evidencia y contraevidencia. Retención/consolidación acotada de fixture sin destruir anclas; archive de producción queda en .07. Inspector social de sólo lectura, privilegiado, paginado, diagnóstico no usado para NPC/LLM. Incluye prueba pura que el recuerdo modifica una recomendación de confianza, sin implementar actividades completas. COG06/07/08, UDA06/07; no confundir hipótesis con hecho y no perder evidencias al consolidar. Mantén registro de decisiones por SHA; si se necesita cambiar persistencia, aplicar protocolo de autorización y golden. Cierra .05 sólo después de sus incrementos, CI y revisión autorizada.
```

## R-06A — UD-03.06, objetivos y decisiones autónomas

**Repositorio:** CoreRPG. **Dependencias:** .03/.04/.05 certificadas. **Modelo:** High.

```text
Implementa ESPEC §7–8 conforme C06. Objetivos persistentes, utility determinista acotada, candidatos desde vista autorizada, hard filters conocidos, elección estable, wait con next_due futuro, histéresis, replanificación. Planes cortos por plantillas, no GOAP general. Estado de actividades, reserva/liberación de recursos, aceptación/rechazo, caducidad y autoridad revalidados al commit, único scheduler .04. No depender de jugador, escena ni LLM. Fixture con B preferido por evidencia, C alternativa; recurso ocupado, negativa y revocación producen terminales y replanificación sin bucle, no mutaciones directas sobre otro NPC. COG10/11/18, UDA08. Prueba conflictos entre creencias y estado real sin filtrar secretos al actor. No expandir instituciones ni F11 desde Core.
```

## R-06B — UD-03.06, vertical social autónoma y persistente

**Repositorio:** CoreRPG. **Dependencia:** R-06A certificado. **Modelo:** High.

```text
Ejecuta e integra la vertical COG09/10/11 y UDA08 de ESPEC §13. Dos packs/fixtures de dominios distintos, guardia técnica y aldea: A/B/C viven sin jugador/IA, cooperan, observan, comparten relato, cambian arista y memoria, deciden de modo diferente por experiencia, pueden rechazar. Fixture contrafactual con evidencia ausente/contraria, disponibilidad y semilla iguales. Guardar inmediatamente antes de decisión y restaurar en proceso nuevo, comparar trazas con lotes 1/7/64. Causas y consecuencias auditables sin revelar secreto por proyección. Prueba de 25 agentes durante dos días lógicos como ensayo social neutral inspirado en Smallville; no exige replicar su fiesta ni demostrar equivalencia humana. Ampliación 100 agentes si pasa presupuesto, medir sin afirmar escala de producción. No realizar integración gráfica o LLM. Entregar evidencia de autonomía real, no escena escrita.
```

## R-07 — UD-03.07, escala y continuidad histórica

**Repositorio:** CoreRPG. **Dependencias:** .03–.06 certificadas. **Modelo:** High.

```text
Implementa C07 y ESPEC §§5.2,10–11. S0 agregado, S1 individuo persistente, S2 alta resolución, S3 representación externa; transición explícita sin regenerar identidad ni historia. Nacimientos/muertes/migración y tránsito conservan cantidades y causas; no archivar vivo. Completa retención de episodios/anclas y History/codec versionado sin pérdida y recuperación atómica; no sortear bloqueos History v1. Banco cognitivo separado: 25,100,1k,10k y estrés 100k residentes, 1M latentes separado; 10k/100k terminales, 365 días y horizonte 10 años si coste medido viable. Cotas y perfil por escenario explícitos, ≥30 muestras, p50/p95/p99, RSS, bytes/registro, snapshot, save/load, catch-up. No confundir 100k residentes con 100k NPC de máxima fidelidad. Mantén banco .01 y gates C07. Optimiza sólo cuellos medidos (índices owner/tag/due, staging acotado) con equivalencia/rollback. COG08/12/13/14, UDA09/10. Si no se alcanzan presupuestos, informe, no elevar límites sin autorización.
```

## R-08 — UD-03.08, certificación integrada

**Repositorio:** CoreRPG. **Dependencias:** todas las subfases certificadas. **Modelo:** High.

```text
Certifica vertical de ESPEC completa y UDA01–14 en el alcance Core, sin activar consumidores. COG01–15 y 17–18 según matriz; COG16 queda para HOST. Verifica compatibilidad, bytes históricos, golden entre plataformas, rechazo de formato futuro y corrupción, fallos de publicación antes/después, bloqueo incierto, recuperación de raíz, ausencia de fuga de secretos y reproducción por horizonte. F04/F11/H09 y Nimroel con candidatos aislados, pins, ABI y oráculos preservados. CI Windows/Linux, sanitizadores, pack real, banco .01 y nuevo cognitivo; Android ARM64 físico sólo PASS con evidencia de dispositivo. Entrega candidato de pin con SHA exacto, resultados y limitaciones; no declarar aceptación producto, no sustituir pruebas consumidor por Core-only.
```

## R-HOST — UD-04, integración y adaptador IA opcional

**Repositorio:** robdor80/Videojuego_StarTrek (HOST). **Dependencia:** candidato .08 certificado y autorización separada. **Modelo:** High.

```text
Integra por alcance autorizado de UD-04 y ESPEC §§3,8,9,11. SessionOwner escritor único; transición F04 a agenda nueva sin duplicación, mismo orden histórico y fronteras F11/H09, compatibilidad de C ABI. Proyecciones cognitivas autorizadas; tokens de sesión/observador y caducidad, no exponer Inspector, datos globales, IDs secretos. IA opcional fuera de Core: adaptador de proveedor sólo interpreta/redacta y propone intentos cerrados; validar identidad, autoridad, refs, revisión/epoch, límites, dedup y deadline lógico. Fallback determinista por plantillas; resultado externo aceptado persiste como input para replay, no repetir llamada. Probar sin red/modelo, respuesta inválida/stale, inyección, suplantación, reenvío, SAVE/RESTORE/CLOSE, no fuga. COG16/17 y UDA13; no duplicar emisor F11 ni cambiar aceptación H06/H07/F06. Separar PR pin de PR producto según contrato. No activar hasta aprobación. Nimroel requiere encargo/consumidor propio tras gates, no trasladar UE a Android.
```

## R-F12 — aplicación jugable en Star Trek Legends

**Repositorio:** Videojuego_StarTrek, conversación de F12. **Dependencia:** UD-04 y contratos de consumidor certificados. **Modelo:** Medium/High según integración.

```text
Usa CoreRPG como autoridad única de cognición/relación/memoria; no reimplementar su lógica en Blueprint ni Host. Define Content Pack Star Trek con rasgos/especies/valores y reglas de relaciones; confianza, respeto, amistad, atracción e interés romántico independientes, direccionales, sin deducir consentimiento, rango, permisos ni reciprocidad. Preserva personajes canónicos y biografías, no generar ascensos fuera F11. Implementa interacción y diálogo en la presentación desde proyección autorizada; no mostrar puntuaciones privadas salvo regla de juego. Fixture reencuentro con antiguo compañero de Academia tras destinos distintos y años virtuales: mismo ID, memorias y evolución NPC-NPC sin jugador, nueva interacción dependiente de lo vivido. No exigir render para continuidad. COG12/18 y aceptación visual MSI separada. No inventar cambios de F12 ajenos al alcance autorizado.
```

## Salida de control para cada PR

```text
Fase / incremento:
Modelo efectivo:
Repositorio / base / SHA final / PR:
Estado: BLOQUEADO | IMPLEMENTADO | PROBADO | CERTIFICADO (sólo tras gate) | FUSIONADO
Contratos y COG/UDA cubiertos:
Pruebas y comandos (PASS/FAIL/SKIP; SHA exacto):
Bench y protocolo / regresiones:
Compatibilidad legacy y consumidores:
Limitaciones, fallos, desviaciones y decisiones requeridas:
Artefactos/evidencia y limpieza:
Siguiente paso (no ejecutado):
```

**Nota:** Los prompts no autorizan fusiones ni hacen innecesaria la revisión del diff. Sí eliminan la necesidad de repetir la investigación, volver a inventar arquitectura y redactar un encargo completo al llegar a cada fase. Mantener este fichero junto a ESPEC y al índice de INV-00; si otras investigaciones cambian una política, registrar una revisión y actualizar sólo los bloques afectados.
