# INV-01 — Dwarf Fortress: investigación técnica y transferencia a CoreRPG

**Fecha:** 30/11/2026 | **Proyecto:** I+D — CoreRPG y Universos Dinámicos | **Responsable:** ChatGPT

**Estado:** investigación documental completada en el alcance accesible; propuestas pendientes de aprobación e implementación. No se ejecutó DF ni Codex, ni se modificaron repositorios, pins, código u oráculos. No es una certificación de rendimiento o producto.

## 1. Método y fuentes

D = hecho documentado o estructura observada (no implica reproducción experimental); I = inferencia; H = hipótesis/propuesta propia. Se distingue fuente primaria (desarrolladores), evidencia de ingeniería inversa (DFHack), referencia secundaria (wiki) y evidencias internas (código y actas de Core/HOST). El código propietario de DF no está disponible íntegramente; los XML describen campos, no el algoritmo ni el formato del save. No se presume que las versiones históricas de las fuentes sean idénticas a la vigente. La conferencia GDC se identifica por su ficha, no se afirma haber visto su grabación. Algunos XML de personalidad/unidad no pudieron abrirse directamente; la parte psicológica se sustenta en el capítulo del autor, devlog y documentación comunitaria. Las capturas de la copia PDF del capítulo de 2021 fallaron, pero su texto fue recuperado y la ficha editorial contrastada. No se fijó un SHA de DFHack master; repetir con un tag compatible antes de experimentar.

### Registro de referencias externas (consulta 30/11/2026)

- [E01] Tarn Adams, *Simulation Principles from Dwarf Fortress*, Game AI Pro 2, cap. 41, pp. 519–520, 2015: https://www.gameaipro.com/GameAIPro2/GameAIPro2_Chapter41_Simulation_Principles_from_Dwarf_Fortress.pdf — fuente primaria, texto y páginas comprobados.
- [E02] Tarn Adams, *Characterization and Emergent Narrative in Dwarf Fortress*, 2021, pp. 151–160, DOI: https://doi.org/10.1515/9783839453452-007 ; texto accesible consultado: https://wileywiggins.com/documents/dorf/Adams%20-%20Characterization%20and%20Emergent%20Narrative%20in%20Dwarf%20F.pdf — fuente primaria.
- [E03] Entrevista técnica a Adams, Game Developer, 2019: https://www.gamedeveloper.com/design/q-a-dissecting-the-development-of-i-dwarf-fortress-i-with-creator-tarn-adams — generación y autonomía.
- [E04] Entrevista técnica a Adams, Game Developer, 2023: https://www.gamedeveloper.com/programming/how-tarn-adams-upgraded-and-optimized-dwarf-fortress-for-its-official-steam-release — activación mundial, continuidad de planes, optimización.
- [E05] Bay 12, devlog 2014: https://www.bay12games.com/dwarves/dev_2014.html — World Activation.
- [E06] Bay 12, devlog 2018: https://www.bay12games.com/dwarves/dev_2018.html — entradas 14/04, 18/05 y releases posteriores, iteración memoria/estrés.
- [E07] Bay 12, características: https://bay12games.com/dwarves/features.html — persistencia del mundo.
- [E08] DFHack, https://github.com/DFHack/df-structures y https://github.com/DFHack/dfhack/blob/develop/docs/dev/Structures-intro.rst — naturaleza de los XML.
- [E09] DFHack, https://github.com/DFHack/df-structures/blob/master/df.history.xml — world_history y eventos.
- [E10] DFHack, https://github.com/DFHack/df-structures/blob/master/df.site.xml — poblaciones y unidades por emplazamiento.
- [E11] DFHack, https://github.com/DFHack/df-structures/blob/master/df.history_figure.xml — vínculos históricos y tareas de tramas.
- [E12] DFHack, https://github.com/DFHack/df-structures/blob/master/df.entity.xml — asociaciones entre entidades históricas y cargos.
- [E13] DFHack, https://docs.dfhack.org/en/stable/docs/tools/exportlegends.html — exportación histórica ampliada.
- [E14] Wiki, https://dwarffortresswiki.org/index.php/Historical_figure y https://dwarffortresswiki.org/index.php/Advanced_world_generation — población abstracta y límites; secundaria, no prueba de algoritmo.
- [E15] Wiki, https://dwarffortresswiki.org/index.php/Personality_facet ; https://dwarffortresswiki.org/index.php/Personality_value ; https://dwarffortresswiki.org/index.php/Personality_need ; https://dwarffortresswiki.org/index.php/Memory_(thought) — referencias secundarias y potencialmente dependientes de versión.
- [E16] Wiki, https://www.dwarffortresswiki.org/index.php/Maximizing_framerate — indicios de cuellos de botella, no benchmark reproducido.
- [E17] GDC 2016, Adams/Short, *Practices in Procedural Generation*: https://www.gdcvault.com/play/1023372/Practices-in-Procedural — ficha de sesión, no transcripción analizada.
- [E18] Bay 12, transcripciones DF Talk: https://bay12games.com/media/df_talk_combined_transcript.html — material adicional, diferenciar planes de funcionalidades.

## 2. Diez áreas investigadas

| Área | D: evidencia de DF | I: interpretación y límite | H: transferencia |
|---|---|---|---|
| Generación | E01/E03: capas ambientales y sucesivas derivaciones con controles de validez | coherencia emerge de restricciones compartidas; no prueba determinismo binario | receta por capas y admisión por clave estable, no copiar geología a todos los juegos |
| Historia | E03/E05/E04: simulación previa y activación durante partida, con diferencias de fidelidad | el registro del pasado puede alimentar conflictos actuales | reutilizar efectos y reloj, bootstrap histórico por lotes |
| Civilizaciones/población | E10/E12/E14: sitios, población abstracta, figuras explícitas y afiliaciones | no simula cada ciudadano por separado; demografía exacta interna no conocida | población S0 y actores S1, migración y conservación por transacción |
| Personalidad | E02/E15: facetas, valores, preferencias y necesidades | modelo lúdico, no validación clínica | perfiles pequeños versionados con consecuencias, no taxonomía universal |
| Memoria/emoción | E06/E02: retención selectiva y modificación psicológica a largo plazo | no hace falta almacenar cada estímulo ni cada frase | episodios acotados, consolidación, causas y cambio gradual |
| Relaciones | E11/E02: parentesco, afiliación, amistad, antagonismo y socialización | almacenamiento de enlaces no revela fórmula de amistad | grafo disperso dirigido multidimensional |
| Autonomía | E03/E04/E15: deberes, actividades propias, planes que sobreviven a worldgen | no prueba uso de GOAP, utility AI ni LLM | política determinista de opciones válidas y agenda persistente |
| Persistencia | E07/E09/E13: mundo compartido entre partidas e historia consultable | no prueba event sourcing, atomicidad ni equivalencia entre plataformas | conservar snapshot/History Core, historial autorizado consultable |
| Abstracción/materialización | E14/E10: selección de figuras y generación local a partir de población | identidad y representación son conceptos separables | conservar identidad de todo individuo emitido; no desindividualizar por descarga |
| Rendimiento | E04: diferir cálculos, buffers reutilizados, indicadores conservadores; E14: límites de población | medir antes de elegir índices; no extrapolar coste de DF | reutilizar agenda, cachés derivadas, presupuesto y banco .01 |

## 3. Estructuras DFHack verificadas

| Fichero | Elementos observados | Qué NO demuestra |
|---|---|---|
| df.history.xml | world_history, events, events_death | formato de guardado o reconstrucción completa por replay |
| df.site.xml | world_population, world_site_inhabitant, unit_placement_infost, nemesis_record, candidatos a nacimientos y matrimonios | frecuencia de actualización, reglas de conservación |
| df.history_figure.xml | familia, pareja, aprendiz, acompañante y tareas referidas a personajes/planes | grafo social ponderado universal, algoritmo de planificación |
| df.entity.xml | entity_entity_link con tipo, destino y fuerza; cargos y responsabilidades | cómo se calcula la diplomacia o si es simétrica |
| exportlegends | exporta datos históricos y poblaciones para herramientas externas | exposición de toda la memoria privada o sustitución del save |

## 4. Arquitectura real contrastada

Referencias internas leídas en GitHub:

- [C01] Core base certificada PC UD-03.01 `4651ec24f837ec7beade0b72d12e2d7ed02bab11`: [WorldState](https://github.com/robdor80/CoreRPG/blob/4651ec24f837ec7beade0b72d12e2d7ed02bab11/include/corerpg/world_state.hpp), [Simulation](https://github.com/robdor80/CoreRPG/blob/4651ec24f837ec7beade0b72d12e2d7ed02bab11/include/corerpg/simulation.hpp), [Timeline](https://github.com/robdor80/CoreRPG/blob/4651ec24f837ec7beade0b72d12e2d7ed02bab11/include/corerpg/timeline.hpp), [4.8](https://github.com/robdor80/CoreRPG/blob/4651ec24f837ec7beade0b72d12e2d7ed02bab11/docs/phases/4.8-entities-population.md), [UD-01](https://github.com/robdor80/CoreRPG/blob/4651ec24f837ec7beade0b72d12e2d7ed02bab11/docs/phases/ud-01-dynamic-universe-audit.md), [banco](https://github.com/robdor80/CoreRPG/blob/4651ec24f837ec7beade0b72d12e2d7ed02bab11/benchmarks/dynamic-universe/README.md).
- [C02] HOST UD-02 normativo, PR [#237](https://github.com/robdor80/Videojuego_StarTrek/pull/237), fusionada `757f83c49018951a625502f2a60c9494a5385257`: [contratos C01–C08](https://github.com/robdor80/Videojuego_StarTrek/blob/757f83c49018951a625502f2a60c9494a5385257/proyecto/docs/architecture/host/UD_02_CONTRATOS_UNIVERSO_DINAMICO_v1_2026-11-29.md).
- [C03] Core [#19 I1](https://github.com/robdor80/CoreRPG/pull/19), fusionada `5c16efb7d4fda096abd45aeeb44e81177c467617`: esquemas tipados. [#20 I2](https://github.com/robdor80/CoreRPG/pull/20), abierta Draft, head `14dfb1855a55c74a7578124059a309ca96ae74fc`: candidato de estado, ciclo vital y transacciones; no confundir con main ni con efectos I3, ni aceptar F04 por diagnóstico diferencial.
- [C04] HOST [#236 B11](https://github.com/robdor80/Videojuego_StarTrek/pull/236), Draft `0263ed09fd28abba674cf91ce600e757bfbb2792`: 1.857 personas, 402 compartimentos, 50 módulos, 15.000 kg carga; 1.389.133 bytes de save inicial. Datos y CI reportados por PR, no repetidos aquí. Generación offline y secuencia definida, no autonomía general ni admisión productiva.
- [C05] Nimroel: referencia indirecta mediante UD-01/UD-02, 50 habitantes, dos emitidos y 48 latentes, pack y pruebas de compatibilidad. No se hizo auditoría nueva del consumidor.

**Ya implementado**: ID monotónico dentro de mundo, relaciones triples dirigidas sin peso, reservas y origen inmutable, `materialize_population` con lote máximo por defecto de 256, Knowledge estructural y ObserverView, ContextBuilder, Persistence y Timeline (4.096 registros totales en baseline); History opcional con restricciones, no registro universal de cada experiencia.

**Previsto**: claves procedural independientes del orden de visita (C02); transacción tipada (C03); agenda causal ampliada (C04); episodios subjetivos, necesidades y relaciones ponderadas (C05); actividades e iniciativa (C06); S0 agregado, S1 individual, S2 detalle, S3 visual (C07); compatibilidad/recuperación (C08). No confundir previsto con implementado. La población histórica 4.8 no admite reposición ni migración automática; conservar origen y añadir representación dinámica conforme a .07. No usar RelationKind para codificar indiscriminadamente magnitudes.

## 5. Registro de propuestas para las seis áreas INV-00

| ID | Área | Clasificación | Propuesta / decisión | Fase |
|---|---|---|---|---|
| DF-01 | Universos vivos | Prevista, reforzar | capas de generación con validación entre capas, semillas por clave, límites explícitos | .03 |
| DF-02 | Universos vivos | Mejora recomendable | precampaña histórica a partir de condiciones iniciales; para Star Trek anclar canon 2383 y no reescribir historia oficial; Nimroel puede generar historia propia | .03/.04/.08, HOST UD-04 |
| DF-03 | Psicología | Mejora recomendable | perfiles pequeños: rasgos, valores, preferencias, necesidades; separación de rasgo estable y emoción temporal | .05 |
| DF-04 | Psicología | Mejora recomendable | selección de recuerdos por categoría y relevancia; consolidación limitada y moduladores de conducta | .05 |
| DF-05 | Relaciones | Prevista, reforzar | aristas dispersas A→B con causa, tiempo, intensidad por dimensión y acceso; no reciprocidad automática | .05 |
| DF-06 | Narrativa emergente | Mejora recomendable | lugares y actividades que produzcan encuentros naturales; diario/historial autorizado de consecuencias | .06 y F12/F13 |
| DF-07 | IA híbrida | Alternativa experimental | decisión determinista de candidatos viables con utilidad acotada, LLM opcional para verbalizar/proponer, sin autoridad | .06 y HOST UD-04 |
| DF-08 | Escalabilidad | Ya parcial/prevista | S0/S1/S2/S3, conservar identidad y obligaciones, no simular cada habitante | .07 |
| DF-09 | Escalabilidad | Alternativa experimental | indicadores conservadores, índices derivados y agrupación de vencimientos; medir contra .01 | .04/.07 |
| DF-10 | Narrativa | Descartada | copiar taxonomías completas o reconstruir biografías desconocidas, simular por frame, LLM por NPC y persistir texto como realidad | todas |

No alterar UD-02: las propuestas concretan sus contratos. No iniciar otra fase durante I2. El límite del 10% de regresión de los controles existentes permanece sin cambios; umbrales nuevos se ratifican en gate propio.

## 6. Diseño experimental propuesto (H, no implementado)

### A. Motor de experiencia (.05)

Cadena: hecho confirmado → observador autorizado → valoración personal → episodio → emoción/estrés → efecto relacional → posible consolidación → cambio de decisión. Mantener separados hecho, conocimiento y recuerdo subjetivo. Episodio: dueño, ID, tick, categoría, referencia autorizada, participantes visibles, fuente, valencia, relevancia, confianza, último recuerdo, estado de retención, versión. Datos numéricos enteros o fixed-point; las reglas concretas del pack. No copiar texto generado como prueba. Causa privada no debe filtrarse por IDs o recuentos.

Experimento: 16/32/64 slots de recuerdos recientes por residente como brazos comparativos, no valores aprobados. Reservar capacidad por categoría (trabajo, vínculos, peligro, logros, etc., declaradas por pack); deduplicar sucesos repetidos y conservar referencia o resumen estructurado cuando sustenta vínculo/decisión. Ponderar relevancia, intensidad y antigüedad; desempate por tick e ID canónicos. Aplicar decaimiento al consultar o vencimiento agendado, no barrer a todos. Cambios de personalidad raros, acotados, reversibles si política lo permite; no modificar por una trivialidad repetida. No borrar causa objetiva al olvidar; nunca declarar historia completa a partir de recuerdos. Prueba: una humillación conocida por A no altera B que no la observó; rumor puede afectar percepción de C sin cambiar verdad; no recontar estrés al restaurar. Detectar espirales de estrés, establecer recuperación, saturación y presupuestos.

### B. Autonomía social (.06)

Filtrar opciones por viabilidad/autoridad/conocimiento y recursos. Puntuar, por ejemplo, beneficio de necesidad, preferencia, meta, vínculo menos coste/riesgo/conflicto; sin fijar pesos aún. Desempate estable, RNG por propósito cuando proceda. Una necesidad no equivale a permiso; una relación positiva no implica aceptación. Persistir actividad, próximos vencimientos y reservas; Core confirma lote. HOST obtiene contexto autorizado y verbaliza; si IA externa falla, fallback determinista. En replay se utiliza respuesta externa aceptada registrada, no se repite inferencia. Escenario A/B: colaborar, recordar, buscarse voluntariamente, desacuerdo, reparar confianza o rechazar. Sin jugador ni IA. Ejecutar variante nave y aldea con mismas invariantes, contenido diferente.

### C. Escala y mundo previo (.03/.04/.07)

S0 población latente con balances/agenda colectiva; S1 identidad y obligaciones sin actor gráfico; S2 lógica fina; S3 presentación. Promoción por contacto significativo, relevancia o responsabilidad según pack, no solo distancia. No demover un individuo a contador si perdería identidad o compromisos. Conservación por intervalo: población final = inicial + nacimientos − muertes + entradas − salidas; distinguir total vivo de total histórico emitido. Migración cambia residencia, no origen. Materialización convierte latente en emitido, no aumenta población viva. Eventos previos al inicio: condiciones iniciales y causas; el reloj normal los aplica por lotes antes de entregar campaña. Separar canon fijo, historia procedural previa y posterior jugable. Probar que cambios de granularidad conservan cantidades y hechos confirmados, sin exigir trayectorias idénticas para agregados aproximados.

## 7. Matriz de pruebas (futura, no ejecutada)

| Prueba | Oráculo |
|---|---|
| P01 admisión A/B vs B/A, retry, restore | mismas claves/atributos iniciales independientes, no exigir mismo ID numérico entre órdenes; no duplicación |
| P02 historia previa por tramos | mismo estado/orden causal para mismo horizonte y entradas; ninguna segunda agenda |
| P03 dos individuos viven sin jugador | actividad válida, episodio, decisión posterior distinta; rechazos correctos |
| P04 reacción a mismo hecho | variación por perfil, determinista por semilla; no fuga de conocimiento |
| P05 memoria por categoría y tormenta de estímulos | memoria acotada, causa significativa preservada, no duplicación al cargar |
| P06 relaciones asimétricas | A→B no implica B→A ni consentimiento; rechazo no modifica relación salvo efecto explícito autorizado |
| P07 promoción, descarga, migración y muerte | identidad, origen, obligaciones, balances e historia conservados |
| P08 escala | 1k/10k/100k individuos y 1M latentes separados; 10k/100k terminales según gates; p50/p95/p99, RSS, snapshot, save/load, bytes por arista/episodio, atraso de agenda |
| P09 continuidad | misma traza al fragmentar avance y guardar/restaurar en otro proceso; fallo transaccional no altera mundo/RNG/IDs |
| P10 compatibilidad | fixtures históricos, F04 Timeline vacía, Nimroel V001, Windows/Linux, ARM64 físico cuando proceda |

Referencias de coste (no resultados de INV-01): banco .01 mide 1k/10k/100k individuos estructurales, millón latente, 4.096 Timeline. La PR #16 comunica p95 de 64 acciones 0,0134–0,0151 ms a 1k, 0,1176–0,1287 a 10k, 3,02–3,24 a 100k; son operaciones estructurales, no deliberaciones. UD-C07 objetivos de diseño PC: p95 ≤10 ms por 64, p99 ≤25 ms, RSS incremental ≤256 MiB a 10k, snapshot ≤128 MiB y save/load ≤3 s. Android provisional a 1k: p95 ≤20 ms, RSS ≤128 MiB, snapshot ≤32 MiB, save/load ≤5 s. No extrapolar a UE ni declarar capacidad física. El candidato I2 tiene su propio banco y sus propios gates abiertos.

## 8. Secuencia y responsables

1. I+D: ChatGPT conserva documento y contrasta futuros estudios; usuario aprueba adopción. No Codex para investigación documental.
2. CoreRPG UD-03.02: terminar I2/I3 por hilo dueño; no introducir mecánicas de DF ni saltar gates. .03 admisión; .04 agenda; .05 personalidad/memoria y relaciones (prioridad de aprovechamiento); .06 iniciativa; .07 escala; .08 validación. ChatGPT define y audita; Codex implementa y prueba tras autorización. Modelo recomendado según contrato UD-02: GPT-6.2 High para .02/.04/.05/.07/.08, Medium .03/.06, sujeto a disponibilidad. No encargo activo desde INV-01.
3. HOST UD-04: escritor único, políticas/generadores, adaptación F04/H09, compatibilidad y exposición autorizada; después de candidato certificado para activación de producto. No duplicar agenda ni saltar pin.
4. Star Trek Legends: contenido/canon/perfiles, F12/F13 y representación UE; Nimroel: perfiles y actividades propias, bridge y pruebas físicas; ambos sólo con contratos y gates aprobados. El Core no conoce Star Trek ni Nimroel.

## 9. Resumen sencillo

Lo más importante no es generar más personajes: es conseguir que vivan y cambien cuando no miramos. Una acción relevante deja un recuerdo que puede influir en la siguiente decisión; los encuentros entre NPC producen nuevas experiencias. El mundo puede mantener a muchos habitantes mediante contadores, mientras preserva individualmente a quienes ya conocemos. Las reglas deben generar los hechos antes de contarlos. No hace falta una IA generativa permanente para que haya vida autónoma. Nuestro diseño ya cubre la mayor parte de las bases; conviene concretar la selección de recuerdos, su influencia y las actividades sociales en .05/.06 y comprobar el coste en .07. No hay que cambiar ahora la planificación.

## 10. Texto para INV-00

INV-01 — Dwarf Fortress: COMPLETADA DOCUMENTALMENTE (30/11/2026). ChatGPT, sin Codex. Fuentes primarias, devlogs, DFHack, documentación y contraste con CoreRPG/UD-02. Hallazgos: generación por capas, historia continua con fidelidad variable, población agregada e identidad persistente, memoria selectiva que modifica conducta, relaciones y autonomía, optimización por frecuencia y relevancia. Cimientos Core existentes; propuestas para .03–.07, prioridad .05/.06. Sin cambios de código, pins, PR ni pruebas de ejecución. Pendiente: aprobación de transferencia y experimentos en sus fases; no bloquea siguiente estudio. INV-02 propuesto: Generative Agents (Stanford/Google), contrastar memoria, reflexión y planificación híbrida.
