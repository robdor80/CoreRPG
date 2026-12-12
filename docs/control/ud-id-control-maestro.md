# Control maestro — CoreRPG / I+D / Universo Dinámico

Última actualización: 2026-12-04. Responsable de coordinación técnica: ChatGPT en la conversación CoreRPG UD-03.02, por delegación del propietario. Este registro vivo centraliza el seguimiento de UD e I+D; no reemplaza contratos normativos ni certificaciones ni el roadmap histórico. Las conversaciones de control son vistas de este registro, no autoridades independientes. Los demás frentes HOST, Star Trek y Nimroel conservan sus propios controles de producto; aquí se registran sus dependencias de UD.

## 1. Mando y procedimiento

- Coordinación CoreRPG decide prioridades, alcance, dependencias, criterios de aceptación y puerta de implementación; evalúa y consolida hallazgos de I+D.
- I+D investiga, contrasta fuentes primarias, formula propuestas con evidencia, riesgos y fases afectadas; no decide implementar ni abre cambios de producción por su cuenta. Una investigación por conversación; INV-00 registra el progreso.
- Codex implementa y prueba únicamente el incremento autorizado, en PR separada, con SHA base y evidencia. ChatGPT audita y prepara cierre. Desde 2026-12-02 el propietario delega permanentemente en ChatGPT las fusiones de CoreRPG cuando procedan tras auditoría favorable, CI y puertas de aceptación. La progresión entre incrementos planificados queda delegada, previa superación de sus puertas; no equivale a cambiar contratos, pins o aceptar producto.
- Una sola fase funcional activa; las investigaciones independientes pueden avanzar sin modificar producción. Si un hallazgo exige alterar una puerta ya aprobada, elevarlo a coordinación ANTES de implementar.
- Preferencia operativa: ChatGPT Instant para gestión, síntesis y prompts; avisar al propietario antes de recomendar Medio/Alto para auditorías complejas. Codex Local MSI para pruebas comparables de Windows/rendimiento; Cloud para tareas compatibles con su entorno, sin atribuirle resultados MSI.
- En cada cierre: verificar SHA, PR, CI previa y posfusión, alcance, limitaciones, evidencias y siguiente paso. Actualizar este fichero; no confundir fusionado con certificado.
- Toda investigación o ampliación de I+D que se cierre debe actualizar la [hoja de ruta de transferencia](ud-roadmap-id-transfer.md) (#50 fusionada), asignar aportaciones a fase/incremento y justificar las diferidas o descartadas.
- Fuente normativa: [UD-02](https://github.com/robdor80/Videojuego_StarTrek/blob/757f83c49018951a625502f2a60c9494a5385257/proyecto/docs/architecture/host/UD_02_CONTRATOS_UNIVERSO_DINAMICO_v1_2026-11-29.md). En caso de conflicto prevalece el contrato; no modificarlo sin revisión explícita.

## 2. Registro UD

Base funcional certificada PC: `5b8d100dc188ab8a2aa8e248997d666cfe22aff9` (PR #25; [CI posfusión 6/6](https://github.com/robdor80/CoreRPG/actions/runs/46840726248)). Candidato auditado `83bbecce496bbdd664caf4ce6871ed951229218f`; árbol funcional preservado al integrar. Los commits exclusivamente documentales posteriores no equivalen a nueva certificación funcional.

| Fase | Estado | Evidencia / dependencia |
| --- | --- | --- |
| UD-00 | Aprobada | Viabilidad y planificación |
| UD-01 | Cerrada | [PR #14](https://github.com/robdor80/CoreRPG/pull/14) |
| UD-02 | Cerrada documental | Contratos normativos C01–C08 / UDA01–14 |
| UD-03.01 | Certificada PC | [PR #17](https://github.com/robdor80/CoreRPG/pull/17), baseline 4651ec24 |
| UD-03.02 diseño | Cerrado documental | [PR #18](https://github.com/robdor80/CoreRPG/pull/18) |
| UD-03.02-I1 | Certificada PC | [PR #19](https://github.com/robdor80/CoreRPG/pull/19) |
| UD-03.02-I2 | Certificada PC | [PR #20](https://github.com/robdor80/CoreRPG/pull/20), HOST #238 |
| UD-03.02-I3 | Certificada PC; fusionada y cerrada | PR #35 integrada, [PR #25](https://github.com/robdor80/CoreRPG/pull/25) fusionada, [#27 cerrada](https://github.com/robdor80/CoreRPG/issues/27), B01–B05 aceptadas, CI 12/12 previa y 6/6 posfusión; HOST #241, Nimroel #96 |
| UD-03.03 | **CERTIFICADA PC/headless Y CERRADA** (2026-12-04); P01–P20 PASS, I4 fusionada, [CI posfusión 6/6 PASS](https://github.com/robdor80/CoreRPG/actions/runs/47295633942) | [Acta de certificación](../phases/ud-03-03-closure-pc.md), [#51](https://github.com/robdor80/CoreRPG/pull/51), main funcional 7da8e719; HOST #247 y Nimroel #97 fusionadas |
| UD-03.04 | I0 e I1 integrados; G1 PASS funcional Core y diagnóstico C07 Cloud; CI posfusión pendiente de comprobación, PC físico pendiente | [Plan I0–I4](../phases/ud-03-04-agenda-causality-plan.md), [dictamen G1 / PR #53](https://github.com/robdor80/CoreRPG/pull/53#issuecomment-7649564878); I2 tras comprobar CI |
| UD-03.05 | Pendiente | Psicología, memoria y relaciones; depende de .02/.04 |
| UD-03.06 | Pendiente | Actividades e iniciativa; depende de .03–.05 |
| UD-03.07 | Pendiente | Población, escala, historia tipada y persistencia segmentada/incremental; depende de .03–.06 |
| UD-03.08 | Pendiente | Validación integrada; depende de todos los anteriores |
| HOST UD-04 | Pendiente | Integración y migraciones autorizadas tras gates Core |
| Consumidores | Pendiente de UD | Star Trek F12/F13 y Nimroel: políticas, contenido, presentación y aceptación |

I2: 406 PASS Core-only, 526 PASS ContentJson+pack y un SKIP histórico Windows; CI previa 12/12, posfusión 6/6. [HOST #238](https://github.com/robdor80/Videojuego_StarTrek/pull/238), autorización HOST-COMPAT-UD-03.02-I2-001 para candidato 14dfb1855a55c74a7578124059a309ca96ae74fc: 6/6 campañas, 370 bloques, 1.948.872 hechos, seis continuaciones; posfusión 5/5. Aceptación histórica, no integración productiva.

I3: corrección SaveBudget y reserva explícita RNG, 15/15 regresión focalizada, 80/80 procesos focalizados y 80/80 procesos del banco legacy final; 5/5 checkpoints y 7/7 generaciones History, 18/18 pruebas entre procesos, HOST 6/6 campañas oficiales y Nimroel 544 PASS + SKIP histórico. [Dictamen final](https://github.com/robdor80/CoreRPG/issues/27#issuecomment-7339359412): una señal p95 repetida en knowledge_learn a 1k aceptada tras revisión y justificación; cuatro señales secundarias p99 documentadas. No se afirma ausencia absoluta de regresiones. No se modifica ningún pin de producción. Android físico independiente.

## 3. Registro I+D

Áreas: universos vivos, psicología NPC, relaciones sociales, narrativa emergente, rendimiento/escalabilidad, IA híbrida. INV-00 es seguimiento; no realiza investigaciones. Propuestas aceptadas en principio no son algoritmos certificados ni autorización de implementación.

| ID | Investigación | Estado / siguiente acción |
| --- | --- | --- |
| INV-00 | Control maestro | Activo; sincronizar con este registro |
| INV-01 | Dwarf Fortress / DFHack | Archivada y evaluada; [inventario](../investigacion/INV-01_Dwarf_Fortress/README.md), PR #21/#22 cerradas |
| INV-02 | Stanford/Google Generative Agents | Archivada y evaluada; originales recuperados, PR #23 fusionada, CI posfusión 6/6; [inventario](../investigacion/INV-02_Stanford_Google/README.md) |
| INV-03 | RimWorld | Evaluación documental favorable; [informe](../investigacion/INV-03_RimWorld/README.md), PR #24; RW06+RW09 prioritarios, sin experimentos ejecutados |
| INV-04 | Shadows of Doubt | Archivada (#31/#32 fusionadas); [inventario](../investigacion/INV-04_Shadows_of_Doubt/README.md); propuestas seleccionadas en .03, ensayos no ejecutados |
| INV-05 | X4: Foundations | Investigación documental cerrada y archivada; [inventario](../investigacion/INV-05_X4_Foundations/README.md), PR [#28](https://github.com/robdor80/CoreRPG/pull/28) y [#30](https://github.com/robdor80/CoreRPG/pull/30) fusionadas, CI previa 6/6 cada una; posfusión pendiente de verificación; 25 protocolos no ejecutados |
| INV-06 | Crusader Kings III | Archivada (#37 fusionada); [inventario](../investigacion/INV-06_Crusader_Kings_III/README.md); CK14 como referencia de admisión, ensayos no ejecutados |
| INV-07 | Caves of Qud | Cerrada documentalmente (#40 fusionada); 25 protocolos no ejecutados; regularización administrativa de #42 el 08/12 |
| INV-08 | Kenshi | Investigación documental archivada; PR #43 fusionada, consultar hoja de transferencia |
| INV-09 | Estudios científicos del comportamiento | Investigación narrativa documental incorporada; 76 referencias, 64 fichas y 64 protocolos sin ejecutar; transferencia candidata .04–.08/HOST registrada |
| INV-10 | Personalidad, inteligencia, aprendizaje, aficiones y vida social NPC | Investigación documental auditada favorablemente y seleccionada en [PR #55](https://github.com/robdor80/CoreRPG/pull/55); [transferencia UD](ud-roadmap-id-transfer.md#dictamen-y-transferencia-inv-10--2026-12-09); X1–X4 no ejecutados; cierre documental efectivo con la fusión. Etiqueta antigua «motores abiertos» no reutilizar sin decisión |
| INV-11 | Optimización y escalabilidad | INV-11.01 archivada (#26 fusionada); INV-11.02 auditada y ratificada documentalmente en #57; transferencia a .06/.07/.08/HOST mediante entrega independiente, V1–V5 no ejecutadas; investigación general continúa focalizada |
| INV-12 | Arquitecturas híbridas C++/IA | Pendiente; antes de integración IA HOST |
| INV-13 | Comparativa global | Pendiente; consolidación continua por puertas, no esperar al final |
| INV-15 | Descubrimiento científico e innovación autónoma | Ratificada documentalmente en #57; [dictamen final](../investigacion/INV-15_Innovacion_Autonoma/06_Dictamen_final_Control_Maestro.md); transferencia .05/.06/.07/.08/HOST/pack; A1–A12 no ejecutados; cierre efectivo con fusión de entrega independiente |

## 4. Decisiones coordinadas INV-01/02

- Una realidad autoritativa, un reloj, RNG y agenda; reglas de dominio versionadas, IA no autoritativa. NPC–NPC y NPC–jugador en la misma arquitectura, sin depender de cámara, jugador, red ni LLM.
- I3: verificar composición multi-entidad, referencias locales, participantes y dependencias de lectura explícitas, conservación, atomicidad y extensibilidad de efectos. No implementar psicología ni agenda nueva. No anticipar codecs de memoria ni prometer dedup causal completo de .04.
- .03: recetas por capas, semilla de campaña y claves estables; atributos de origen y admisión; estado psicológico vivo en .05.
- .04: causalidad, agenda, entrega de observaciones autorizadas, dedup durable y presupuestos. No duplicar scheduler.
- .05: A perfil/afecto/necesidades; B episodios/aristas/valoración atómica; C consolidación, creencias, reflexión estructurada y proyección/inspector. Revisar división al llegar a la puerta; no cerrar sin persistencia completa. Separar hechos, observaciones, creencias, recuerdos y vínculos objetivos/subjetivos.
- .06: utilidad, objetivos, planificación, compromisos y decisiones autónomas; .07: escala, demografía, historia tipada y optimización de retención; .08: certificación integrada. HOST UD-04: orquestación y modelo de lenguaje opcional.
- Límite actual I2: 65.536 entidades registradas, 262.144 propiedades presentes, 262.144 elementos de listas, 64 efectos/lote, 16 MiB sección tipada. Antes de .05 estudiar y prototipar representación compacta/dispersa de psicología, episodios y relaciones; medir copia de tablas, índices y staging. No crear entidad por recuerdo, matriz N² ni segundo almacén autoritativo. No elevar constantes para ocultar un problema. Escenarios escalonados 1k/10k/30k/100k individuos como objetivos de investigación, no capacidades certificadas. Mantener presupuestos C07, medir latencia/CPU/RSS/save/load/continuidad, preservar recuerdos relevantes y relaciones de individuos emitidos. Los límites, pesos, escalas y fórmulas se ratifican en su puerta, no ahora.
- Prioridad del propietario: integridad, profundidad, persistencia, coherencia y rendimiento por encima de velocidad de desarrollo o presentación gráfica. Autoriza dedicar tiempo/cuota a investigación y pruebas; no es autorización automática de cambios funcionales.

## 4.1 Decisión de dirección — INV-03 (RimWorld)

- RW03: separar episodio causal de efecto emocional temporal agrupado, con vencimiento y saturación propios; no borrar recuerdo al caducar afecto. Diseñar y medir en .05, preparar fronteras de vencimiento en .04.
- RW06: una sola agenda, vía ordinaria y preempción urgente; actividades por pasos confirmados, cursor persistente, pausa/reanudación/cancelación y liberación única de reservas. Un paso ya confirmado no se deshace por una interrupción posterior. Considerar causalidad, orden, presupuesto y checkpoints en .04; ejecución de dominio en .06.
- RW07: saciedad por categoría, recuperación temporal y diversidad de ocio sin confundir gusto con competencia ni romper compromisos; .05/.06.
- RW09: actualización selectiva por subsistema y próxima frontera relevante, integración anclada y exacta cuando proceda; no omitir citas, vencimientos, cambios de tasa, compromisos ni eventos cruzados. No descartar individuos emitidos ni vincular realidad a cámara. .04/.05/.07.
- RW10: índices/cachés derivados, invalidación por dependencias y permisos; demostrar equivalencia antes de medir velocidad. RW01/02/04/05/08 quedan como referencias, no implementación aprobada ni parámetros ratificados.
- Adelantar INV-11 de forma focalizada (Instant) sobre RW06+RW09: comparar referencia paso a paso frente a integración diferida, eventos simultáneos, interrupción antes/después de consumo, restore intermedio, presupuesto y RNG, con mismo horizonte y entradas. Diseñar pruebas y criterios; no ejecutar Codex ni escalar razonamiento sin decisión. Revisar resultados antes de cerrar diseño .04. No bloquear I3. Después retomar INV-04. Evidencia RimWorld parcial, de distintas versiones y sin ejecución; no atribuir mejoras cuantitativas a CoreRPG. El [informe original](../investigacion/INV-03_RimWorld/01_Informe_tecnico_RimWorld.md) se conserva intacto.

## 4.2 Directriz transversal de I+D y capacidades multiproyecto (2026-12-01)

- Aprovechar la etapa de cimientos de UD para investigar y consolidar hallazgos antes de cerrar cada puerta de diseño. UD es un plan evolutivo: ampliar alcance futuro con evidencia, dependencias, coste y criterios de aceptación; no reabrir fases certificadas ni alterar contratos sin revisión explícita. Mantener una sola fase funcional activa y no interferir con I3.
- Toda investigación debe publicar informes íntegros, fuentes, propuestas, limitaciones y protocolos en PR documental, para revisión de dirección técnica antes de cierre. Distinguir evidencia, hipótesis, diseño y resultados ejecutados.
- CoreRPG es genérico y reutilizable para Star Trek, Nimroel y futuros RPG. Evaluar capacidades independientemente de las prioridades de cada producto. No descartar economía, producción o logística porque Star Trek no las necesite en profundidad. Implementar mecanismos reutilizables progresivamente, con reglas de dominio fuera del núcleo cuando corresponda.
- Diseñar perfiles de capacidades versionados, activación selectiva y niveles de profundidad cuando sean semánticamente válidos; validar dependencias y rechazar configuraciones incompatibles. Un sistema desactivado no debe programar trabajo periódico innecesario. Mantener un estado autoritativo, reloj, RNG y agenda; definir persistencia y compatibilidad de perfiles antes de permitir cambios en campañas existentes. No prometer desactivación arbitraria en caliente.
- INV-05 (PR #28 y #30): evaluación documental favorable de X4-01–23 como referencias de diseño; 27 grupos de fuentes, E01–E14 y F01–F11 pendientes. Sin extracción vanilla, verificación independiente completa de fuentes ni certificación de algoritmos nativos o rendimiento. Conservar propuestas económicas completas; coordinar X4-03/04/07/13–15 con RW06/RW09 e INV-11.01 antes de .04. No crear motor económico paralelo. [Informe final](../investigacion/INV-05_X4_Foundations/05_Ampliacion_final.md).
- X4-16/17: separar membresía, autoridad acotada, asignaciones y órdenes temporales; metas institucionales y delegación sin anular autonomía individual. X4-18/19: interrupciones, sustitución y traspaso de ejecutor con generación de intento, revalidación y conservación de efectos confirmados e inventario físico. X4-20/21: territorio y estrategia como consecuencias de hechos, separar control efectivo, propiedad, reclamaciones y diplomacia. X4-22: identidad estable de definición/etapa, versiones, cursor y migración explícita de actividades. X4-23: perfil de capacidades versionado, inicialmente inmutable por campaña, dependencias validadas y migraciones futuras explícitas; no activar/desactivar arbitrariamente durante partidas.

| Puerta | Ampliación prevista, pendiente de diseño y autorización funcional |
| --- | --- |
| UD-03.02 | Conservar alcance I3; reutilizar transacciones, conservación y efectos multi-entidad. |
| UD-03.03 | Admisión procedural de recursos, infraestructuras, poblaciones y organizaciones; claves de región/infraestructura/organización, origen, recetas declarativas, IDs y versiones de definición, membresía separada de autoridad; manifiesto de capacidades y dependencias sin ejecutar economía (X4-12/16/20/22/23). |
| UD-03.04 | Agenda única durable, causalidad, vencimientos, interrupciones, dedup, fronteras temporales, presupuestos y soporte de compromisos/reservas; cursor/etapa estable, generación de intento, revocación, coalescencia de evaluaciones ordinarias sin perder hechos distintos, registro condicionado de handlers y persistencia conjunta; contrastar INV-11.01 y E04/E05/E13/E14, F01/F03/F06/F10. |
| UD-03.05 | Psicología, memoria, relaciones y necesidades; integración selectiva sobre la agenda común. |
| UD-03.06 | Actividades e iniciativa, organizaciones, economía, producción, comercio, logística, misiones emergentes, territorio, estrategia y recuperación; planificación jerárquica acotada, autoridad, traspaso y reservas con políticas de dominio configurables (X4-16–21; F04–F09). |
| UD-03.07 | Escala, historia, índices, retención, demografía, límites y coste de capacidades activas/inactivas; índices inversos dispersos, coalescencia y coste por actividad; medir antes de ampliar límites (E12/F02/F03). |
| UD-03.08 | Certificación integrada, conservación, persistencia, determinismo, perfiles válidos/inválidos, ausencia de trabajo innecesario en módulos inactivos, campañas 365/730 días y regresiones HOST/Nimroel, E01–E14 y F01–F11 consolidados sin duplicar pruebas; F11 valida dependencias y perfil de campaña. |
| HOST UD-04 / consumidores | Integración autorizada y configuración por producto; Star Trek puede simplificar u omitir comercio/industria; Nimroel puede emplear economía profunda; futuros juegos eligen perfiles propios. |

Subdivisión candidata de UD-03.06 (ratificar en su puerta, no encargo actual): I1 decisiones autónomas; I2 actividades persistentes y reservas; I3 organizaciones, autoridad, delegación y territorio; I4 economía y producción; I5 comercio y logística; I6 iniciativa y misiones emergentes; I7 estabilidad y recuperación. Validar dependencias y alcance de cada incremento, con pruebas y PR separadas. Los mecanismos genéricos pertenecen a CoreRPG; contenido, reglas específicas y presentación a packs/HOST/consumidores.

Antes de cada fase, dirección revisará nuevas investigaciones y actualizará el mapa de transferencia, identificando decisiones irreversibles, experimentos pendientes y compatibilidad con UD-02. Si se requiere cambiar un contrato, elevar propuesta explícita antes de implementar.

## 4.3 Decisión de dirección — persistencia escalable y generaciones de guardado (2026-12-01)

Aprobada por el propietario la incorporación al plan de una partida lógica que pueda distribuirse entre múltiples archivos físicos, con guardados incrementales, consolidación y retención automática segura. Es una decisión de objetivos de arquitectura, no un formato definitivo ni autorización para implementar ahora.

- Una campaña/ranura lógica visible al jugador, con manifiesto versionado de generación que identifique los bloques y dependencias coherentes de un mismo estado. Particionar por subsistema y, si conviene, por rangos o claves estables de entidad. Abrir nuevos bloques al alcanzar el presupuesto de cada uno; no confundir un bloque con una partida independiente. Preservar identidad, referencias cruzadas, reloj, RNG, agenda, perfiles, historia, recuerdos y relaciones. No duplicar autoridad ni reiniciar contadores por bloque.
- Guardados incrementales: evaluar bloques inmutables reutilizables, cambios versionados y checkpoints consolidados. Registrar altas, modificaciones y bajas; conservar orden causal y restauración determinista. Acotar longitud de cadenas, costes de lectura/escritura, espacio temporal y memoria; estudiar compresión por bloque, con límites también sobre tamaño descomprimido. No perder recuerdos ni hechos para ahorrar espacio sin política de dominio aprobada.
- Publicación transaccional: preparar bloques y manifiesto, verificar integridad, compatibilidad y conjunto completo de dependencias, publicar la nueva generación mediante un protocolo durable adecuado al sistema de archivos. Una interrupción o falta de espacio no debe dejar una mezcla de generaciones ni destruir el último guardado recuperable. Verificar recuperación real y conservar evidencias; evitar prometer atomicidad multiparchivo sólo por renombrar archivos.
- Retención automática configurable por producto/usuario: propuesta inicial de última generación válida más dos anteriores de respaldo; conservar guardados manuales protegidos. Eliminar únicamente generaciones y bloques no referenciados por ningún manifiesto retenido o publicación/recuperación pendiente, después de confirmar durabilidad e integridad de la generación sustituta. Nunca eliminar archivos compartidos necesarios para restaurar una partida. Distinguir retirada física de backups obsoletos de retención narrativa/histórica dentro de la realidad del juego.
- Presupuestos explícitos por bloque, subsistema, campaña, memoria, disco y tiempo de restauración; evitar un máximo monolítico arbitrario como objetivo de arquitectura, sin prometer tamaño ilimitado. 1.000 NPC como primer objetivo de profundidad, 10.000 como objetivo técnico principal, 30.000 como avanzado y 100.000 sólo como experimento no obligatorio; cifras orientativas no certificadas, dependientes de profundidad y perfil. La calidad y continuidad prevalecen sobre cantidad. No equiparar NPC con total de entidades.
- Reutilizar y auditar los mecanismos existentes de HistoryPersistence (segmentos, generaciones, publicación y consolidación) antes de diseñar otro almacén. History v1 sigue sin admitir estado tipado: no reutilizarlo como guardado completo UD sin contrato y pruebas. Mantener compatibilidad histórica y migraciones explícitas; no modificar pins ni oráculos.

| Puerta | Trabajo y criterio |
| --- | --- |
| UD-03.02 | Completada: #27 resuelta mediante SaveBudget por perfil y reserva explícita RNG, sin elevar indiscriminadamente límites ni introducir segmentación. |
| UD-03.03–.05 | Preparar claves estables, versiones, referencias, contratos de snapshot/agenda/memoria y fronteras de serialización compatibles con futuras particiones. Revisar tempranamente antes de fijar formatos; estudiar con INV-11 almacenamiento, compresión y costes. No implementar nuevo almacenamiento antes de autorización; persistencia completa sigue siendo gate de cada incremento. |
| UD-03.07 | Diseñar, prototipar y, tras autorización, implementar persistencia segmentada, incremental, consolidación, compresión, recuperación y retención segura, coordinada con historia tipada, población e índices. Comparar contra snapshot monolítico como referencia; ratificar división de incrementos y presupuestos. |
| UD-03.08 | Certificar equivalencia de restauración y continuación, identidad y referencias cruzadas, determinismo, compatibilidad/migración, integridad de manifiestos, interrupción en cada etapa de publicación/consolidación/retención, falta de espacio, bloque ausente o corrupto, rollback y recuperación, guardados manuales protegidos, recuperación entre procesos, y coste CPU/RSS/disco/save/load en escenarios escalonados. No certificar cifras sin pruebas. |

La prueba de I3 y la arquitectura futura son trabajos distintos: #27 ya está resuelta y certificada en PC. La garantía de guardabilidad requiere respetar la reserva RNG y los presupuestos del perfil; la persistencia segmentada queda para .07/.08.

## 5. Pendientes independientes y límites

Android/ARM64 físico; History tipada y migración de campañas legacy; agenda tipada; exposición autorizada de datos nuevos; integración y pins de producción; aceptaciones visuales HOST H06/H07/F06 en MSI. No bloquear I3 por aceptaciones gráficas ni atribuirles cierre aquí. History v1 permanece fail-closed. No activar producto con I2/I3. Los seis rechazos oficiales iniciales de procedencia se conservan como evidencia anterior a HOST #238.

## 6. Próxima orden

1. UD-03.03 **CERTIFICADA PC/headless Y CERRADA**: P01–P20 PASS, [CoreRPG posfusión 6/6 PASS](https://github.com/robdor80/CoreRPG/actions/runs/47295633942), [HOST posfusión 5/5 PASS](https://github.com/robdor80/Videojuego_StarTrek/actions/runs/47295544602), [CoreRPG documental 6/6 PASS](https://github.com/robdor80/CoreRPG/actions/runs/47296088358). Nimroel #97: árbol de merge idéntico al candidato 1/1, workflow focal PR-only, sin inventar CI posfusión. Comparación candidato ecd1ca80 con main 48b5cdc9: sólo docs; sin cambios funcionales ni pins. G2/G3/UDA03 satisfechos exclusivamente en alcance PC/headless. [Acta final](../phases/ud-03-03-closure-pc.md). UD-03.04 es la siguiente puerta de diseño; I0 [#52](https://github.com/robdor80/CoreRPG/pull/52) ya fusionada. No iniciar código antes de su gate ni repetir MSI/Codex.
2. PR #24 fusionada (estado verificado); comprobar CI posfusión si queda pendiente. PR #21/#22/#23 cerradas con CI posterior aprobada. Incorporar persistencia escalable al mapa .03–.08.
3. I+D: INV-04/06/11.01 archivadas; consolidar INV-11.01 antes de .04. PR #36 de fisiología y coordinación documental permanece independiente, reconciliar con control maestro antes de su eventual fusión. No iniciar fisiología, agenda ni genética desde .03.

4. Simplificar certificaciones sucesivas: reutilizar bancos y oráculos, agrupar las pruebas locales en una intervención automatizada por puerta, ejecutar CI antes de solicitar intervención del propietario, limitar repeticiones a fallos o riesgos relevantes. Mantener criterios técnicos y trazabilidad, sin repetir certificaciones idénticas.

## 7. Historial breve

- 2026-11-30: I2 fusionada, CI posfusión 6/6; certificación PC; aceptación HOST verificada. INV-01 e INV-02 recibidas y evaluadas, ajustes al diseño documental; se centraliza el seguimiento por delegación del propietario. I3 sin iniciar.

- 2026-11-30: PR #21/#22/#23 fusionadas, CI posfusión 6/6 cada una; originales INV-02 recuperados. I3 encargada a Codex Local según propietario. INV-03 evaluada; priorizar estudio RW06+RW09 antes de .04, sin alterar I3. PR #24 pendiente de autorización y CI de revisión coordinada.

- 2026-12-01: directriz multiproyecto y evolución controlada de UD aprobadas por el propietario; evaluación favorable documental INV-05 y mapa candidato de transferencia a .03–.08. Sin cambios funcionales ni autorización de implementación anticipada.

- 2026-12-01: INV-05 evaluada y archivada en main; PR #28 merge `2a2c77be4951d8255d8569d179da4453aa3d2b81`, PR #30 merge `46e2c03da0f462f1a55b198adad26fbef86af4ab`; CI previa 6/6 ambas; documentos comprobados en main, CI posfusión pendiente de verificación. Cierre documental, no certificación funcional. X4-14–23 añadidas a las puertas .03/.04/.06/.07/.08; siguiente investigación INV-04.

- 2026-12-01: propietario aprueba partida lógica segmentada, guardados incrementales, consolidación y retención segura. Se registra como objetivo futuro .07/.08 con preparación de contratos temprana. I3 pendiente de #27; sólo diseño .03 autorizado. Sin cambios de código ni contratos normativos.

- 2026-12-02: I3 fusionada y certificada PC, #27 cerrada, CI posfusión 6/6, base funcional 5b8d100dc188ab8a2aa8e248997d666cfe22aff9. HOST #241 y Nimroel #96 fusionadas. Se libera la dependencia técnica de .03; preservar diseño pendiente de revisión e investigaciones ya archivadas. No integración productiva ni certificación Android.

- 2026-12-02: revisión .03 desde main 144741c0 (base funcional 5b8d100d); G0 superada. SaveBudget incorporado a criterios de I2 y P10; contrato puro I1, golden SHA-256 independiente, DAG y perfil declarativo, sin mutaciones ni codec. I+D selectiva: 1k desarrollo, 5k intermedio si útil, 10k referencia C07, 20k/30k opcionales, 100k y 1M latentes sólo si justificado. PR #34 arrastraba archivos de #36; se preserva su historial y se separa revisión de .03 desde main; no fusionar #36 por esta vía. Auditoría final y CI documental pendientes, sin Codex ni cambios funcionales.

- 2026-12-02: auditoría G1-I1 de #39, CI previa 6/6; §10 incorpora gramática real PackId/DefinitionId, identidades de capacidades y recetas separadas de pack/entidad, encoding exacto del manifiesto, SHA-256 y SplitMix64 con golden independientes, cotas/DAG, frontera pura y UDA10 preservado en .07. Dictamen favorable documental condicionado a CI nueva y aprobación. Sin Codex, sin compilación local Core ni cambios funcionales. I2–I4 sujetos a sus puertas.

- 2026-12-02: el propietario concede autorización permanente de fusión a dirección técnica CoreRPG, condicionada a auditoría, CI y puertas de aceptación. #41 fusionada en `3c7a714eb9e154f28c0bc51db23738355549c7b8`, candidato `8527f18f5ba36cbf8b256c173035c62b2a59d133`; A-I1-01 corregida, [dictamen final](https://github.com/robdor80/CoreRPG/pull/41#issuecomment-7350254119), CI previa 12/12, 23 pruebas procedurales, 447 Core-only, 568 ContentJson (Windows 567 PASS + 1 SKIP histórico), ASan/UBSan 447. CI posfusión 12/12 [46914388301](https://github.com/robdor80/CoreRPG/actions/runs/46914388301) y [46914301791](https://github.com/robdor80/CoreRPG/actions/runs/46914301791). Sin MSI, sin recertificar HOST/Nimroel, sin cambios de pins. I2 diseño ratificado; implementación no iniciada.

- 2026-12-02: el propietario amplía delegación a todas las fases de CoreRPG: avanzar automáticamente entre incrementos certificados y puertas técnicas satisfechas, sin pedir autorización repetida. ChatGPT audita, verifica CI, fusiona y continúa. Cuando la ejecución requiera Codex, entregar prompt/modelo al propietario; escalar sólo bloqueos, intervención física o decisiones de producto. No implica capacidad de ejecución autónoma fuera de la sesión ni eliminar pruebas. G1-I2 ratificada en [diseño §9](../phases/ud-03-03-i2-admission-design.md); pendiente CI documental y fusión.

- 2026-12-02: #44 fusionada en 8f160859, CI posfusión 6/6. #46 I2 5587bb9c auditada favorablemente y fusionada en `6853bb1ee2452a0b925821d73ba3514819d1b9e5`. CI candidata [46926735885](https://github.com/robdor80/CoreRPG/actions/runs/46926735885) 6/6; GCC 586 PASS, MSVC 585 PASS + 1 SKIP histórico, Core-only ASan/UBSan 465 PASS, 18 pruebas I2, 68 fallos de asignación Cloud reportados, golden recalculados independientemente. [Dictamen](https://github.com/robdor80/CoreRPG/pull/46#issuecomment-7352671413). CI posfusión pendiente. G1-I3 [diseño](../phases/ud-03-03-i3-reserves-composition-design.md) ratificado documentalmente: reserva única legacy, origen v2/section v2 dentro SAVE v5, I2 v1 intacta, composición externa con 120/90/100. Riesgo de rendimiento: Cloud Debug una muestra 125,8ms por 32 altas a 10k; comparar Release en I3, MSI/P19/P20 en I4. No certificar producto ni C07; no cambiar pins. Implementación I3 pendiente de gates.

- 2026-12-03: I2 CI posfusión 46930316153 6/6; #47 documental fusionada e76f09c, CI documental y posfusión 46930597187/46931918656 6/6 cada una. I3 #48 0f4ff8211aa4cda68450132ef35614ccf06aa8d7, A-I3-01 resuelta, R-I3-01 sin regresión reproducible confirmada. CI [push](https://github.com/robdor80/CoreRPG/actions/runs/47039821071) y [PR](https://github.com/robdor80/CoreRPG/actions/runs/47039826222) 12/12; GCC 609 PASS, MSVC 608 PASS + 1 SKIP histórico, 488 Core-only y ASan/UBSan reportadas. Fusionada en `fba46cbb515920fb6200b6384ebad5c7c57a1e42`. CI posfusión pendiente. G1-I4 [diseño](../phases/ud-03-03-i4-certification-design.md) ratificado, objetivos previos a medición MSI, P18–P20 y tres perfiles externos, sin pins ni producción. No certificar I4 antes de evidencia.


- 2026-12-04: UD-03.03 I4 P01–P20 PASS; #51, #247 y #97 fusionadas. [Acta y custodia](../phases/ud-03-03-closure-pc.md). P19-01 optimización medida MSI 5,867 ms p95 máximo; P20 final exacto Windows CI. CI posfusión automática pendiente. #50 integrada, hoja de ruta enlazada. No se cambia pin ni se certifica producto.

## Apertura UD-03.04 — 2026-12-04

- Puerta .03 superada: CI 47295633942 6/6 PASS; main documental c3bd2c53 CI 47296088358 success. .03 cerrada PC/headless, no producto/ARM64 físico.
- [PR #52](https://github.com/robdor80/CoreRPG/pull/52): I0 documental, D01–D10, P01–P24 y G0–G5. I1 agenda/causas, I2 vencimientos/urgencias/fanout, I3 integración selectiva, I4 fronteras de compromisos y compatibilidad. ChatGPT dirige/audita; Codex Cloud Medio/Medio/Alto propuesto/Medio implementa; MSI sólo si imprescindible, avisar antes. No implementación hasta G0 y SHA de main confirmado.
- Selección P0 de INV09/14 documentada en el dictamen I0 (sin dar por cerradas PR #45/#36). Una sola agenda, índice derivado, causalidad y dedup durables, reserva de bytes conjunta, modo histórico intacto, CRPGTIME v4 opt-in candidato. 30k residentes prioritario; 100k estrés separado, sin certificar cognición. Revisar nuevas I+D antes de cada puerta.

## Regularización administrativa — 2026-12-08

Alcance: conciliación documental sin cambios funcionales, contratos, pins ni nuevas investigaciones. Las cuatro PR abiertas verificadas inicialmente fueron #36, #42, #45 y #53.

- **INV-07 / PR #42:** la PR #40 ya estaba fusionada y la aportación específica de #42 consistía en registrar su cierre documental. Se incorpora aquí la regularización sobre el control vigente, sin recuperar el control antiguo de la rama #42 (que revertiría estados posteriores de UD-03.03 y delegaciones). INV-07 queda **cerrada documentalmente**; sus 25 protocolos siguen **no ejecutados**. La CI posfusión histórica de #40 no se declara verificada en esta intervención.
- **INV-14 / PR #36:** propuesta documental de fisiología, gestación y recuperación para jugador y NPC, con permisos parentales, bajas, cuidados y dotación institucional asignados conceptualmente a UD-03.06. Mantener abierta hasta reconciliar el contenido completo con el mapa de transferencia vigente. No se certifica diseño ni se ejecutan protocolos; conservar alcance multiproyecto.
- **INV-09 / PR #45:** conservar en borrador sus 76 referencias, 64 fichas y 64 protocolos propuestos (pendientes de ejecución), incluidos autonomía social, relaciones, decisiones y observador pasivo. La transferencia debe desglosarse en UD-03.05 (perfil, afectos, recuerdos y relaciones), UD-03.06 (decisiones, actividades, conversaciones y comportamiento observable), UD-03.07 (escala y simulación por niveles) y UD-03.08 (validación integrada), con fronteras de causalidad en UD-03.04. Son propuestas, no funciones implementadas.
- **UD-03.04-I1 / PR #53:** conservar abierta y en borrador: incluye código funcional y 128 archivos cambiados. P01–P06 se reportan PASS con 639 pruebas y CI 12/12 en la evidencia de la PR, pero la puerta G1 y el dictamen de rendimiento tipado continúan pendientes. El lote tipado de 64 a 10.000 inscritos declara 238,4 ms p95, por encima de la referencia propuesta; no fusionar administrativamente ni confundir 30.000 NPC objetivo con capacidad certificada.
- **Dependencias:** UD-03.04 agenda/causalidad precede a .05 psicología y relaciones; .06 actividades e iniciativa; .07 escala y persistencia; .08 integración y validación. HOST y productos consumidores siguen requiriendo puertas propias. Las capacidades específicas de Star Trek deben vivir en reglas/paquetes de producto, sin convertir CoreRPG en un motor exclusivo de ese juego.

No se han modificado los contratos UD-02 ni las certificaciones históricas. Las PR de investigación pendientes no autorizan implementación funcional por sí mismas.

## Cierre documental complementario — 2026-12-08

- CI del commit administrativo `ff0af148b196ec7282ded1e3441ccf6b753c797e`: workflow CI por evento push **completed/success** comprobado mediante GitHub Actions.
- INV-09 #45: originales documentales preservados en rama de regularización, transferencia ratificada en [hoja de ruta](ud-roadmap-id-transfer.md). Investigación narrativa completada, **64 protocolos E01–E64 no ejecutados**, sin certificar algoritmos ni rendimiento.
- INV-14 #36: dictamen y planificación originales preservados; fisiología, gestación, nacimiento y permisos institucionales asignados a .05/.06/.07/.08 y HOST. **Investigación y protocolos pendientes**; no afirmar investigación científica terminada.
- PR #53: expresamente excluida de esta regularización; G1 y rendimiento tipado pendientes de dictamen técnico. Ningún código funcional modificado.
- Las PR originales #36/#45 con conflictos del control antiguo se cierran por **sustitución documental íntegra** tras fusionar la PR de regularización; conservar ramas e historial.


## Dictamen final INV-10 — 2026-12-09

- Candidato de investigación auditado: `be1ef1eaa0454aa0857307f7c978be6b3a4c0bb0`, [PR #55](https://github.com/robdor80/CoreRPG/pull/55), cinco documentos, 849 líneas, 55 entradas de referencia (incluidas internas/repetidas). Original y ampliaciones A/B/C preservados. [Índice](../investigacion/INV-10_Cognicion/README.md).
- Aprobación documental y conceptual; transferencia ratificada y escalonada en [hoja de ruta](ud-roadmap-id-transfer.md#dictamen-y-transferencia-inv-10--2026-12-09): .05 I1–I3; .06 I1–I3/I6–I7; .07 I2–I4; .08 I1–I3; HOST/pack. Sin fases/incrementos nuevos, sin reabrir .04 ni interferir con PR #53. Selección de mecanismos proporcional, no importación de arquitecturas completas.
- Carrera profesional: separar rango, conocimiento, habilidad, experiencia, mérito, acreditación y puesto efectivo; evolución persistente por hechos, no ascensos automáticos por antigüedad. Aficiones: reutilizar sistemas existentes, primero actividad/conversación, luego círculo y club ligero. Jugador y NPC mismos límites de autoridad; invitaciones voluntarias; aprendizaje declarativo por comunicación acreditada y habilidad por práctica/enseñanza acreditada. Ajedrez tradicional jugable y gastronomía terrestre corresponden al pack Star Trek, no al motor universal.
- Mantener CoreRPG multiproyecto, modular y sin dependencia obligatoria de LLM; ejemplos de ciencia ficción, fantasía y sociedades históricas como contraste de diseño. Priorizar vertical mínima antes de sofisticación o escala adicional. Sin nueva agenda, memoria, diálogo, organizaciones ni motor de hobbies paralelo.
- X1–X4 ampliados sin crear protocolos nuevos; E01–E64 de INV-09 no ejecutados. No hay certificación de rendimiento ni funcionalidad. Contraste selectivo de fuentes, no revisión sistemática. Cierre documental efectivo condicionado a fusión de PR #55; futuras decisiones de tipos, pesos, pruebas y límites en puertas de incremento. No Codex, MSI, código ni contratos modificados.


## Dictamen INV-11.02 y expediente permanente I+D — 2026-12-11

- El propietario designa [PR #57](https://github.com/robdor80/CoreRPG/pull/57) como expediente vivo permanente, en Draft, desde INV-00 y sucesivas. [Índice y mandato](../investigacion/INV-00_Control_Maestro/README.md). La versión de main es instantánea, la rama de #57 es el registro operativo. No fusionar la PR permanente ni sustituir el registro normativo UD; incorporar hallazgos mediante entregas independientes.
- INV-11.02: originales OP01–OP11, R01–R21, V1–V5 preservados; candidato e065fb819545a9c9de03e8dd182d43f28d103da9, head auditado 0b18417d20de9c66136c301ee6bf89e922280f2a. [Dictamen favorable con precisiones A1–A7](../investigacion/INV-11_Escalabilidad/INV-11.02/04_Dictamen_Control_Maestro.md). Contraste focal 6 referencias, no auditoría integral de todas las fuentes. Propuesta MVP de ejecución persistente, asignación, cooperación, tránsito, interacción, reservas y representación; coste por actividad, no escaneo global. Transferencia seleccionada en [mapa UD](ud-roadmap-id-transfer.md#dictamen-y-transferencia-inv-1102--2026-12-11), .06 I2/I3/I6/I7, .07 I3/I4, .08 y HOST/pack; .04 sólo fronteras. Sin fases/incrementos nuevos, contratos, código ni pins. V1–V5 no ejecutadas, sin certificar rendimiento. Cierre documental efectivo con fusión de entrega independiente.
- S05 #274 a307dc75: ING-04A/B cerrados en diseño, 264 plazas identificadas tras +6 I+D dedicada (258 fuera del puente); innovación tecnológica autónoma pendiente de encargo específico, regla astillero y doble autorización vigentes. #53 26d66ce8, informe R-I1-01C mejora en Cloud reportada, 652/652 GCC Debug, p95/p99 0,36/0,61 ms en agenda par repetido y 0,60/0,62 ms distribuida a 10k; fanout directo válido 2,93/3,24 ms. No reproducir ni certificar G1/PC físico ni NPC activos. No cambios a #53, S05 ni certificaciones. No iniciar otra INV hasta decisión.


## Dictamen INV-15 — 2026-12-11

- Entrega auditada 103b0dea453fc3184825b8c55e073e189bb31a69 en [PR #57](https://github.com/robdor80/CoreRPG/pull/57). [Dictamen favorable](../investigacion/INV-15_Innovacion_Autonoma/06_Dictamen_final_Control_Maestro.md). Se aceptan las subsanaciones de fixture modular y matriz de viabilidad. Cotejo focal código/documentación de Core main y C04/C06/C07/C08, B06 y resúmenes externos; no conformidad runtime certificada.
- Transferencia seleccionada en [mapa UD](ud-roadmap-id-transfer.md#dictamen-y-transferencia-inv-15--2026-12-11). Reutilizar INV10/11.02, agenda, cognición, procedimientos, recursos, organizaciones, persistencia y autoridad existentes/previstos. Baseline recetas/experimentos verificables; recombinación modular condicionada a beneficio y puertas. .04 sólo fronteras genéricas, no tocar #53. No ciencia universal ni segundo motor de verdad, LLM no autoritativo. A1–A12 no ejecutados, no nuevas fases/incrementos, código, contratos, pins o certificación.
- LORE-02 D/B06/ING-04B: 18/18 referencia, no runtime; conservar doble autorización Capitán/Flota y regla de astillero, sin excepción menor aprobada. Cierre documental efectivo con fusión de transferencia independiente. PR #57 permanece abierta; conciliar rama con main después. No nueva investigación sin orden.

## Dictamen G1 UD-03.04-I1 — 2026-12-12

- PR #53 fusionada en `e413afe41ba2eec07c041ab02df5c2828ebf2281`, candidato `26d66ce85936e2c91c1cee5d1156c033958e2a44`. [Dictamen](https://github.com/robdor80/CoreRPG/pull/53#issuecomment-7649564878). G1 funcional Core PASS, P01–P06 PASS en alcance previsto. A-I1-01 cerrada, R-I1-01A/B/C aceptadas. T01 no reproducida en controles normales, causa histórica indeterminada. 652 GCC PASS, MSVC 651 PASS + 1 SKIP histórico, 104/104 diferenciales por variante según entrega, 69 archivos históricos verificados por Codex. CI candidata 12/12 verificada por dirección [PR](https://github.com/robdor80/CoreRPG/actions/runs/48721078083) y [push](https://github.com/robdor80/CoreRPG/actions/runs/48721071007). CI posfusión [48960713120](https://github.com/robdor80/CoreRPG/actions/runs/48960713120) en cola al comprobar; no declarar PASS aún.
- C07 diagnóstico Cloud a 10k: directa 0,63/0,68 ms y agenda 0,36/0,61 ms p95/p99 por 64; 128 proyecciones vs 640.000 consultas, mismo número de anclas relevantes; 30k agenda distribuida 0,50/0,63 ms en T01 final. [Informe](../phases/ud-03-04-i1-r-i1-01c.md), [contrato](../phases/ud-03-04-i1-r-i1-01c-contract.md). El índice es opt-in, la ruta completa se conserva; no equiparar fixture sintético con NPC cognitivos ni certificar C07 PC. Dirección difiere certificación física a G5/P24, manteniendo umbrales y prueba focal autorizada. Sin MSI, consumidores, pins ni cambios de ABI C; recompilación C++ conjunta. I2 pendiente de CI posfusión y encargo. Para I3, profundidad de simulación, cadencia de evaluación y materialización gráfica independientes, niveles adaptativos según relevancia, sin pérdidas de identidad/historia; preservar naturaleza multiproyecto.
