# Control maestro — CoreRPG / I+D / Universo Dinámico

Última actualización: 2026-11-30. Responsable de coordinación técnica: ChatGPT en la conversación CoreRPG UD-03.02, por delegación del propietario. Este registro vivo centraliza el seguimiento de UD e I+D; no reemplaza contratos normativos ni certificaciones ni el roadmap histórico. Las conversaciones de control son vistas de este registro, no autoridades independientes. Los demás frentes HOST, Star Trek y Nimroel conservan sus propios controles de producto; aquí se registran sus dependencias de UD.

## 1. Mando y procedimiento

- Coordinación CoreRPG decide prioridades, alcance, dependencias, criterios de aceptación y puerta de implementación; evalúa y consolida hallazgos de I+D.
- I+D investiga, contrasta fuentes primarias, formula propuestas con evidencia, riesgos y fases afectadas; no decide implementar ni abre cambios de producción por su cuenta. Una investigación por conversación; INV-00 registra el progreso.
- Codex implementa y prueba únicamente el incremento autorizado, en PR separada, con SHA base y evidencia. ChatGPT audita y prepara cierre. El propietario conserva las autorizaciones de fusión funcional y aceptación de producto.
- Una sola fase funcional activa; las investigaciones independientes pueden avanzar sin modificar producción. Si un hallazgo exige alterar una puerta ya aprobada, elevarlo a coordinación ANTES de implementar.
- Preferencia operativa: ChatGPT Instant para gestión, síntesis y prompts; avisar al propietario antes de recomendar Medio/Alto para auditorías complejas. Codex Local MSI para pruebas comparables de Windows/rendimiento; Cloud para tareas compatibles con su entorno, sin atribuirle resultados MSI.
- En cada cierre: verificar SHA, PR, CI previa y posfusión, alcance, limitaciones, evidencias y siguiente paso. Actualizar este fichero; no confundir fusionado con certificado.
- Fuente normativa: [UD-02](https://github.com/robdor80/Videojuego_StarTrek/blob/757f83c49018951a625502f2a60c9494a5385257/proyecto/docs/architecture/host/UD_02_CONTRATOS_UNIVERSO_DINAMICO_v1_2026-11-29.md). En caso de conflicto prevalece el contrato; no modificarlo sin revisión explícita.

## 2. Registro UD

Base funcional certificada PC: `4d0b4aedfabf20cd10199d3bd10aadef72280715` (PR #20; [CI 6/6](https://github.com/robdor80/CoreRPG/actions/runs/46407331473)). Los commits exclusivamente documentales posteriores no equivalen a nueva certificación funcional.

| Fase | Estado | Evidencia / dependencia |
| --- | --- | --- |
| UD-00 | Aprobada | Viabilidad y planificación |
| UD-01 | Cerrada | [PR #14](https://github.com/robdor80/CoreRPG/pull/14) |
| UD-02 | Cerrada documental | Contratos normativos C01–C08 / UDA01–14 |
| UD-03.01 | Certificada PC | [PR #17](https://github.com/robdor80/CoreRPG/pull/17), baseline 4651ec24 |
| UD-03.02 diseño | Cerrado documental | [PR #18](https://github.com/robdor80/CoreRPG/pull/18) |
| UD-03.02-I1 | Certificada PC | [PR #19](https://github.com/robdor80/CoreRPG/pull/19) |
| UD-03.02-I2 | Certificada PC | [PR #20](https://github.com/robdor80/CoreRPG/pull/20), HOST #238 |
| UD-03.02-I3 | Encargada a Codex Local; ejecución comunicada por el propietario | [Diseño I3](../phases/ud-03-02-typed-state-effects.md); candidato y evidencias pendientes; no interferir desde I+D |
| UD-03.03 | Pendiente | Admisión procedural; depende del cierre .02 |
| UD-03.04 | Pendiente | Agenda y causalidad; depende de .02 |
| UD-03.05 | Pendiente | Psicología, memoria y relaciones; depende de .02/.04 |
| UD-03.06 | Pendiente | Actividades e iniciativa; depende de .03–.05 |
| UD-03.07 | Pendiente | Población, escala e historia tipada; depende de .03–.06 |
| UD-03.08 | Pendiente | Validación integrada; depende de todos los anteriores |
| HOST UD-04 | Pendiente | Integración y migraciones autorizadas tras gates Core |
| Consumidores | Pendiente de UD | Star Trek F12/F13 y Nimroel: políticas, contenido, presentación y aceptación |

I2: 406 PASS Core-only, 526 PASS ContentJson+pack y un SKIP histórico Windows; CI previa 12/12, posfusión 6/6. [HOST #238](https://github.com/robdor80/Videojuego_StarTrek/pull/238), autorización HOST-COMPAT-UD-03.02-I2-001 para candidato 14dfb1855a55c74a7578124059a309ca96ae74fc: 6/6 campañas, 370 bloques, 1.948.872 hechos, seis continuaciones; posfusión 5/5. Aceptación histórica, no integración productiva.

## 3. Registro I+D

Áreas: universos vivos, psicología NPC, relaciones sociales, narrativa emergente, rendimiento/escalabilidad, IA híbrida. INV-00 es seguimiento; no realiza investigaciones. Propuestas aceptadas en principio no son algoritmos certificados ni autorización de implementación.

| ID | Investigación | Estado / siguiente acción |
| --- | --- | --- |
| INV-00 | Control maestro | Activo; sincronizar con este registro |
| INV-01 | Dwarf Fortress / DFHack | Archivada y evaluada; [inventario](../investigacion/INV-01_Dwarf_Fortress/README.md), PR #21/#22 cerradas |
| INV-02 | Stanford/Google Generative Agents | Archivada y evaluada; originales recuperados, PR #23 fusionada, CI posfusión 6/6; [inventario](../investigacion/INV-02_Stanford_Google/README.md) |
| INV-03 | RimWorld | Evaluación documental favorable; [informe](../investigacion/INV-03_RimWorld/README.md), PR #24; RW06+RW09 prioritarios, sin experimentos ejecutados |
| INV-04 | Shadows of Doubt | Pendiente |
| INV-05 | X4: Foundations | Pendiente |
| INV-06 | Crusader Kings III | Pendiente |
| INV-07 | Caves of Qud | Pendiente |
| INV-08 | Kenshi | Pendiente |
| INV-09 | Investigaciones científicas adicionales | Pendiente |
| INV-10 | Motores abiertos | Pendiente |
| INV-11 | Optimización y escalabilidad | Adelantar estudio focalizado RW06+RW09 antes del diseño .04; ampliar almacenamiento y escala antes de .05/.07 |
| INV-12 | Arquitecturas híbridas C++/IA | Pendiente; antes de integración IA HOST |
| INV-13 | Comparativa global | Pendiente; consolidación continua por puertas, no esperar al final |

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

## 5. Pendientes independientes y límites

Android/ARM64 físico; History tipada y migración de campañas legacy; agenda tipada; exposición autorizada de datos nuevos; integración y pins de producción; aceptaciones visuales HOST H06/H07/F06 en MSI. No bloquear I3 por aceptaciones gráficas ni atribuirles cierre aquí. History v1 permanece fail-closed. No activar producto con I2/I3. Los seis rechazos oficiales iniciales de procedencia se conservan como evidencia anterior a HOST #238.

## 6. Próxima orden

1. I3: encargo lanzado a Codex Local, GPT-6.2 High recomendado; esperar informe y SHA candidato para auditoría y nueva autorización HOST si procede. No iniciar .03 hasta cerrar .02.
2. PR #24: evaluación favorable y coordinación documental; comprobar CI de revisión final y solicitar autorización de fusión. PR #21/#22/#23 cerradas con CI posterior aprobada.
3. I+D: INV-11 focalizada RW06+RW09 antes de diseñar .04; después retomar INV-04. No ejecutar encargos Codex de fases futuras sin orden de coordinación.

## 7. Historial breve

- 2026-11-30: I2 fusionada, CI posfusión 6/6; certificación PC; aceptación HOST verificada. INV-01 e INV-02 recibidas y evaluadas, ajustes al diseño documental; se centraliza el seguimiento por delegación del propietario. I3 sin iniciar.

- 2026-11-30: PR #21/#22/#23 fusionadas, CI posfusión 6/6 cada una; originales INV-02 recuperados. I3 encargada a Codex Local según propietario. INV-03 evaluada; priorizar estudio RW06+RW09 antes de .04, sin alterar I3. PR #24 pendiente de autorización y CI de revisión coordinada.
