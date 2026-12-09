# INV-10 — Ampliación C: aficiones, intereses y comunidades sociales

**Orden de Control Maestro — 09/12/2026 · Investigación documental, no implementación**  
**Repositorio:** `robdor80/CoreRPG` · **PR:** #55 (mantener Draft)  
**Documentos de esta PR:** [informe original](../INV-10-personalidad-identidad-conducta.md) · [ampliación de cognición](01_Arquitectura_inteligencia_aprendizaje.md) · [fuentes y transferencia cognitiva](02_Transferencia_fuentes_y_validacion.md) · [índice](README.md).

**Etiquetas de evidencia:** **[D]** respaldado por publicación/documentación externa; **[I]** inferencia razonada, sin acceso a algoritmo interno; **[P]** propuesta propia para CoreRPG; **[H]** hipótesis pendiente de validar; **[X]** mecanismo descartado como opción base. La existencia de una función en un videojuego no acredita su arquitectura interna. No se han ejecutado ensayos ni se fijan parámetros normativos.

## 0. Resumen ejecutivo y aportación realmente nueva

**Dictamen [P]:** no crear un «motor de hobbies». Reutilizar el perfil de preferencias de UD-03.05, el conocimiento/memoria autorizados de INV-02, las prácticas sociales y la agenda única de INV-09/UD-03.04 y la decisión autónoma de INV-10. Añadir **solo** los elementos ausentes o insuficientemente tratados: **intereses temáticos reconocibles**, **intercambio semántico de recomendaciones**, **círculos de afinidad y membresía informal con ciclo de vida**, **organización autónoma de actividades recurrentes** y **misma participación del jugador**.

Una afición debe alterar oportunidades de charla, propuestas de encuentro, preferencias de tiempo libre, hechos adquiridos, invitaciones, prácticas, experiencias y relaciones; si solo aparece en la ficha, no se considera implementada. No todas las aficiones se representan físicamente; solo algunas son actividades jugables.

### Dependencias y prevención explícita de duplicaciones

| Origen previo | Ya disponible como investigación/diseño, no como función necesariamente implementada | Aporte específico de esta ampliación |
|---|---|---|
| [INV-09, sección 4: aficiones, preferencias, hábitos y ocio](../../INV-09_Estudios_Cientificos/06_Ampliacion_autonomia_social.md) | catálogo jerárquico; PreferenceEntry dispersa; exposición, interés, saturación, hábitos; charla semántica, reunión con aceptación, lugar/reserva, continuidad fuera de escena | no duplicar nada de eso: proponer clubes informales duraderos, recomendaciones y tres niveles de jugabilidad |
| [INV-09, observador pasivo y E01–E64](../../INV-09_Estudios_Cientificos/08_Arquitectura_observador_validacion.md) | conversación/actividad independiente de cámara, conocimiento parcial, causalidad, pruebas sociales | añadir escenarios de «club nacido solo» y «jugador invitado sin trigger especial» dentro de X1–X4 ya existentes |
| [INV-02 — cognición](../../INV-02_Stanford_Google/INV-02_Diseno_implementable_Cognicion_CoreRPG_v1.md) | creencias/rumores con procedencia, memoria episódica y semántica, privacidad y recuperación | recuerdos concretos de recomendaciones y experiencias compartidas, no otra tabla de memoria |
| [INV-10 original](../INV-10-personalidad-identidad-conducta.md) | identidad, rasgos, vínculo, actuación social, expediente | evolución de aficiones y participación simétrica de NPC y jugador |
| [INV-10 cognitivo](01_Arquitectura_inteligencia_aprendizaje.md) | inteligencia ≠ conocimientos ≠ habilidades ≠ experiencia, metas, práctica acreditada, CBR y planificación | «me gusta el piano» ≠ «sé tocar el piano»: la afición puede activar el aprendizaje, jamás conceder competencia |
| [INV-11.01 — tiempo eficiente](../../INV-11_Escalabilidad/INV-11.01/01_Informe_simulacion_temporal.md) | eventos/vencimientos e integración temporal diferida | reuniones usando agenda existente, sin crear reloj nuevo |
| [Control Maestro — mapa UD](../../../control/ud-roadmap-id-transfer.md) | incrementos .05/.06/.07/.08 y responsabilidades | transferencia candidata sin alterar hoja de ruta ni contratos |

**Criterio principal [P]:** «Interés» = *quiero/valoro acercarme a X*; «gusto» = *me agrada X*; «familiaridad» = *he tenido contacto con X*; «conocimiento» = *sé algo de X con fuente*; «habilidad» = *puedo hacer X con cierto dominio*; «experiencia» = *me ocurrió o practiqué X*; «hábito» = *lo repito bajo señales habituales*; «vínculo» = *cómo valoro a B*. Son diferentes y deben continuar en los subsistemas donde ya corresponden.

## 1. Fuentes contrastadas y límites de inferencia

| ID | Fuente primaria/académica (enlace) | Resultado utilizable y límite |
|---|---|---|
| H01 | [EA — The Sims 4 Get Together, descripción oficial](https://www.ea.com/games/the-sims/the-sims-4/buy/addon/the-sims-4-get-together) | [D] clubes con intereses, actividades, reglas y lugares; [I] no se conoce de esa fuente el mecanismo interno de formación espontánea NPC–NPC. |
| H02 | [EA — Customize Your Club, explicación oficial](https://www.ea.com/able/news/get-together-clubs) | [D] reunión con miembros siguiendo reglas y realizando actividades; guía de producto, no whitepaper de IA. |
| H03 | [EA — actualización del 17/03/2026](https://www.ea.com/games/the-sims/the-sims-4/news/update-3-17-2026) | [D] preferencias y cooldowns corrigen actividades autónomas repetitivas; una actividad de club puede alterar conducta; detalles internos del selector no publicados. |
| H04 | [EA — actualización del 22/09/2026](https://www.ea.com/games/the-sims/the-sims-4/news/update-9-22-2026) | [D] compatibilidad/relación influye en iniciativa social, no acceso universal automático a amigos. |
| H05 | [McPherson, Smith-Lovin y Cook (2001), Birds of a Feather](https://doi.org/10.1146/annurev.soc.27.1.415) | [D] homofilia: similitud y oportunidades institucionales moldean redes de relación; [I] no existe una fórmula universal para convertir similitud musical en amistad. |
| H06 | [Hidi y Renninger (2006), The Four-Phase Model of Interest Development](https://works.swarthmore.edu/fac-education/12/) | [D] interés situacional activado/mantenido y personal emergente/desarrollado; [P] inspiración de estados, sin importar umbrales psicológicos clínicos. |
| H07 | [Ryan y Deci (2000), Self-Determination Theory, descripción editorial de la investigación](https://selfdeterminationtheory.org/theory/) | [D] motivación y necesidades de competencia, autonomía y relación; [P] ponderarlas como contexto, no inducir gusto por obligación social. |
| H08 | [Social selection and peer influence in an online social network (PNAS 2011)](https://pmc.ncbi.nlm.nih.gov/articles/PMC3252911/) | [D] selección de amistades e influencia posterior se entrelazan; el estudio es de red social y no transfiere porcentajes a tripulaciones de ficción. |
| H09 | [Toward understanding the functions of peer influence (2021)](https://pmc.ncbi.nlm.nih.gov/articles/PMC8630732/) | [D] similitudes facilitan actividades y conversación, pero otras obligaciones importan; [P] interés en común abre una oportunidad, no garantiza afinidad. |
| H10 | [Adult friendship and wellbeing, revisión sistemática (2023)](https://pmc.ncbi.nlm.nih.gov/articles/PMC9902704/) | [D] amistad adulta y bienestar están asociados; evidencia de actividades concretas es limitada, no afirmar causalidad universal. |
| H11 | [Clark y Brennan, Grounding in Communication; contraste contemporáneo sobre el concepto](https://www.annualreviews.org/content/journals/10.1146/annurev-linguistics-041824-032410) | [D] conversación requiere información supuestamente compartida y reparación de malentendidos; [P] usar confirmaciones semánticas y memoria por interlocutor. |
| H12 | [Memory and Common Ground Processes in Language Use](https://onlinelibrary.wiley.com/doi/full/10.1111/tops.12224) | [D] interlocutores ajustan expresión a lo conocido en común; no asumir conocimiento real idéntico. |
| H13 | [Comme il Faut, UCSC](https://escholarship.org/uc/item/6x5933cw) | [D] intercambios sociales contextuales y reglas; [P] tematizarlos sin replicar sistema completo. |
| H14 | [Versu, Evans y Short](https://doi.org/10.1109/TCIAIG.2013.2287297) | [D] prácticas sociales y decisiones de participantes; no garantiza escala masiva. |
| H15 | [Generative Agents, Park et al. (2023)](https://arxiv.org/abs/2304.03442) | [D] recuerdo/plan/reflexión, ejemplo de reunión emergente experimental; LLM necesario en el prototipo, no en CoreRPG. |
| H16 | [INV-09 — ampliación de autonomía social](../../INV-09_Estudios_Cientificos/06_Ampliacion_autonomia_social.md) | [D] documentación propia sobre aficiones, conversación, agenda y ocio; no afirmar código ya implementado. |

**Nivel de contrastación:** se han contrastado fichas oficiales y resúmenes/publicaciones accesibles; no revisión sistemática de todos los artículos ni acceso a código propietario. **Advertencia:** *Get Together* demuestra clubes **jugables** configurables, pero no demuestra que todos se funden y disuelvan autónomamente. Eso es una **propuesta para CoreRPG**, no una característica atribuida a The Sims.

## 2. Modelo de intereses y catálogos: extensión mínima [P]

No crear `HobbyEngine` ni un segundo perfil. Reutilizar la `PreferenceEntry` dispersa de INV-09 y un **catálogo declarativo versionado** del Content Pack, con:
- `InterestDefinition`: identificador estable, nombre localizable, ruta jerárquica de categoría/subcategoría, etiquetas semánticas opcionales, ámbitos relacionados (p. ej., `música/clásica/piano`), prerequisitos de contenido, prácticas disponibles y visibilidad.
- `ActivityDefinition` ya prevista: escuchar, interpretar, cocinar, jugar, observar, comentar, enseñar, entrenar, debatir, asistir. Vincular actividades a uno o más intereses; distinguir escuchar música de ejecutar un instrumento.
- `TopicDefinition` y `ActDefinition` **existentes en el diseño INV-09**: compartir gusto, preguntar experiencia, recomendar objeto cultural, agradecer, discrepar, proponer participación, reanudar asunto, enseñar algo; no ampliar indiscriminadamente el repertorio básico.
- Para cada individuo, registrar **únicamente entradas relevantes**: interés actual, gusto/aversión, novedad/saturación, familiaridad, último contacto, causa de cambio y versión de definición. Conocimientos, capacidad, episodios y relaciones permanecen en sus propios dominios.
- Grados funcionales de interés: **desconocido/no explorado**, **curiosidad**, **ocasional**, **habitual**, **profundo/pasión**, **latente** y **aversión** como interpretación de valores/configuración del pack, **no ocho flags distintos obligatorios**. «Desconocido» no equivale a «no me gusta».
- Múltiples intereses independientes, incluso en conflicto con obligaciones, aversión a un género y pasión por otro. Una persona puede amar el ajedrez y ser principiante; otra sobresalir profesionalmente al piano y no disfrutar tocándolo en su tiempo libre.

### Generación procedural coherente [P]
1. Partir de perfil individual y antecedentes documentados (exposiciones, formación, amistades, cultura y disponibilidad). El pack **sugiere accesibilidad, no asigna gustos deterministas por origen biológico o social**.
2. Elegir un conjunto disperso de temas según distribución configurable; preservar semilla, versión, procedencia y estado inicial. No equiparar inteligencia con intereses «cultos».
3. Distinguir conocimiento aprendido y predisposición a explorar. Evitar que todo miembro de un departamento científico ame la astronomía o todo vulcano tenga idéntica comida favorita.
4. Si el personaje se crea con biografía previa, los antecedentes deben ser causalmente compatibles; no afirmar sesiones vividas que no existieron en la historia sintetizada o acreditada del pack.
5. Conservar diversidad entre compañeros: aficiones raras, intereses comunes, gente sin afición principal, gustos cambiantes, individuos socialmente reservados o con ocio solitario.
6. Regla de contención: catálogo pequeño inicial, sin crear miles de tags personales ni duplicar «estilo expresivo» como hobby.

### Evolución sin arbitrariedad [P/H]
**Estímulo → curiosidad → prueba/observación → valoración → nueva preferencia o indiferencia → práctica sostenida → interés duradero / descanso / abandono → posible recuperación.**  
Un evento confirmado de escucha, partida, película o clase aporta exposición real. El disfrute depende de la valoración personal, experiencia y estado, no simplemente de «éxito». Mentoría y ejemplo ajeno ofrecen una **oportunidad de probar**, jamás copia automática de gustos. La aversión puede moderarse, pero una recomendación no altera por sí sola el gusto. Memoria episódica conserva encuentros significativos; la curva de interés propuesta por INV-09 puede reutilizarse, con parámetros pendientes de calibración. Periodos largos sin eventos no provocan experiencia fingida; el interés puede quedar latente y retornar por recuerdo, objeto o invitación.

### Compatibilidad de intereses [P]
Coincidencia directa (música clásica); afinidad parcial (piano vs canto); complementariedad (pianista + cantante); tensión (deporte competitivo vs ocio tranquilo) y ninguno en común. La similitud basada en etiquetas **solo genera candidatos**: la persona puede no conocer los gustos de la otra y compartir el tema no garantiza tener tiempo, querer reunirse o llevarse bien. Un interés minoritario no debe penalizar automáticamente relaciones. Aficiones incompatibles pueden convivir en el mismo individuo o grupo.

## 3. Conversaciones, recomendaciones y aprendizaje informal [P]

**Reutilizar exactamente sesiones, turnos, aceptación, grounding, proyecciones y registro de INV-09**, sin segundo diálogo autoritativo.

**Secuencia de contenido:**
1. **Oportunidad real:** participante disponible, canal y privacidad apropiados, tema accesible y conocido por quien lo propone. Saludo y conversación son acciones distintas.
2. **Descubrimiento:** A pregunta «¿te gusta la música?»; B responde con una preferencia pública/autorizada. A no puede deducir automáticamente que B sabe interpretar partituras. El hecho comunicado se registra con emisor, destinatario y contexto.
3. **Tema contextual:** afinidad, novedad, conocimiento del emisor, interés de B, relación, trabajo pendiente, cansancio, saturación temática y restricciones de privacidad. Alternar monólogo, preguntas, opiniones y desacuerdos; si no hay información compartible, posibilidad legítima de terminar.
4. **Recomendación:** `Recommend(ContentRef, Reason?, Audience)` es un acto semántico validado: emisor conoce el contenido al menos por fuente, destinatario puede no conocerlo; el contenido **debe existir en el catálogo o referencia autorizada**. Recomendar no concede al destinatario un visionado/lectura/escucha ficticios.
5. **Seguimiento:** B puede guardar intención de ver, posponer, rechazar o compartir recomendación con procedencia. Cuando una actividad real produce `Consumed(ContentRef)` o equivalente, aparecen opiniones basadas en experiencia y A puede retomarla *si conoce legítimamente el consumo*. No telepatía: A puede preguntar, recibir contestación o observar participación pública.
6. **Intercambio de conocimiento:** describir receta, enseñar regla o explicar melodía transmite proposiciones con alcance y fiabilidad; habilidad de cocinar/piano/ajedrez **solo** mejora con formación/práctica acreditada. Malentendidos activan aclaraciones; desacuerdo no equivale a enemistad.
7. **Compartir recursos:** ofrecer libro, película accesible, receta o instrumento se considera propuesta de cesión/consulta y exige propiedad, acceso, permiso y transacción válida. No inventar objetos ni distribuir por conversación.
8. **Memoria recuperable:** episodio «A recomendó película X a B; B dijo que quizá la vería», con fecha, interlocutor, fuente y estado; no guardar literalmente todas las frases ni afirmar que B la vio al cumplir plazo.

**Variedad sin LLM:** plantillas de actos semánticos y slots conocidos (tema, preferencia, recomendación, postura, experiencia, pregunta de seguimiento, desacuerdo, invitación, recuerdo), combinados con registro/estilo de personalidad y penalización de repetición reciente; retorno a temas pendientes por ID. En HOST hay voz, expresiones, timing y texto. LLM local/remoto es complemento de **formulación**, no origen de recuerdos, hechos, preferencias o acciones. Si cambia un significado o genera una afirmación no validable, se descarta y se utiliza plantilla segura.

## 4. Grupos y comunidades: tres figuras, una sola agenda [P]

| Figura | Duración | Persistencia | Mecanismo y responsabilidad |
|---|---|---|---|
| **Grupo de actividad puntual** (p. ej., tres personas que se sientan a comentar un libro) | minutos/horas | sesión temporal si hay efectos pendientes | **reutilizar Conversation/ActivitySession** de INV-09; no crear organización |
| **Círculo de afinidad** (compañeros que juegan a menudo al ajedrez) | días/meses | pequeña referencia a miembros, asunto y reuniones si son significativas | membresía **informal**; liderazgo opcional, sin burocracia obligatoria |
| **Club/asociación con reglas** (club de ajedrez de la nave, coro, equipo deportivo) | semanas/años | identidad lógica, fundación, criterios, responsables, calendario y disolución | configurar como **tipo simple** de organización de UD-03.06 I3, no `CommunityEngine` separado |

### Ciclo de vida candidato
`sin_grupo` → `interacciones_repetidas` → `propuesta_de_grupo` → `aceptación` → `activo` ↔ `inactivo` → `reorganizado` o `disuelto`.  
Un club puede nacer sin historia previa si un personaje propone fundarlo y otros aceptan. La propuesta requiere conocimiento de otros posibles miembros, oportunidad, motivación y disponibilidad. Si nadie acepta, puede quedar como intención frustrada sin crear organización ficticia.

**Membresía y admisión:** invitar, solicitar entrada, aceptar/rechazar, periodo de prueba si lo exige el club, salir y expulsar solo según reglas conocidas y permisos; cada actor conserva voluntad. Listado no es amistad recíproca. Un miembro puede seguir perteneciendo pese a no asistir, o reunirse con conocidos sin membresía formal. El grupo no concede automáticamente información privada de todos sus participantes.

**Responsables y decisiones:** coordinador por aceptación/elección según pack; propone fecha y reserva sala, no controla estados mentales ni sustituye autoridad oficial. Puede ceder liderazgo, convocar y cancelar; en un círculo informal, cualquier integrante puede iniciar sesión. Conflictos: horarios, interpretaciones de reglas, gastos, desacuerdos, cambios de interés, celos o rivalidad; resolver por procesos autorizados, no imponer afinidad perfecta. Distinguir reputación del grupo frente a reputación individual.

**Organización mínima de eventos:** objetivo de actividad → fecha/ventana probable → lista acotada de personas conocidas/miembros → invitaciones independientes → aceptación/alternativas → reserva (espacio/recurso) → confirmación → actividad → efectos verificados → próximo vencimiento o cancelación. El evento no se considera realizado por el mero «gathering» en UI. Si no alcanza el mínimo de participantes, puede convertirse en actividad individual, reprogramarse o cancelarse. Si cambia el turno de guardia o hay emergencia, revalidar compromisos sin perder efectos ya confirmados.

**Persistencia histórica:** guardar fundadores si conocidos, quién participó en qué actividad importante y último encuentro; no mantener cada conversación trivial como nodo. Una comunidad puede reactivarse tras meses de inactividad. Disolución explícita por decisión, pérdida prolongada de interés o ausencia de miembros elegibles; no desaparición instantánea por distancia a cámara.

### Diagrama conceptual
~~~mermaid
flowchart TD
 P["Perfil de preferencias de UD-03.05"] --> O["Oportunidad social local"]
 K["Conocimiento parcial de otros"] --> O
 O --> G{"¿Conversar, invitar o actuar solo?"}
 G -->|"Conversar"| C["Sesión semántica existente INV-09"]
 G -->|"Invitar"| I["Propuesta a participantes elegibles"]
 G -->|"Solo"| S["Actividad recreativa individual"]
 C --> E["Episodios de interacción y afinidad contextual"]
 E --> I
 I --> A{"¿Aceptación bilateral + horarios/recursos?"}
 A -->|"No"| N["Rechazo, aplazamiento o alternativa"]
 A -->|"Sí"| R["Compromiso y reserva de UD-03.04"]
 R --> T["Actividad autorizada, con o sin jugador"]
 T --> L["Experiencia, aprendizaje y relaciones"]
 L --> F{"¿Desean repetir/organizarse?"}
 F -->|"No"| S
 F -->|"Sí"| Q["Círculo informal o club ligero de .06 I3"]
 Q --> I
 T --> H["HOST presenta; contenido del pack"]
~~~

## 5. Actividades, autonomía y disponibilidad [P]

**Decisión, no decorado**: la afición aporta motivos y alternativas a Utility AI/BDI ligero ya propuestos; tras filtrar trabajo, descanso, seguridad, recursos, acceso, compromisos, movilidad y riesgo, el NPC escoge actividad individual o propuesta a otro. El peso de «interés» aumenta preferencia, pero no garantiza ejecución si hay obligación urgente, fatiga, privacidad deseada o rechazo del invitado.

**Ejemplos de formatos reutilizables:** practicar individualmente, encuentro de charla, sesión docente, comida, partida, ensayo/concierto, torneo con participantes y rondas, lectura compartida, excursión con desplazamiento lógico, celebración y entrenamiento. **Cada formato** puede disponer de roles, materiales, lugares, coste y condiciones; no programar una función distinta por «club de lectores de novelas históricas» o «club de ajedrez».
- **Recurrente**: una reserva futura por club/actividad y una política de repetición, no un hilo que consume CPU cada minuto. Periodos de inactividad se registran por vencimiento.
- **Participación parcial**: un NPC llega tarde, oye una parte, abandona por guardia o propone otra fecha. La persona que no estuvo no recuerda lo ocurrido.
- **Ocupación espacial**: reutilizar lugares/recursos de INV-09 y agenda UD-03.04. HOST puede representar tres NPC charlando en mesa, aunque Core no contenga coordenadas UE5 ni animación.
- **Contenido cultural**: un libro, película, composición o receta puede ser entrada identificable en pack; distinguir propiedad, disponibilidad, conocimiento y posibilidad de consumirlo. No generar biblioteca infinita ni usar recursos con derechos sin licencia.
- **Reputación**: reconocimiento por eventos comprobados (concierto interpretado, clases impartidas, torneo ganado), observado o reportado de forma legítima; no un atributo «fama» por afición nominal.

## 6. El jugador es un participante, no un disparador especial [P]

**Regla de simetría:** el jugador es entidad con los mismos tipos de intereses, prácticas, compromisos, aceptación, formación y relaciones; puede iniciar o recibir propuestas. La interfaz selecciona acciones solicitadas y proyecta información que el jugador puede conocer, no genera contactos artificiales para entretenerlo.

Caminos jugables:
1. **Conversación:** el jugador se incorpora a una sesión accesible; participantes reaccionan según relación, privacidad, actividad y disponibilidad. No se fuerza a todos a hablar ni se le transfiere toda la conversación anterior.
2. **Descubrir afición propia:** puede expresar preferencia y practicar. La actividad realmente ejecutada cambia conocimiento/experiencia, no «elegir me encanta el piano» directamente la habilidad.
3. **Invitación:** NPC conoce interés del jugador solo por declaración, observación o testimonio con procedencia, y propone algo compatible. El jugador acepta/rechaza/pospone; negativas respetadas y pueden recordarse apropiadamente.
4. **Club:** unirse, fundarlo, proponer calendario, invitar, abandonar, ceder coordinación y resolver conflictos. No dar al capitán acceso ilimitado a clubes privados por su rango.
5. **Enseñar/aprender:** el protagonista puede enseñar piano o artes marciales si hay habilidad, tiempo, consentimiento, material, lugar y reglas del pack. El alumno adquiere progreso por práctica o enseñanza acreditada, no porque el protagonista sea maestro de forma nominal.
6. **Recomendación/seguimiento:** B recomienda película/libro/receta; el jugador debe consumirlo/jugarlo/leerlo mediante una acción o haberlo conocido legítimamente. La conversación posterior responde a un historial real. Si no la ve, B puede preguntar, pero no afirmar «te encantó».
7. **Reputación social:** terceros se enteran de una actuación por observación o comunicaciones autorizadas. Admiración no equivale a intimidad, atracción, obediencia ni amistad garantizadas.

**Tres capas jugables obligatoriamente separadas**:

| Nivel | Autoridad de Core | Presentación HOST | Ejemplos iniciales |
|---|---|---|---|
| **N1 — conversacional** | interés, conocimiento, recomendación, memoria, vínculos y compromiso | charla/lectura de expediente/objeto cultural | cine y series, literatura, historia terrestre, viajes, astronomía |
| **N2 — actividad simulada** | elección, reserva, participantes, progreso, resultado abstracto autorizado | conversación animada, ensayo, clase, reunión, comida, holocubierta según recursos | música instrumental, gastronomía terrestre, deporte, fotografía, arte |
| **N3 — minijuego/actividad realmente jugable** | input legal, reglas específicas de pack, resultado y progreso acreditado | interacción directa del jugador y NPC, animación/UMG/3D | **ajedrez tradicional** prioritario del juego; otras actividades solo por autorización posterior |

**Una afición puede ofrecer N1, N2 y N3 a la vez**, sin multiplicar identidades ni duplicar recompensa: conversar sobre ajedrez (N1), dos NPC juegan fuera de escena con resultado lógico (N2), jugador disputa partida real con tablero y reglas (N3). El minijuego no entrega amistad, título ni habilidad por sí solo si no existe resultado lógico confirmado. Los resultados abstractos de una partida fuera de escena pueden ser más simples que un motor completo de ajedrez, pero no declararse equivalentes jugada a jugada. Si ambos modos confluyen en un torneo, la política del pack debe fijar efectos/rating acreditables y continuidad sin contradicciones.

## 7. Star Trek Legends: catálogo inicial controlado por pack [P]

**Prioridades indicativas, no contenido universal de CoreRPG:**
- **Ajedrez tradicional (N1/N2/N3):** interés por ajedrez, experiencia de partidas, nivel de juego y actitud competitiva diferenciados; tablero clásico y reglas de ajedrez convencional realmente jugable. **No priorizar ajedrez tridimensional.**
- **Música, instrumentos y composición (N1/N2 inicialmente):** escuchar clásica, tocar piano, componer, coleccionar partituras; el protagonista tiene dominio del piano por lore y puede enseñar, acompañar o interpretar. Escuchar ≠ saber tocar; habilidad verificada y disponibilidad condicionan concierto.
- **Gastronomía terrestre (N1/N2):** platos, recetas, preferencias culinarias, ingredientes, cocina y comida social. Un NPC puede recomendar tortilla española o pasta sin saber cocinar; comer, conocer receta y preparar correctamente son hechos distintos. Prioridad narrativa por temas reconocibles para usuario; no especializar la base en gastronomía vulcana.
- **Cine y series (N1):** recomendación con ID, disponibilidad, visionado acreditado y comentario posterior. No hay necesidad inicial de reproducir películas reales o contenido protegido.
- **Literatura, historia terrestre, astronomía y viajes/culturas (N1):** conocimiento/acervo, conversación, clases informales y eventos culturales. Oficio científico no presupone pasión astronómica.
- **Artes marciales (N1/N2):** técnicas y práctica segura, enseñanza por protagonista, parejas voluntarias, recursos y límites institucionales.
- **Deportes, fotografía, pintura/arte, videojuegos y holocubierta (N1/N2; N3 solo si se aprueba):** actividades y temas específicos por siglo, definidos en el pack, no hardcode en CoreRPG.
- **Aficiones de siglos XXIII–XXV:** ampliar catálogo cuando exista contenido narrativo y medios jugables; no inventar tecnologías ni crear cientos de tipos vacíos.

**Ejemplo de cuatro personajes, todos diferentes:**
A, amante de música clásica, conoce compositores pero no toca; B, pianista excelente, prefiere improvisación y no tiene ganas de dar conciertos; C, aspirante con poco conocimiento pero gran motivación aprende con el protagonista; D prefiere leer solo y rechaza amablemente ensayo. Pueden coincidir en una tertulia sin falsificar conocimiento ni homogeneizar gustos.

## 8. Siete historias emergentes, con eventos observables [P/H]

**E1 — Reuniones musicales sin jugador:** A y B conversan en comedor con tema conocido → aceptan reunirse otro día → reservan sala y notifican a C → C acepta, D declina → al celebrarse crean experiencia compartida, una nueva afición emergente para C y compromiso futuro si hay interés. No existe «quest del jugador» que lo active.

**E2 — Protagonista pianista:** C observa actuación autorizada del jugador → registra «sabe tocar» con confianza acorde a evidencia → semanas después, al organizar concierto y comprobar agenda, envía invitación → jugador puede aceptar o rechazar → recuerdo de actuación y reputación, no omnisciencia ni relación garantizada.

**E3 — Club de ajedrez tradicional:** dos tripulantes hacen partidas N2 durante descanso → uno propone repetir y otro acepta → surge círculo informal → invitan a un tercero → si acuerdan reglas/sede crean club ligero → el jugador puede pedir acceso y jugar partida N3. Victoria/derrota se confirma por reglas del juego o resultado abstracto compatible, no doble crédito.

**E4 — Recomendación de película:** A menciona película X realmente conocida → jugador acepta anotarla → hasta visionado/consumo no posee opinión de primera mano → tras evento de visionado A pregunta cómo le pareció y puede disentir respetuosamente. Si el jugador nunca la ve, no se inventa una conversación retrospectiva.

**E5 — Gastronomía terrestre:** B recuerda que A disfruta cierto plato por experiencia previa, comparten receta con procedencia → comprueban ingredientes y reserva de cocina/comedor → invitan a C → si participan, registran preparación/consumo; un fallo culinario cambia opinión pero no crea odio automático.

**E6 — Aprendizaje de artes marciales:** un NPC observa técnica practicada con seguridad → solicita entrenamiento al protagonista → disponibilidad, aptitud y permiso condicionan aceptación → la habilidad sube solo por sesiones verificadas; motivación/afición puede evolucionar independientemente.

**E7 — Amistad musical independiente del jugador:** E y F coinciden en interés y disponibilidad, uno invita, ambos aceptan → reuniones significativas y apoyo recíproco alteran relación con causas → un desacuerdo puede introducir rivalidad sin exigir ruptura; siguen relacionándose sin cámara.

**Fallos naturales que deben admitirse:** nadie acepta la reunión, el grupo se queda inactivo, se confunde una recomendación, un integrante no sabe el contenido, la sala está ocupada, el NPC cambia de turno, alguien no quiere ampliar su círculo, el jugador rechaza tres veces y se reduce insistencia. La vida autónoma creíble incluye **no hacer** cosas.

## 9. Arquitectura y rendimiento [P/H]

**Datos y ownership sugeridos (nombres lógicos, NO API ni tipos C++ aprobados):**
- **Content Pack:** `InterestDefinition` y etiquetas, `ActivityDefinition`, `TopicDefinition`, `ContentRef` culturales, reglas de acceso, lugares/recursos y nivel de presentación disponible. Se reutilizan definiciones ya propuestas en INV-09.
- **UD-03.05 I1:** entradas dispersas de interés/preferencia/aversión, familiaridad, saciedad, causas y cambios.
- **UD-03.05 I2:** conocimiento factual, recomendaciones comunicadas, episodios de participación, testimonios y recuerdos con procedencia.
- **UD-03.05 I3:** afinidades dirigidas, respeto/confianza, memorias de experiencia conjunta con consentimiento y visibilidad.
- **UD-03.06 I2/I6:** oportunidad→invitación→aceptación→actividad; práctica y aprendizaje informal; iniciativa autónoma dentro de horarios.
- **UD-03.06 I3:** círculo/club con membresía y roles **ligeros** que usa mecanismos de organización existentes, sin motor paralelo.
- **UD-03.04:** un solo scheduler para eventos, reservas y cancelaciones; mismo Core autoritativo.
- **UD-03.07:** índices derivados, coalescencia autorizada, persistencia, reconstrucción y activación cognitiva selectiva.
- **HOST:** UI de conversaciones, invitaciones, calendario y miembros; representación, minijuego y animación, no autoritativos.
- **Jugador:** entidad normal de Core; decisiones de usuario entran como acciones validadas, no modificación directa por widgets.

**Descubrimiento eficiente de afinidades:** índice invertido disperso `InterestId → NPC elegibles por ámbito/canal`; **la indexación no confiere conocimiento al NPC**. El motor sólo entrega candidatos que el personaje podría conocer/encontrar/invitar legítimamente. Filtrar lugar, disponibilidad, contacto, permiso, reputación conocida y saturación de invitaciones, después valorar interés. Un NPC no debe recorrer 30k perfiles, ni el juego comparar continuamente todos los pares. Usar vecinos conocidos, eventos de encuentro y grupos próximos, con top-K por evento y paginación; índices caches reconstruibles no son verdad autoritativa.

**Costes cualitativos:** entrada de preferencia dispersa: bajo; grupos pequeños: bajo/medio; calendarios e invitaciones: bajo/medio según concurrencia; conversaciones semánticas: medio por actividad y contenidos; visualización 3D/minijuego: puede ser mucho más caro y pertenece a HOST; búsqueda exhaustiva de similitudes O(N²): descartada. Las cifras de memoria/CPU no se pueden afirmar hasta mediciones.

**Persistencia y determinismo:** guardar IDs estables, origen/versiones, miembros si existe club, episodios esenciales, aceptación/rechazo, actividades realizadas, resultado, obligaciones, reservas y próxima activación. Orden canónico, seeds controladas, revalidación e idempotencia. Descarga visual y LOD no pueden disolver grupo ni hacer ganar partidas invisibles por render. L3 población distante conserva relaciones/aficiones y compromisos relevantes; si se aplica avance simplificado de ocio ha de existir causalidad acordada, no fabular historias concretas sin soporte.

**Antispam y realismo:** cooldown de recomendaciones, invitaciones y temas; evitar mismos interlocutores sin causa, clubes clonados y calendarios universales. No inhibir compromisos obligatorios por cooldown. Clubes pueden no prosperar y el silencio/soledad son comportamientos válidos.

## 10. Criterios de selección: valor frente a complejidad

| Aportación | Valor jugable | Coste relativo | Clasificación | Razonamiento |
|---|---|---|---|---|
| Catálogo jerárquico y preferencias dispersas (INV-09) | alto | bajo | **Prioritaria** | muchas conductas con pocos datos |
| Distinguir interés, conocimiento, habilidad y experiencia | muy alto | bajo | **Prioritaria** | evita expertos universales y progresión ficticia |
| Evolución motivada por experiencias confirmadas | alto | bajo/medio | **Prioritaria** | recuerdos y trayectoria personal |
| Conversación semántica con recomendaciones y seguimiento | muy alto | medio | **Prioritaria** | interacción jugador–NPC y NPC–NPC sin LLM |
| Actividad conjunta con invitación independiente y agenda única | muy alto | medio | **Prioritaria** | vida cotidiana autónoma |
| Círculo informal persistente y clubes ligeros opcionales | alto | medio | **Recomendable** | comunidades sin burocracia permanente |
| Entrada/salida, liderazgo, inactividad y disolución de clubes | alto | medio | **Recomendable** | evita clubes estáticos o eternos |
| Ajedrez tradicional N3 en Star Trek Legends | alto para ese juego | alto en HOST/minijuego | **Prioritario del pack/juego** | decisión explícita del propietario, no requisito universal Core |
| Gastronomía terrestre, cine, música y cultura (N1/N2) | alto en ese juego | bajo/medio | **Recomendable de pack** | gran variedad sin 3D obligatorio |
| Mentores, práctica y reputación por hechos | alto | medio | **Recomendable** | reutiliza UD-03.06 y expedientes |
| Algoritmo global de «clubes óptimos» para 30k NPC | incierto | muy alto | **Descartado** | N² y sociabilidad artificial |
| LLM para expresión contextual | opcional | variable | **Opcional** | enriquecer voz sin autoridad ni dependencia |
| Sistemas de liderazgo/economía completos para cada tertulia | bajo | alto | **Descartado** | desproporcionado |
| 3D jugable para toda afición del catálogo | bajo/variable | muy alto | **Diferido** | costes de assets y minijuegos enormes |

**Recomendación incremental conceptual (sin nuevas fases):** primero un par NPC–NPC comparte interés, propone actividad, registra experiencia y lo recuerda; segundo un círculo informal y reencuentro fuera de escena; tercero participación jugador y un minijuego concreto del pack (ajedrez) cuando el HOST esté preparado. Evitar torneos, clubes masivos, elecciones complejas o centenares de aficiones antes de validar esa vertical.

## 11. Transferencia candidata, sin cambios de contratos ni roadmap

| Destino existente | Aporte concreto y acotado |
|---|---|
| **UD-03.05 I1** | intereses/preferencias y niveles de curiosidad, gusto, pasión, aversión, hábitos; diferenciar origen y cambio |
| **UD-03.05 I2** | conocimientos de contenidos, recuerdos, recomendaciones, escucha/visionado/práctica confirmados, procedencia e incertidumbre |
| **UD-03.05 I3** | afinidad contextual, encuentro compartido, relaciones dirigidas, confianza/reputación por evidencias y no por similitud automática |
| **UD-03.06 I2** | actividades recreativas, conversaciones semánticas, invitaciones, aprendizaje informal, ocio individual y colectivo |
| **UD-03.06 I3** | clubes y asociaciones ligeras reutilizando organizaciones existentes; círculos informales sin obligatoriedad organizativa |
| **UD-03.06 I6** | iniciativa personal, propuesta de evento, elección de compañeros conocidos, ventanas, repetición y abandono |
| **UD-03.07** | interés disperso, índices por temática/localidad, gestión event-driven, LOD persistente y determinismo |
| **UD-03.08** | observador pasivo, formación/reunión sin jugador, recomendaciones, memoria parcial y escalabilidad |
| **HOST** | diálogo, calendario de invitaciones, clubes, actividad/animaciones y minijuego; información autorizada |
| **Star Trek Legends (pack/juego)** | catálogo cultural S. XXIII–XXV; ajedrez tradicional N3, gastronomía terrestre, protagonista pianista y maestro marcial |

**No se solicita UD adicional, contrato nuevo ni cambio en PR #53.** La frontera de Core/pack/HOST se conserva; peculiaridades de Star Trek no entran en el motor genérico.

## 12. Validación mínima futura: ampliar X1–X4, no crear experimentos nuevos

**Todo lo siguiente permanece NO EJECUTADO y sujeto a Control Maestro.** Reutilizar [X1–X4 de la primera ampliación](02_Transferencia_fuentes_y_validacion.md) y E01–E64 de INV-09; no añadir más protocolos.

| Experimento existente | Nuevas variables / escenario hobby | Evidencia y criterio de aceptación por establecer |
|---|---|---|
| **X1 — diferenciación de perfiles** | mismas habilidades, gustos distintos; mismo gusto, habilidades distintas; misma motivación pero escaso tiempo; interés nuevo tras invitación | comprobar selecciones variadas, aprendizajes **solo** por práctica, persistencia causal y comportamiento explicable; 0 equivalencias falsas `interés=habilidad` |
| **X2 — observador pasivo/social** | tres NPC descubren gusto común, proponen reunión, club opcional, cancelación, abandono, retoman sin presencia/cámara; jugador invitado bajo mismas reglas | trazas de oferta, aceptación independiente, agenda/recursos, actividad, vínculo y club; 0 reuniones disparadas por cámara; 0 pertenencia forzada |
| **X3 — memoria, enseñanza y carga** | recomendación de película no vista/vista, receta explicada vs cocinada, práctica de piano/ajedrez, mentoría, salida de club, guardar/reanudar | 0 visionados inventados, 0 aprendizaje por simple conversación, 0 créditos dobles, privacidad de gustos; replay canónico con mismos inputs |
| **X4 — escala y persistencia** | 1k/10k/30k entidades con intereses dispersos, índices locales, 0/varios clubes activos, intervalos y cambios de disponibilidad | medir CPU/p95/p99, memoria y coste por evento, tamaño de índices y cola, auditoría de eventos, sin comparación global N² ni divergencia por LOD |

**Aceptación técnica no negociable:** no omitir/duplicar acciones autoritativas; conocimiento compartido solo por mecanismos válidos; no se puede invitar a personas desconocidas por índice omnisciente, duplicar reservas, adjudicar habilidad por afición o inferir consentimiento por coincidencia temática. **Calidad social:** diversidad de propuestas, ratio de invitaciones apropiadas, clubes vivos/inactivos, temas repetidos, aceptación y abandono, amistades emergentes; métricas/umbrales de calidad y coste **a preregistrar**, nunca resultados fingidos ni cuotas universales.

## 13. Decisiones y límites que quedan para Control Maestro

1. **Aprobar o rechazar** reutilización de preferencias, prácticas sociales, agenda y relaciones existentes sin subsistema «hobby» autónomo.
2. **Priorizar** catálogo disperso, conversación y recomendaciones con memoria, actividad conjunta e invitación legítima.
3. **Escoger alcance** de círculo informal vs club ligero, sin asumir que todos los grupos requieren organización formal.
4. **Confirmar** que el ajedrez tradicional es N3 **solo del juego Star Trek Legends**; el momento de implementación física depende de HOST y decisión del propietario.
5. **Confirmar** la preferencia del catálogo de gastronomía terrestre y las oportunidades de piano/artes marciales del protagonista sin exigir actividades 3D adicionales.
6. **Ordenar auditoría** de semántica de participación del jugador (misma autoridad, distinto control de entrada) y consentimiento/socialización.
7. **Ratificar** extensión limitada de X1–X4, contrastada con E01–E64; ningún nuevo protocolo o implementación sin orden.
8. **Aplazar** fórmulas, coeficientes psicológicos, tamaños máximos, pesos de afinidad y benchmarks hasta validar juego real.
9. **Mantener intactos** original y ampliaciones anteriores de INV-10, los contratos, control maestro, PR #53, certificaciones y códigos.

### Limitaciones de esta investigación
- Los modelos sociológicos y educativos son **referencias conceptuales**, no pruebas de que una parametrización concreta produzca amistades creíbles en un videojuego.
- La documentación comercial de *The Sims 4* acredita reglas y clubes jugables, no creación espontánea de comunidades con memoria a largo plazo ni algoritmo interno concreto.
- INV-09 ya contiene buena parte de la investigación sobre hobby; este documento está centrado en **grupos persistentes, recomendaciones y jugador**, no afirma originalidad donde no la hay.
- No se ha medido rendimiento, configurado el MSI, compilado código, generado assets, diseñado UI final, implementado ajedrez ni realizado experimentos. Ninguna transferencia a UD queda autorizada por este informe.

**Conclusión:** un NPC que disfruta leer, escuchar música o jugar al ajedrez resulta convincente cuando toma decisiones, comparte intereses, hace propuestas, recuerda experiencias, forma vínculos y continúa su vida aunque nadie lo observe. Esto se puede conseguir con una **extensión pequeña de los sistemas ya previstos**, no con un nuevo motor gigante.
