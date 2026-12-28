# UD-03.07 · I0 · D06 — Escalabilidad y actualización selectiva
Candidato documental G0. Base funcional afc9d7c727723ed6d67a330c80747de0bbc6042b. Depende de D01–D05, [UD-02 C07/UDA09/UDA10](https://github.com/robdor80/Videojuego_StarTrek/blob/757f83c49018951a625502f2a60c9494a5385257/proyecto/docs/architecture/host/UD_02_CONTRATOS_UNIVERSO_DINAMICO_v1_2026-11-29.md), [I7](ud-03-06-i7-contrato.md), [INV11.02](../investigacion/INV-11_Escalabilidad/INV-11.02/04_Dictamen_Control_Maestro.md). Alcance I3 P13–P18. Sin implementación ni benchmark.

## 1. Niveles normativos y autoridad
| Nivel | Representación | Obligación |
|---|---|---|
| S0 | Cohortes latentes, balances y agenda colectiva | Sin identidad individual emitida ni historia individual ficticia |
| S1 | Individuo lógico persistente | Identidad, relaciones, memoria, actividad, compromisos, edad y agenda; no requiere actor gráfico |
| S2 | Mayor resolución lógica según relevancia y política | Mismos invariantes, autoridad y reloj; granularidad explícita |
| S3 | Representación gráfica HOST | Proyección, no nivel de autoridad; no modifica simulación por visibilidad |
Archivo cerrado D05 no es S0 ni sustituto de vida activa. Un individuo emitido descargado conserva identidad y obligaciones; su representación persistente sigue siendo individual. No reducir NPC relevantes a agregado anónimo por distancia. Core único escritor; pack define política versionada, HOST solicita cambios autorizados, cámara no es entrada de decisión lógica. Intervención real del jugador sí puede cambiar hechos. Capacidad cognitiva, personalidad y competencia no dependen de fidelidad gráfica.

## 2. Transiciones conservativas
S0→S1: seleccionar cantidad/cohorte elegible por criterio reproducible y presupuesto, reservar capacidad, validar origen y claves procedurales, materializar en frontera D03/D04; decrementar L e incrementar I exactamente, sin nacimiento. No emitir IDs por preview; semilla de receta y clave lógica estables según UD-02, no consumir RNG de runtime por consulta. Repetición recupera identidad sin resetear vida. Antecedentes sintéticos D05 una sola vez; no inventar genealogía acreditada. Identidades numéricas pueden variar por orden de admisión independiente, no exigir igualdad fuera de mismo orden/entradas; conservar claves y atributos iniciales por receta.
S1↔S2: cambiar granularidad prospectiva, conservar anclas, agenda, actividad/tránsito, reservas, causas, memoria, permisos y RNG confirmado. No repetir efectos ni adelantar reloj individual. Descarga/retorno: conservar estado lógico mínimo suficiente y referencias persistentes; reconstruir representación sin reejecutar acciones. No descargar si obligaciones no pueden seguir atendidas. Transición fallida conserva estado anterior. Selección por demanda lógica, compromisos, vencimientos, riesgo, interacción y política; umbrales/histéresis candidatos a medir, no constantes fijadas. S3 no activa ni desactiva lógica. Priorizar trabajo causal obligatorio sobre promociones opcionales.
Equivalencia exacta a mismo modelo, perfil, estado inicial e inputs ordenados: traza confirmada, RNG, identidades, balances, compromisos, créditos, causas y resultados, independiente de troceado, cámara y restauración. Entre fidelidades distintas no prometer trayectoria idéntica; preservar invariantes y prefijo. Aproximación solo en estadísticas agregadas declaradas, con magnitud, referencia, error/tolerancia ratificada, semilla y versión. No aproximar identidad, balance entero, autoridad, recibos ni hechos individuales confirmados.

## 3. Planificación selectiva
Reutilizar Timeline, AgendaKey, anclas, suscripciones, continuaciones y planificador .06; no segundo scheduler. Programar siguiente frontera significativa (umbral vital, vencimiento, necesidad, fin de actividad, cambio de recurso, compromiso, demanda o revisión autorizada). Calcular valores derivados por ancla D02 sin actualizar cada tick. Despertar solo actores/cohortes afectados mediante dependencias y suscripciones; invalidación por generación, coalescer avisos redundantes solo si preserva semántica. Trabajo pendiente ordenado canónicamente; cursor persistente distingue prefijo y empate pendiente. No avanzar watermark más allá de trabajo anterior pendiente. Replanificación conserva causas, no borra terminales. Urgencias y revocaciones respetan orden normativo UD-02/.04; no reordenar históricos por conveniencia.
Presupuesto agotado devuelve reached_tick/more/continuación según contrato; no saltar actividad, perder evento, conceder crédito por espera ni avanzar reloj artificialmente. Toda recurrencia progresa en tick o consume límite causal explícito; detectar bucles y rechazar de forma recuperable. Fan-out grande se divide en continuaciones acotadas con barrera inmediata cuando exigida (muerte D03), sin dejar permisos inválidos. Evitar inanición mediante política determinista compatible con orden causal; medir antigüedad de cola, no prometer latencia de simulación si carga supera capacidad. Catch-up por fronteras, no replay de ticks vacíos; aproximación agregada solo bajo contrato anterior.

## 4. Índices dispersos y selección
Índices candidatos por unidad/cohorte, fecha de próxima frontera, suscripción, recurso/servicio, habilidad/credencial, disponibilidad, interés/contacto, demanda/compromiso, proyecto/oportunidad, sujeto/intervalo histórico y dependencia de retención. Solo materializar índices con beneficio medido. Derivados reconstruibles de autoridad; no almacenar permisos como verdad, revalidar al ejecutar. Orden estable por claves, desempate canónico, páginas y cursores acotados, sin dependencia de hash/orden de hilos. Filtrar elegibilidad y acceso antes de ranking; búsqueda de parejas/contactos/proyectos por candidatos locales/dispersos, no producto cartesiano. Si página sin elegibles, continuar con presupuesto y cursor; no declarar ausencia global sin completar búsqueda. No generar aristas para todos los pares ni memorias por latente.
Objetivos de complejidad candidatos: consulta puntual O(log N) o equivalente medido, recorrido O(log N + K) más coste de filtros, actualización proporcional a cambios y aristas afectadas; K y fan-out acotados por página. No afirmar que todo coste existente cumple esos objetivos. Medir candidatos examinados/rechazados, páginas, aristas, invalidaciones, nodos copiados y bytes. Reconstrucción completa permitida en restore/diagnóstico con presupuesto explícito, no por tick. No duplicar índices de alto coste sin comparar alternativa.
Contraste: [timeline.hpp](../../include/corerpg/timeline.hpp) contiene AgendaWorkBudget, continuación, heap e índice denso derivados, suscripciones; evaluar coste de IDs dispersos y terminales históricos. [src/personal_index.hpp](../../src/personal_index.hpp) (ruta real, corrige referencia implícita de D01) contiene AVL inmutable con copia de camino, recorrido desde clave y reconstrucción ordenada; no garantiza bajo coste con raíces retenidas. [population.cpp](../../src/population.cpp) consume reserva latente al materializar; no acredita modelo demográfico dinámico. INV11.02 OP09/10/11 exige retorno coherente, índices medidos y restauración de actividad/tránsito; INV15 oportunidades/proyectos con selección acotada. No introducir Mass/UE ni optimización gráfica en Core.

## 5. Presupuestos y presión de memoria
Conservar C07 I7: avance de 64 p95 <=10 ms y p99 <=25 ms, RSS/WS incremental <=256 MiB a 10k incluidas capturas/raíces coexistentes, archivo <=128 MiB, guardado durable y restauración p95 <=3 s cada uno. D05 admisión conjunta tipado 64, agenda 64, orígenes 32, raíz técnica 256 MiB; perfiles anteriores intactos; admisión no equivale a rendimiento. G8 WS 244,390625 MiB, margen 11,609375 MiB; no tratar margen como presupuesto libre garantizado. D-06-STORE: medir raíces coexistentes, buffers, índices, terminales y reservas; memoria privada/solicitada separadas del WS/RSS. No subir límites por conveniencia.
Presupuestos candidatos independientes: acciones, decisiones, expansiones, candidatos/páginas, efectos/recibos, cruces, materializaciones, fan-out, bytes temporales y trabajo de compactación/reconstrucción. Cargo antes de efecto, reservar conjunto D03; no eludir límite dividiendo artificialmente operaciones. Ajuste de tamaño de lote no altera semántica. Si presión, primero medir y reducir copias/índices/cachés reconstruibles, descargar representación sin perder obligaciones, consolidar solo según D05/D07; no degradar memoria/IA ni borrar causas silenciosamente. Si no cabe, backpressure explícita y recuperable. No fijar nuevos K, frecuencia, cuotas o SLA hasta D08/G0 y evidencia. Android provisional UD-02 a 1k: p95 <=20 ms, RSS <=128 MiB, snapshot <=32 MiB, save/load <=5 s; no certificación ARM64 ni HOST/UI aquí.

## 6. Banco escalonado candidato
| Serie | Carga | Propósito |
|---|---|---|
| R0 | 2/8/32 | Oráculo independiente paso a paso, equivalencia y conservación |
| R1 | 1k residentes | Profundidad acumulativa, ciclo vital/historia/actividad, referencia .06 |
| R2 | Control .05 | Regresión cognitiva/social y coste base |
| R3 | 10k residentes, olas 10/25/50/100% | C07 contractual y carga mixta real; no solo pares de agenda |
| R4 | Contención y simultaneidad | Fan-out, muerte, migración, reservas, páginas y recuperación |
| R5 | 30k residentes | Diagnóstico histórico NOT_RUN; no sustituye UDA10 |
| E100 | 100k residentes | Estrés normativo UDA10, carga y límites declarados |
| EL1M | 1M latentes | Estrés separado, cohortes, balances, materialización acotada |
| ET100 | 100k terminales | Retención, dedup, referencias y coste histórico |
No exigir todos los máximos simultáneos ni afirmar C07 a 100k con umbral de 10k. D08 ratifica perfiles, horizonte, criterios de estrés y tratamiento de fallos antes de ejecutar; no convertir UDA10 en opcional. Medir crecimiento por escala, horizonte y fracción activa; separar coste lógico de UE/VRAM. R1/R3 conservan series ordinaria/activa/agregada y remates, 30 pares ordinarios y 30 activos por escala contractual, warmup descartado, rango superior x[ceil(p*n)], máximos y p50/p95/p99. Registrar entorno, compilador, seed, SHA, comandos, CSV/logs y huellas; caché SO declarada. G5 Cloud/G6 MSI final, no campañas físicas redundantes salvo riesgo justificado. No extrapolar Cloud x64 a MSI/ARM64.
Instrumentación: bytes por entidad/cohorte/arista/episodio/terminal, pico incremental y absoluto, memoria privada y solicitada, raíces retenidas, buffers, tamaño de archivo/generación, tiempos de guardado durable/restore/reconstrucción, avance 64, throughput, catch-up día/año, cola y retraso, candidatos, decisiones, efectos, créditos, ACK, reservas, coste por evento/actor activo. Medir carga vacía, ordinaria, activa, agregada y contención por separado. Comparar baseline .06 con extensión activada/desactivada en entorno comparable; no confundir menor trabajo con optimización si se perdió funcionalidad.

## 7. Oráculos candidatos — NOT_RUN
| ID | Escenario | Resultado |
|---|---|---|
| SC01 | Perfil deshabilitado | Regresión histórica intacta |
| SC02 | Cámara presente/ausente, mismos inputs | Misma traza lógica |
| SC03 | S0→S1, replay, descarga y retorno | Balance e identidad conservados, sin nacimiento falso |
| SC04 | S1↔S2 durante actividad/tránsito | Prefijo, reservas, memoria y obligaciones intactos |
| SC05 | Avance partido/continuo y catch-up | Igual resultado a mismo modelo/entrada |
| SC06 | Aproximación agregada | Error declarado medido, balances exactos |
| SC07 | Presupuesto agotado en empate | Cursor y prefijo válidos, sin salto ni duplicado |
| SC08 | Fan-out, muerte y revocación | Barrera y orden causal, continuación recuperable |
| SC09 | Índice reconstruido tras restore | Mismos candidatos/orden autorizado, sin fuga |
| SC10 | Página sin elegibles y búsqueda dispersa | Continuación acotada, no falso negativo global |
| SC11 | 1k/10k olas activas | C07 y regresión acumulativa |
| SC12 | 30k diagnóstico | Resultado y límites reportados, no certificación indebida |
| SC13 | 100k residentes y 1M latentes separados | UDA10, sin objeto por latente ni coste N² |
| SC14 | 100k terminales y replay | Retención y dedup seguros |
| SC15 | Captura/raíces coexistentes y presión | Cargo real medido, no pérdida semántica |
| SC16 | Fallo de transición/restore | Estado anterior o generación confirmada, sin doble efecto |
| SC17 | Campaña prolongada y actividad autónoma | Continuidad, crecimiento y catch-up medidos |
| SC18 | Índices de intereses/proyectos con permisos | Selección acotada, sin omnisciencia ni concesión de autoridad |
D08 consolida con LV/VE/DM/HM, UDA09/10, R0–R5 y protocolos seleccionados INV11.02/INV15 sin duplicar campañas. No ejecutar V1–V5/A1–A12 por mera correspondencia documental.

## 8. Decisiones y límites
Propuestas G0: política de fidelidad lógica explícita, planificación por fronteras, índices dispersos medidos, presupuestos multidimensionales y banco escalonado. No fijar estructuras definitivas, K, umbrales de promoción, error estadístico, frecuencia, formato ni nuevos límites. Pendiente medir complejidad real, coste de índices densos/AVL, coexistencia de raíces y margen G8; no afirmar optimización conseguida. D07/D08 pendientes. PGAD auditoría conjunta G0, Control Maestro ratifica. No fusionar ni iniciar D07.
