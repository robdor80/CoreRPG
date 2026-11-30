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


---

# INV-01.01 — DFHack: evidencia estructural y transferencia a CoreRPG

**Fecha:** 30/11/2026 · **Responsable:** ChatGPT · **Proyecto:** I+D — CoreRPG y Universos Dinámicos.

**Estado:** ampliación documental completada; experimentos de ejecución pendientes. Complementa INV-01 sin sustituir sus fuentes primarias ni modificar sus conclusiones que no se revisan aquí. Ningún código, pin, rama, contrato normativo ni repositorio de producción modificado. No se ha utilizado Codex.

## 1. Alcance y método

D = documentación o estructura directamente comprobada; I = interpretación razonada, no algoritmo demostrado; H = propuesta propia, no resultado certificado. Una definición XML describe disposición de datos en memoria, no garantiza cómo se actualiza ni qué se serializa en cada transición. Los comentarios de ingeniería inversa que contienen dudas se consideran hipótesis de DFHack, no confirmaciones del desarrollador.

Se han consultado los tres enlaces aportados: [manual oficial](https://docs.dfhack.org/en/stable/) (versión mostrada 53.17-r1), [hilo Reddit](https://www.reddit.com/r/dwarffortress/comments/17yr2k6/dfhack_tutorial/) (principalmente automatización y aprendizaje del usuario, de 2023), [wiki](https://dwarffortresswiki.org/index.php/Utility:DFHack) (acceso directo 429; contenido parcial recuperado del índice de búsqueda, de carácter secundario). No se trata al hilo como evidencia del algoritmo de DF.

Se ha recuperado contenido de GitHub mediante lectura de archivos, incluyendo el XML de personalidad que faltaba en INV-01. Revisión de estructuras examinada: `611369f12c5f214e0f8114900398ba74e8a2dd2f`. No se ha verificado que sea exactamente el submódulo distribuido con DFHack 53.17-r1: fijar esa correspondencia antes de ejecutar un laboratorio. Las líneas de las referencias corresponden a dicha revisión. DF/DFHack no se han instalado o ejecutado desde esta sesión.

## 2. Qué aporta DFHack y qué no aporta

D: los XML del repositorio df-structures se transforman mediante codegen.pl en cabeceras C++ y metadatos accesibles por Lua. Los símbolos globales y tablas virtuales se describen por separado. El acceso en proceso evita el coste de la inspección remota, pero los cambios de layout obligan a reconstruir el código compatible. Véase [definiciones de datos](https://docs.dfhack.org/en/stable/docs/dev/Structures-intro.html) y [Lua API](https://docs.dfhack.org/en/stable/docs/dev/Lua%20API.html).

D: la porción abierta g_src de Bay 12 contiene integración de plataforma, presentación, sincronización y RNG, pero la llamada mainloop que realiza simulación y UI sigue cerrada. [Notas de g_src](https://docs.dfhack.org/en/stable/docs/dev/g_src-notes.html) usa DF Classic Linux 53.16 como referencia, no el motor entero. No confundir su arquitectura de dos hilos con paralelismo de todos los NPC.

D: DFHack ofrece acceso prácticamente directo a memoria. Un puntero que ya no sea válido puede ser peligroso. No usar referencias prestadas tras avanzar, recargar o descargar el mundo; copiar únicamente valores escalares durante una frontera estable. No copiar punteros, direcciones, ni suponer que un índice de vector es identidad persistente. Los plugins y scripts pueden cambiar comportamiento del juego; su código no prueba que vanilla haga lo mismo.

H: para CoreRPG interesa la capacidad de inspección y trazabilidad, no la posibilidad de escribir memoria sin pasar por reglas. Mantener Inspector privilegiado, ObserverView para consumidores y API transaccional como único camino de mutación. El sistema de identidad de tipos de DFHack es una capa de reflexión C++/Lua, no una identidad de personaje; no confundirlo con EntityId.

## 3. Inventario estructural verificado (D)

| Archivo en revisión fija | Estructura comprobada | Implicación y límite |
|---|---|---|
| [df.personality.xml L1374–1413](https://github.com/DFHack/df-structures/blob/611369f12c5f214e0f8114900398ba74e8a2dd2f/df.personality.xml#L1374-L1413) | `personality_needst`: id de necesidad, foco, intensidad, referencia contextual de deidad | D: diferencia necesidad e impacto en concentración; comentarios describen satisfacción y decaimiento, no ecuación completa. |
| [df.personality.xml L1430–1466](https://github.com/DFHack/df-structures/blob/611369f12c5f214e0f8114900398ba74e8a2dd2f/df.personality.xml#L1430-L1466) | `unit_emotion_memory`: emoción, fuerza, fuerza relativa, circunstancia, subcircunstancia, gravedad, flags, creación/último uso. `personality_core_memoryst`: rasgo/valor anterior y posterior. `personality_memory_handlerst`: 8 shortterm, 8 longterm y vector core_memories. | D: niveles diferenciados, no prueba del límite de toda memoria, cadencia o política de selección. |
| [df.personality.xml L1487–1526](https://github.com/DFHack/df-structures/blob/611369f12c5f214e0f8114900398ba74e8a2dd2f/df.personality.xml#L1487-L1526) | valores, ética, emociones, metas, preferencias, rasgos, cultura, hábitos, estrés actual/largo plazo, necesidades, cambios temporales de rasgos, memoria, foco | D: estado individual estructurado. No se conocen todos los pesos, escalas y transiciones. |
| [df.soul.xml L39–75](https://github.com/DFHack/df-structures/blob/611369f12c5f214e0f8114900398ba74e8a2dd2f/df.soul.xml#L39-L75) | `unit_soul` contiene personalidad | D: asociación de estado mental a la unidad mediante soul. |
| [df.unit.xml L2731](https://github.com/DFHack/df-structures/blob/611369f12c5f214e0f8114900398ba74e8a2dd2f/df.unit.xml#L2731), [L2782](https://github.com/DFHack/df-structures/blob/611369f12c5f214e0f8114900398ba74e8a2dd2f/df.unit.xml#L2782), [L2972–3001](https://github.com/DFHack/df-structures/blob/611369f12c5f214e0f8114900398ba74e8a2dd2f/df.unit.xml#L2972-L3001) | vínculos específicos de unidad, trabajo actual, soul actual, id de figura histórica | D: cuerpo activo, mente y figura histórica conectados. No toda unidad tiene figura histórica. |
| [df.history_figure.xml L124–127](https://github.com/DFHack/df-structures/blob/611369f12c5f214e0f8114900398ba74e8a2dd2f/df.history_figure.xml#L124-L127), [L797–811](https://github.com/DFHack/df-structures/blob/611369f12c5f214e0f8114900398ba74e8a2dd2f/df.history_figure.xml#L797-L811) | perfil histórico incluye personalidad completa, ubicación, conocimiento, reputación, relaciones y habilidades mediante campos/punteros | D: figura histórica tiene capacidad de guardar estos datos; no prueba continuidad exacta de todos ellos fuera de escena. |
| [df.history_figure.xml L494–533](https://github.com/DFHack/df-structures/blob/611369f12c5f214e0f8114900398ba74e8a2dd2f/df.history_figure.xml#L494-L533), [L773–795](https://github.com/DFHack/df-structures/blob/611369f12c5f214e0f8114900398ba74e8a2dd2f/df.history_figure.xml#L773-L795) | relaciones visuales, históricas y por identidad, actitud, contador, rango, encuentros y campos temporales de confianza/paciencia/agitación | D: percepción social y vínculo histórico no son idénticos. El significado de counter y algunas fechas sigue incierto según comentarios del propio XML. |
| [df.history_figure.xml L943–996](https://github.com/DFHack/df-structures/blob/611369f12c5f214e0f8114900398ba74e8a2dd2f/df.history_figure.xml#L943-L996) | enlace tipado entre figuras con destino y fuerza, subtipos familiares, parejas, amantes, aprendizaje y compañía | D: existen vínculos formales estructurados; no demuestra fórmula de atracción ni reciprocidad universal. |
| [df.site.xml L54–80](https://github.com/DFHack/df-structures/blob/611369f12c5f214e0f8114900398ba74e8a2dd2f/df.site.xml#L54-L80) | count de habitantes por especificador, nemesis, colocación de unidades, candidatos a nacimientos y matrimonios | D: coexisten recuentos agregados e individuos y listas de candidatos. No prueba conservación exacta o granularidad demográfica. |
| [df.entity.xml L1406–1436](https://github.com/DFHack/df-structures/blob/611369f12c5f214e0f8114900398ba74e8a2dd2f/df.entity.xml#L1406-L1436) | organizaciones con asociaciones, ubicaciones, IDs de figuras, almacenamiento por chunks | D: relaciones de pertenencia separadas; no trasladar el tamaño de chunks a Core por analogía. |
| [df.history_figure.xml L693–760](https://github.com/DFHack/df-structures/blob/611369f12c5f214e0f8114900398ba74e8a2dd2f/df.history_figure.xml#L693-L760), [df.activity.xml L944–951](https://github.com/DFHack/df-structures/blob/611369f12c5f214e0f8114900398ba74e8a2dd2f/df.activity.xml#L944-L951) | tareas de intriga, mensajes, delegaciones; actividad con ID, tipo, eventos | D: representación de tareas y actividades; no demuestra algoritmo general de elección o planificación. |

Huellas de blobs recuperados: personalidad `ae398184a61756550f2d6b250bfc75decd2fd992`; soul `f00b042f96b68f7c9cd20e96336f8fd00ddaac63`; unit `e331a828c3247d5fe8704007e037be00a667dd5a`; history_figure `931a3cbbebaf8e991e58003a4cc45cc6f0a0d1a8`; site `e3e3580da33d0157e4f8ccc6040f10ad7c7d0375`; entity `d3abfa21018bed0d2131f7aaec08b1ae8f91b656`; activity `d68f2f7cbf188fe462e43a8ff3585ae8f9921b35`; job `3160dcfd3d508ef82a2e08d34196b3b0ffd5515b`. Son identificadores Git, no hashes de un save ni prueba de ejecución.

## 4. Transferencia a UD-03.05: psicología con memoria acotada

I: el almacenamiento de recuerdos a corto/largo plazo y cambios fundamentales ofrece una estrategia de coste acotado sin renunciar a evolución personal. Los 8+8 huecos son una decisión de DF, no un objetivo automático para nosotros. El vector de recuerdos fundamentales no tiene un máximo declarado en esa definición. Un recuerdo subjetivo tampoco sustituye el registro objetivo del acontecimiento.

H: diseñar tres capas de memoria de relevancia distinta: episodio reciente, episodio consolidado y ancla autobiográfica. Por episodio: owner ID, episodio ID, evento opcional autorizado, tick de percepción y creación, fuente (directo, relato, inferencia), participantes autorizados, confianza, etiqueta emocional, intensidad, último recuerdo, número de recuperaciones, relevancia y estado. Las anclas guardan la causa de cambios persistentes en rasgos/valores (antes/después, regla y versión). Un resumen no autoriza a inventar hechos ni borrar la causa original. No duplicar todo el evento por observador. No guardar prompt ni diálogo generado como verdad del mundo.

H: separación del perfil base versionado, rasgos duraderos, modificadores transitorios, estado emocional, estrés sostenido, necesidades (intensidad, satisfacción, fecha), metas y preferencias. Las reglas de dominio por pack deciden las dimensiones y sus escalas. Probar rasgos mínimos reutilizables antes de ampliar por variedad. Distinguir valores/ética, gustos, necesidades y metas; ningún atributo implica consentimiento, obediencia o amor.

H: consolidación determinista y acotada por presupuesto. Evaluar alternativas: (A) últimos K episodios; (B) top K por relevancia; (C) reciente + significativo + anclas, con desempate canónico por tick/ID, preservación de causas y retención versionada. Probar saturación de anclas: conservar causa necesaria mediante resumen estructurado y archivo autorizado, no crecimiento ilimitado ni descarte silencioso. No fijar K en este estudio. La selección puede considerar impacto, novedad, repetición, recencia y vínculo con objetivos, pero no afirmar que esa sea la fórmula de DF.

H: reacción inmediata → modificación temporal → consolidación de experiencia → posible cambio gradual de rasgo bajo regla y presupuesto. Las reacciones de A y B pueden divergir ante un mismo evento. Evitar oscilaciones, efectos de acumulación y cambios extremos por un suceso banal. Incluir valencia positiva y negativa, recuperación, diferencias individuales y límites. No simular psicología clínica.

## 5. Relaciones y conocimiento: no mezclar estados

D: DF distingue enlaces estructurales, perfiles sociales vinculados a identidades y campos de actitud transitoria. I: las relaciones pueden modelarse con perspectivas individuales, evitando una única puntuación recíproca. H: Core debe conservar relación formal (parentesco, asociación, rango), relación subjetiva dirigida (confianza, afinidad, respeto, atracción, etc., solo si el pack lo justifica), y conocimiento sobre la otra persona como tres familias de datos. Una relación formal puede ser bilateral por regla de dominio; la confianza no debe serlo automáticamente.

H: índices derivados por origen/destino y lista de contactos significativos, no matriz N². Valores neutros implícitos no deben revelar la existencia de personas desconocidas. Guardar último encuentro, contadores significativos y causa cuando sea necesario. Consultas desde ObserverView, nunca Inspector/History raw a NPC, IA o UI pública. Un observador puede tener identidad equivocada o una creencia basada en rumor sin cambiar hechos objetivos; ese caso necesita reglas explícitas, no invención de datos.

Ejemplo Star Trek: A recibe ayuda de B en una emergencia. El hecho se confirma una vez. A percibe ayuda y aumenta confianza; B considera que cumplió su deber y puede no aumentar amistad. C no estaba presente: si recibe un informe, solo conoce el relato y su procedencia. Se guarda y restaura el mundo; A elige voluntariamente a B para una actividad futura, incluso sin que esté presente el jugador. Nimroel: sustituir emergencia espacial por ayuda en cosecha o defensa de una aldea. Misma estructura, diferentes reglas.

## 6. Generación, población, historia y actividades

D: la API `dfhack.units.createUnit` (consultar firma de la versión fijada en [Lua API](https://docs.dfhack.org/en/stable/docs/dev/Lua%20API.html)) describe creación de cuerpo/mente sin figura histórica, afiliación ni activación automática en el mapa. No confundir una herramienta de creación de DFHack con el algoritmo vanilla. El script [modtools/create-unit](https://github.com/DFHack/scripts/blob/master/modtools/create-unit.lua) muestra una posible construcción de enlaces entre unidad, nemesis, figura histórica, organización y evento de ingreso; referencia móvil, no fijada a la revisión XML. Usar esta observación para justificar admisión atómica, no copiar su escritura directa.

H: conservar el contrato UD-C02: claves procedurales estables independientes del orden de visita, origen inmutable, idempotencia, referencias por clave resueltas en lote y ausencia de IDs/RNG consumidos en rechazo. Usar recetas por capas ya descritas en INV-01, con dependencias explícitas y validación de consistencia. Una vez emitida, la identidad conserva biografía incluso si se descarga UE/Godot; no introducir otra autoridad para la personalidad. Población S0 cambia mediante flujos conservativos (nacimiento/muerte/migración); S1 mantiene individuos significativos y compromisos. Los registros de historia previa deben producir consecuencias por las mismas reglas de dominio o por un bootstrap equivalente, versionado y comprobable; no inventar una biografía detallada de toda persona latente.

H: política de iniciativa por opciones viables: necesidad, metas, obligaciones, contexto accesible, recursos y relaciones. Proponer actividades con participantes, condiciones y tiempo; autoridad contextual y aceptación de participantes se verifican en Core/HOST. No dar por demostrado GOAP, behavior trees o utility AI en DF. Evaluar una política determinista sencilla de puntuación y fallback antes de IA generativa; desempate y semillas por propósito. Mantener actividades lógicas incluso fuera de escena y planificar por vencimiento, no por frame. Evitar doble agenda F04/HOST: transición y gate UD-C04 intactos.

## 7. Rendimiento: evidencia adicional y decisiones

D: [Performance plan](https://docs.dfhack.org/en/stable/docs/dev/performance-plan.html) describe costes de DFHack, incluida atribución por tick, perfiles VTune, acceso a tablas Lua, trabajo de cadenas y proxy userdata, y propuestas de acceso por lotes, datos contiguos e índices. No demuestra que esas optimizaciones estén ya implementadas ni que el motor propietario tenga el mismo perfil. [Core / performance monitoring](https://docs.dfhack.org/en/stable/docs/Core.html) documenta contadores de rendimiento. [g_src](https://docs.dfhack.org/en/stable/docs/dev/g_src-notes.html) distingue hilos de simulación y presentación y su coordinación; no prueba escalado multicore de simulación NPC.

I/H: conviene seguir la misma metodología: medir primero, modificar un cuello, comparar con el mismo fixture/semilla y permitir reversión independiente. Core ya usa vectores ordenados y lotes explícitos; no introducir ECS, hash maps, bases de datos ni hilos adicionales por analogía. Medir coste de inserción/desplazamiento, índices, proyecciones antes del ContextBuilder, memoria de episodios y aristas, picos de save/load y coste real de decisión. APIs de lectura por lote para evitar cruces repetidos HOST↔Core↔motor gráfico. Cachés reconstruibles y no autoritativas; conservar escritor único y ticks deterministas; las lecturas no consumen RNG ni alteran mundo.

No cambiar ni sustituir el baseline UD-03.01: añadir perfil social independiente de los fixtures históricos. Escalones 1k/10k/100k individuos y 1M latentes separados; variación de grado social, saturación de episodios y carga temporal por separado. Medir p50/p95/p99, RSS incremental/pico, bytes por individuo/arista/episodio, tamaño de guardado, tiempos de carga y catch-up de día/año simulado, además de tasas de trabajo pendiente. Comparar resultados/causas/huellas y no solo rendimiento. Aplicar presupuestos y gates C07 vigentes; no declarar que un millón latente equivale a un millón de mentes. ARM64 físico queda independiente.

## 8. Herramientas de observación: laboratorio DFHack opcional, no ejecutado

- [gui/gm-editor](https://docs.dfhack.org/en/53.17-r1/docs/tools/gui/gm-editor.html): inspección y edición; usar exclusivamente navegación de lectura en la campaña de control.
- [gui/unit-info-viewer](https://docs.dfhack.org/en/53.17-r1/docs/tools/gui/unit-info-viewer.html): información detallada de unidad; complementar con ficha estándar de personalidad/relaciones.
- [spectate](https://docs.dfhack.org/en/53.17-r1/docs/tools/spectate.html): observación de actividad; separar de captura estructurada.
- [exportlegends](https://docs.dfhack.org/en/53.17-r1/docs/tools/exportlegends.html): exportación histórica ampliada desde Legends; no sustituye el save ni garantiza recuerdos privados completos.
- [Lua API](https://docs.dfhack.org/en/stable/docs/dev/Lua%20API.html): lectura de estructuras, consulta de unidades e históricos, temporizadores/eventos. `getCitizens` devuelve ciudadanos/residentes vivos en mapa bajo filtros: no es censo mundial. Recuperar valores históricos por IDs cuando existan, distinguir ausencia de no disponible; no retener referencias a objetos del motor.
- [Plan de rendimiento](https://docs.dfhack.org/en/stable/docs/dev/performance-plan.html): metodología y atribución Lua/plugins. Deshabilitar herramientas que cambien simulación; comprobar explícitamente la configuración del juego de control.

Diseño del laboratorio opcional: instalar una pareja compatible de versiones Classic/DFHack (no es requisito para continuar UD-03.02); fijar versiones, plataforma, commit de estructuras, seed/configuración y copia de save; registrar estado de plugins/automatizaciones; crear partida pequeña. Capturar JSONL de valores primitivos en fronteras de tick acordadas, con timestamp simulado, unit ID, historical figure ID si existe, necesidad, estrés, actividad, relaciones relevantes y episodios. Los nombres de campos se validarán en la versión instalada. Guardar raw separado de análisis. No modificar el save original; si se necesita intervenir, duplicarlo y etiquetar tratamiento. La comparación observacional no demuestra causalidad: usar controles, repeticiones y cambios aislados. Medir impacto de muestreo. No confundir desaparecido del mapa con fallecido ni suponer correspondencia de todos los IDs. DF no ha demostrado aquí determinismo binario entre plataformas o repeticiones.

## 9. Matriz de comprobación futura (H)

| ID | Ensayo propuesto | Oráculo / fase |
|---|---|---|
| DF-A01 | Variar una necesidad y observar foco/actividad en control vs tratamiento | Capturar cambios y contexto; no concluir fórmula sin evidencia. Laboratorio opcional. |
| DF-A02 | Seguir recuerdos tras experiencia importante, paso del tiempo, save/restore y ausencia del mapa | Comparar IDs, registros presentes, campos anteriores/nuevos; ausencias explícitas. Laboratorio opcional. |
| DF-A03 | Registrar relación A→B/B→A antes/después de encuentros | Diferenciar vínculo formal, actitud y conocimiento, sin presumir simetría. Laboratorio opcional. |
| CORE-A01 | Ingreso procedural A/B invertido, reintento y rechazo tardío | Misma clave/atributos iniciales, sin reset/duplicados ni cambios al rechazar. .03 |
| CORE-A02 | Evento con dos testigos y un tercero ausente | Hecho único, episodios autorizados y diferentes, tercero no aprende automáticamente. .05 |
| CORE-A03 | Más episodios que la capacidad, causas antiguas y recuerdos fundamentales | Selección estable, causa preservada, no crecimiento no controlado. .05 |
| CORE-A04 | Reacción temporal y cambio duradero de personalidad | Expiración solo de la temporal, cambios anclados, persistencia exacta. .05 |
| CORE-A05 | Amistad, confianza, atracción y relación institucional divergentes | Dimensiones dirigidas e independientes; rechazo/consentimiento no deducidos. .05/.06 |
| CORE-A06 | Dos NPC cooperan sin jugador o LLM, luego eligen compañero por experiencia | Actividad legal, causa→recuerdo→vínculo→decisión; alternativa sin experiencia cambia resultado justificadamente. .06 |
| CORE-A07 | Competencia por recurso, cancelación y revocación | No doble asignación, no efectos parciales; replanificación causal. .04/.06 |
| CORE-A08 | Salida y regreso de NPC a escena, paso de año y save en otro proceso | Identidad, memoria significativa, vínculos, obligaciones y consecuencias confirmadas intactos; no regenerar. .07/.08 |
| CORE-A09 | Agregado→individuo, migración y bajas; población inicial 50 con 2 emitidos | Conservación explícita; origen histórico intacto; vivos distintos de IDs emitidos. .07 |
| CORE-A10 | Perfil social por tamaños y densidad, con eventos y saturación | Repetibilidad de trazas, métricas separadas, budgets UD-C07, sin degradar históricos. .07/.08 |
| CORE-A11 | Dos mundos con secretos distintos; consulta de relación/memoria y exportación | Proyecciones equivalentes cuando procede; Inspector reservado, no fuga por causa/ID/conteo; tests negativos. .05/.08 |

## 10. Prioridad, reparto y traspaso

No abrir otro frente de implementación durante UD-03.02. La investigación confirma el diseño de UD-02; no necesita cambios funcionales ahora. UD-03.03: admisión e identidad; .04: agenda y causalidad; .05: dar máxima prioridad a memoria jerárquica, psicología y perspectivas sociales; .06: decisión y actividad; .07: escala, perfiles y conservación; .08: integración, replay y regresiones. HOST UD-04: API por lotes, escritor único, IA opcional y herramientas de inspección. Star Trek F12/F13 y Nimroel: reglas y ejemplos de dominio, sin duplicar núcleo. ChatGPT prepara diseños y auditorías; Codex implementa y ejecuta tests cuando corresponda y sea autorizado; propietario valida jugabilidad y decisiones. Un eventual laboratorio DFHack en MSI es opcional, no requisito para cerrar investigación documental; autorización/instalación no realizada aquí.

**Propuesta nueva destacada:** Inspector social privilegiado, exportación de cronologías y grafo de causas en laboratorio, más una vista narrativa autorizada para jugadores. No confundir ambas. La posibilidad de investigar DF con estructuras y exportaciones demuestra la utilidad de diseñar observabilidad desde el inicio; la seguridad y trazabilidad de Core deben mantenerse. No exponer memoria privada o secretos de otros NPC por defecto.

## 11. Resumen para control maestro

INV-01.01 — DFHack: ampliación documental completada 30/11/2026. Revisados los tres enlaces, documentación oficial 53.17-r1 y ocho XML del repositorio público a revisión fija. Confirmados recuerdos de corto/largo plazo (8+8), recuerdos fundamentales con cambios de rasgos/valores, necesidades, perfiles históricos y relaciones diferenciadas. Propuestas para UD-03.05/.06 y .07: memoria por niveles con causas, psicología transitoria/duradera, relaciones dirigidas y actividad basada en experiencia; inspección privilegiada y benchmarks sociales independientes. No se ha ejecutado DF/Codex ni cambiado código o repositorios; wiki directa 429 y algoritmos propietarios no accesibles. Pruebas propuestas, no ejecutadas. No cambiar secuencia UD-03. Continuar INV-02.
