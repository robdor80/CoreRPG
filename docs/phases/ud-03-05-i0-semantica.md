# UD-03.05 I0 · Qué debe persistir de un individuo

**Propuesta para G0.** Base CoreRPG `d5afc00b08b017586fb808176ed8645231e941fe`. Prevalecen [UD-02, en particular C01–C08 y §§10–11](https://github.com/robdor80/Videojuego_StarTrek/blob/757f83c49018951a625502f2a60c9494a5385257/proyecto/docs/architecture/host/UD_02_CONTRATOS_UNIVERSO_DINAMICO_v1_2026-11-29.md) y el [plan I0](ud-03-05-i0-plan-and-viability.md). El modelo define qué diferencias tienen que poder conservar las representaciones candidatas. Los registros son lógicos. Cada capacidad necesita su propia aceptación antes de llegar al motor.

## 1. Identidad, profundidad y continuidad

La identidad es `(CampaignId, EntityId)`. El mundo ya es dueño de la entidad. La campaña fija el conjunto de capacidades, sus dependencias y políticas por versión. La entidad elegible puede tener un perfil explícito que selecciona dimensiones, unidades, escalas, reglas de cambio y acceso. Un perfil pequeño puede carecer de intereses o creencias. Otro puede combinar aptitudes, preferencias y experiencia social desigual. Una entidad sin perfil sigue siendo un destino válido para observaciones o valoraciones si lo permite el dominio. Que sea destino nunca habilita cambios psicológicos propios.

| Eje | Qué lo determina | Ejemplo que exige separarlo |
|---|---|---|
| Existencia lógica | Emisión previa, origen y ciclo de vida | Una reserva S0 aún sin individualizar carece de historia personal. Un individuo S1 emitido conserva la suya aun sin visitas. Estar registrado tampoco prueba que siga vivo. |
| Profundidad psicológica | Perfil y capacidades ratificadas | Dos residentes igualmente cercanos pueden tener distinta riqueza de intereses y episodios. La ausencia de una capacidad no programa trabajo periódico. |
| Frecuencia de evaluación | Próxima fecha o invalidación pertinente por subsistema | Un cambio afectivo con vencimiento exige atención aunque el resto del perfil permanezca estable. |
| Relevancia contextual | Conocimiento legítimo, compromiso, audiencia, propósito y reglas | Un colaborador remoto puede ser decisivo para una entrega. Un transeúnte visible puede ignorarla. |
| Actividad efectiva | Operación o avance realmente confirmado | Estar disponible, recibir una petición, aceptar y cumplir son transiciones distintas. Solo el progreso acreditado sustenta experiencia de ejecución. |
| Representación gráfica | S3 y recursos de HOST | Retirar una representación deja intactos agenda, identidad, memoria y vínculos. La cámara no es entrada causal. |

C07 permite granularidad lógica S1/S2 según política explícita. Para política, fidelidad, estado, semillas y entradas idénticas se exige la misma traza al cambiar cámara, particiones de trabajo o proceso. Si varían las entradas, por ejemplo porque el jugador abandona físicamente el lugar, la audiencia puede cambiar. Entre fidelidades distintas se preservan identidades, cantidades, compromisos, causas y efectos observables confirmados. Cualquier aproximación estadística corresponde a agregados declarados. Ni distancia ni inactividad convierten una persona emitida en reserva.

## 2. Modelo A–G independiente del almacenamiento

### A. Identidad relativamente estable · I1

El perfil distingue temperamento y rasgos, valores que ponderan fines, principios que orientan límites personales, preferencias duraderas y estilo individual. Una fortaleza o debilidad se interpreta frente a una tarea concreta. No hay un diagnóstico ni una conducta inevitable. Big Five es un ejemplo de perfil dimensional. HEXACO es una alternativa opcional con ejes distintos. Adoptar simultáneamente escalas equivalentes obligaría a mantener dos interpretaciones de la misma disposición.

Cada dimensión identifica al dueño, definición y versión, valor de origen y procedencia. Si evoluciona, se conserva la modificación adquirida, su vigencia, regla, fecha y causa. El valor efectivo se deriva de esa base y de cambios aplicables. Cuando el origen ya está en la admisión se referencia o se valida allí. Una etiqueta calculada, por ejemplo «prudente», no se guarda por segunda vez como hecho editable. Estilo expresivo privado y manifestación observada por un tercero pueden divergir.

Para origen procedural se reutilizan [`ProceduralKey`, `RecipeRef`, manifiestos y `SeedPolicy::derive_v1`](../../include/corerpg/procedural.hpp) de .03. Generación externa por clave lógica, versión y propósito separado, tablas enteras deterministas, orden estable y presupuesto de intentos. El pack puede introducir variedad y restricciones de coherencia sin imponer rasgos por origen, cultura, sexo, profesión o especie. Los antecedentes autorales o sintéticos admitidos llevan procedencia propia. Un antecedente de formación no acredita sesiones ejecutadas en la campaña. Repetir una admisión idéntica conserva ID y estado adquirido. Una receta incompatible necesita resolución explícita. Al invertir lotes independientes se comparan claves y atributos de origen, pues C02 permite que cambien los IDs numéricos entre órdenes.

### B. Aptitudes cognitivas · I1

Las cinco dimensiones de [INV-10 A, §§1–2](../investigacion/INV-10_Cognicion/01_Arquitectura_inteligencia_aprendizaje.md) son candidatas configurables. Estos contrastes ayudan a decidir en fases posteriores si cada una aporta algo medible.

| Aptitud | Diferencia que podría producir al mantener constantes los demás datos | Límite |
|---|---|---|
| Razonamiento | Relacionar indicios y discriminar explicaciones | Requiere premisas accesibles. |
| Atención | Detectar una discrepancia dentro del canal permitido | Jamás amplía la audiencia ni descubre un secreto sin observación. |
| Memoria operativa | Mantener varias premisas durante una tarea | La memoria episódica y su retención tienen reglas propias. |
| Flexibilidad | Revisar una estrategia al aparecer contraevidencia | Solo hay alternativas dentro del dominio y las opciones autorizadas. |
| Aprendizaje | Incorporar una enseñanza o aprovechar práctica acreditada | Ningún progreso por esperar, consultar, reintentar o recibir dos copias. |

No se suman en un cociente intelectual. El **conocimiento** responde qué proposición o procedimiento se ha aprendido, con fuente y vigencia. La **habilidad práctica** mide dominio de ejecución por tarea. La **experiencia** acredita participación, exposición y desenlace, incluidos fallos. La **competencia profesional** evalúa el desempeño pertinente en contexto. La acreditación institucional, el puesto, la disponibilidad y el permiso tienen requisitos independientes. Una persona fatigada puede rendir peor conservando habilidad y saber. La práctica y el expediente profesional pertenecen a .06 I2/I3.

### C. Motivación y preferencias · I1

Un interés se vincula a un tema o actividad del catálogo. La preferencia por cierto contexto social puede formar parte del perfil. Las valoraciones dirigidas a una persona concreta pertenecen a I3. Se guardan únicamente diferencias pertinentes, con procedencia y fecha cuando cambian. Distinguir curiosidad situacional, interés duradero, gusto o aversión, familiaridad, afición sostenida, hábito ante cierta señal y saciedad temporal permite que alguien disfrute de una actividad y hoy prefiera otra. La preferencia social incluye la posibilidad de privacidad o soledad. Lo inexplorado no equivale a desagrado.

Una motivación expresa el valor de un resultado. Un objetivo activo de C05 debe poder identificar dueño, objetivo, prioridad, estado, origen, vigencia y referencias aplicables. Solo requiere registro si existe. Adoptar un objetivo no ocupa por sí mismo una plaza, concede autoridad ni crea una tarea. C06 gobierna la futura actividad y sus reservas.

Ejemplo de control para I1–I3 y .06. A recomienda una obra a B. B puede conocer el título, interesarse y recordar quién la recomendó. Sigue sin haberla escuchado, interpretado ni aceptado una invitación. Una escucha efectiva puede cambiar el gusto. La ejecución acreditada puede mejorar la habilidad. A solo sabe que B la escuchó si lo aprende por un canal válido. El catálogo, los requisitos y las políticas de exposición corresponden al pack.

### D. Estado dinámico · I1 e I4

Separar impulso emocional, ánimo, estrés acumulado, fatiga, necesidades, motivación contextual y limitaciones funcionales. Cada magnitud tiene un único dueño. Por ejemplo, si I4 modula la atención por fatiga, consume la aptitud de I1 y el estado funcional acreditado. La capacidad efectiva calculable queda como derivación. Si una variable usa un ancla temporal de .04, el dominio debe referirse a esa evolución sin mantener otro valor vivo en paralelo.

Una política temporal declara valor y tick de referencia, escala, regla de evolución, residuos necesarios, saturación y fronteras. Se cierra el tramo anterior antes de cambiar de tasa. Una lectura calcula el resultado sin reanclar, reforzar ni consumir RNG. Un umbral con consecuencias se procesa en su primer tick aplicable mediante la agenda común. Si falta equivalencia demostrable con los pasos discretos, conservar los pasos y la continuación acotada. La recuperación funcional y los cambios físicos duraderos requieren revisión de INV-14 en I4.

Un efecto afectivo puede agrupar contribuciones por dueño, regla y objetivo conocido, conservando causas y expiraciones cuando importen. Si dos contribuciones saturan un valor, restar la primera del total ya saturado al caducar puede dar un resultado falso. Hace falta reevaluar las contribuciones vigentes o demostrar que el resumen retiene información suficiente. Al caducar el efecto, el episodio que lo explica puede seguir siendo relevante.

### E. Experiencia, memoria y conocimiento · I2

| Concepto | Qué identifica o afirma | Condición de actualización |
|---|---|---|
| Acontecimiento real | Resultado, participantes, tick, causas y procedencia confirmados en Core | Una afirmación puede haberse emitido realmente aunque su contenido sea falso. |
| Observación autorizada | Receptor, canal, condiciones en origen y parte perceptible | La proximidad no acredita visión, audición, reconocimiento ni comprensión. Se revalida el acceso en la entrega. |
| Episodio personal | Dueño, `EpisodeId`, ticks observado y aprendido, participantes permitidos, percepción o relato, fuente, tipo, relevancia, confianza, estado y procedencia | Un mismo evento admite perspectivas distintas. Referencia al evento únicamente cuando está autorizada. |
| Recuerdo | Contenido que el dueño aún puede recuperar del episodio, con precisión y vigencia | Puede perder detalle o quedar obsoleto. No se refresca al consultar el mundo. |
| Interpretación | Significado atribuido a lo percibido según contexto, objetivos y expectativas | La misma evidencia puede sugerir intenciones distintas. |
| Valoración subjetiva | Importancia y respuesta afectiva o relacional de ese individuo | Cada consecuencia necesita una regla y un efecto acreditados. |
| Creencia | Proposición tipada por sujeto conocido, predicado, valor, ámbito y periodo, con postura y confianza | Admite dudas, errores, oposición y revisión sin modificar el hecho. |
| Rumor o testimonio | Quién dijo qué, cuándo, a quién y por qué canal, con procedencia conocida o incierta | Escuchar un informe no otorga percepción directa de lo narrado. |
| Hipótesis | Explicación tentativa y evidencias que podrían sostenerla o refutarla | La corroboración exige evidencia legítima. I2 no ejecuta experimentos. |
| Evidencia | Soporte a favor o en contra, fuente inmediata, raíz de procedencia, intervalo y fiabilidad contextual | Una rectificación conserva qué soporte se retiró y cuáles siguen vigentes. |
| Conocimiento acreditado | Hecho aprendido o formación verificada dentro de un alcance, fuente y fecha | Una autorización actual y un recuerdo legítimo anterior pueden diferir. |

**Dos comprobaciones independientes.** Primero se impide aplicar dos veces la misma entrega causal a un receptor, incluso tras restaurar. Después se comprueba si el soporte de una proposición aporta una raíz independiente. A comunica algo a B, B a C y C a A. Son actos distintos y puede ser legítimo recordar cada transmisión, pero la última no corrobora la primera. Si C también presenció el hecho, su percepción puede aportar evidencia independiente según la regla. Una raíz desconocida conserva esa incertidumbre. No exponer la identidad de una fuente secreta mediante el resultado de la comprobación.

**Revisión y retención.** Ante evidencia contradictoria se conservan los soportes relevantes y se revisa el estado de la creencia. Una retractación solo afecta a los destinatarios que la reciben legítimamente. No se deshacen efectos confirmados por una simple reinterpretación. La corrección que afecte al mundo requiere su propia operación causal. La búsqueda acotada puede ordenar los episodios autorizados por pertinencia, fecha y clave estable. La ausencia en una página o entre los primeros resultados nunca prueba inexistencia. Si un uso refuerza el recuerdo, ese uso requiere confirmación explícita.

Una compactación exacta debe reproducir consultas y transiciones exigidas. Una consolidación semántica puede perder detalle **solo** mediante política explícita, con prueba de lo que conserva. Candidatos agrupables comparten dueño, contexto, modo de adquisición, permisos compatibles y ventana. Deben seguir resolviéndose fechas relevantes, fuentes, contradicciones, rechazos, compromisos, causas de cambios y referencias de deduplicación. Nunca ampliar acceso al combinar. El olvido puede reducir accesibilidad sin borrar el hecho objetivo. Si la única salida rompe una referencia obligatoria, conservar el prefijo confirmado y rechazar la mutación o mantener la entrega pendiente según su frontera. History v1 no es un archivo de desbordamiento para estado tipado.

### F. Relaciones interpersonales · I3

Reutilizar [la relación estructural](../adr/0003-generic-population-relations.md) para el hecho correspondiente. Una valoración se identifica por dueño, destino, dimensión y contexto. Retiene valor, tick, causa o resumen resoluble, versión de política y condiciones de acceso. Solo se materializan diferencias significativas. El valor inicial implícito por regla puede servir a un cálculo interno tras comprobar elegibilidad. Consultarlo nunca crea una arista ni revela que alguien exista.

Familiaridad mide contacto o reconocimiento. Confianza expresa expectativa de cumplimiento en un ámbito. Respeto valora cualidades percibidas. Amistad subjetiva expresa cercanía, afecto expresa vínculo emocional y atracción expresa interés dirigido según el perfil. Rivalidad implica competición y conflicto registra una tensión que puede coexistir con respeto. La percepción de A sobre lo que B siente es una creencia de A. La privacidad de B permanece intacta. La reputación depende de audiencia, tema y testimonios recibidos. Evitar dimensiones redundantes si el pack no necesita distinguirlas.

A puede confiar en B para una tarea y desconfiar en otra. B puede apreciar a A y rechazar su petición. La reciprocidad exige su propio fundamento. Parentesco, convivencia, autoridad, permiso, delegación, compromiso y consentimiento se comprueban por separado. Una negativa, el silencio o la expiración de una oferta jamás equivalen a aceptación. Si un acuerdo exige varias voluntades, se validan y publican juntas. El cambio de una valoración privada no rescinde un contrato ni altera automáticamente el vínculo inverso.

### G. Evolución y causalidad · I1–I4

| Clase de cambio | Ejemplo | Continuidad mínima |
|---|---|---|
| Temporal | Tensión hasta un vencimiento | Contribución, intervalo, causa y regla. |
| Acumulativo | Familiaridad tras encuentros distintos | Aportes deduplicados o resumen exacto con residuos y topes. |
| Persistente | Nueva preferencia adquirida | Origen preservado, valor adquirido, fecha y causa. |
| Reversible | Reconsideración ante una rectificación | Evidencia previa, corrección y transición explícita. |
| De larga duración | Cambio gradual de una disposición | Antecedentes significativos, revisión acotada, valor previo y nuevo, regla y versión. |

Las categorías se superponen. Una emoción temporal debe sobrevivir a un guardado intermedio. Un cambio persistente puede revertirse con otra causa. La evolución lenta se contrasta con una política de origen fijo. Si se habilita, exige hito o experiencias acreditadas, límites por periodo y por dimensión, y una regla que impida que repetir una entrada banal reescriba el perfil. Ni leer, ni restaurar, ni presentar otra vez un incidente constituyen experiencias nuevas.

Para reproducir el resultado, conservar el orden causal de .04 y fijar orden de aplicación de contribuciones y desempate por claves canónicas dentro de cada efecto. El redondeo y la saturación no son asociativos en general. Usar enteros o punto fijo de escala declarada, cociente y resto definidos también para negativos, intermediarios comprobados y rechazo de desbordamiento antes de cualquier saturación permitida. Ninguna decisión depende de dirección de memoria, reloj de pared, orden de hash, hilos o tamaño del lote de transporte.

## 3. Proyección y casos de aceptación pendientes

[Knowledge](../../include/corerpg/knowledge.hpp) conserva hechos estructurales recordados. `KnownFact::present == false` expresa ausencia conocida. La falta de registro expresa desconocimiento. [Visibility](../../include/corerpg/visibility.hpp) distingue recuerdo de concesión temporal vigente al proyectar. Ninguno declara fecha de adquisición, canal histórico ni confianza. I2 necesitará procedencia para sus episodios y proposiciones, sin reinterpretar esos seis `FactKind` ni almacenar un segundo valor actual del mismo hecho. Un dato legado sin fecha sigue sin fecha.

El acceso futuro requiere observador autenticado, propósito autorizado, vigencia y cierre de referencias. La autoobservación también obedece a reglas. Un tercero podría conocer «declinó la invitación» e ignorar la razón. Un superior solo accede a las evaluaciones permitidas. La proyección debe poder ocultar incluso la existencia de una persona referida. Para la vía pública de C08, lo oculto, inexistente o no concedido comparte respuesta `NOT_AVAILABLE`. El cero conocido, la ausencia conocida y el dato desactualizado se distinguen solo cuando es legítimo mostrarlos.

Limitar el trabajo antes de enumerar, usar índices por ámbito autorizado y paginar sobre resultados visibles. Ni el desempate ni el cursor público deben depender de la posición entre secretos. Ligarlos a generación de sesión y proyección visible. La revisión global, los motivos internos y los conteos de candidatos ocultos quedan reservados. El [ContextBuilder actual](../../include/corerpg/context_builder.hpp) solo selecciona datos de una `ObserverView` ya construida. Su presupuesto no limita la construcción previa. Conservar esa dirección de acceso al ampliar la proyección. [Inspector](../adr/0006-privileged-read-only-inspector.md) sigue reservado a diagnóstico. Una consulta carece de efectos sobre RNG, tiempo, atención, recuerdo y estado.

Los siguientes casos son **oráculos propuestos** para las puertas del plan, sin resultados atribuidos a I0.

| Caso | Perturbación adversa | Resultado exigible |
|---|---|---|
| P01–P06 | Readmitir tras cambio adquirido, invertir orden de lotes independientes y repetir una causa después de restaurar | Mismo origen por clave, conservación de lo adquirido y una sola consecuencia. Rechazo tardío conserva mundo, IDs, RNG y tiempo. |
| P07–P12, UDA06 | A presencia ayuda de B, C recibe solo un relato y D nada. Reenviar, contradecir y retractar por canal autorizado | Un hecho, episodios elegibles por dueño, D sigue ignorándolo. La misma raíz no multiplica respaldo. |
| P10–P12 | Saturar memoria con novedades triviales mientras un episodio sostiene un cambio vigente | Permanecen la causa y la protección frente a repetición, o falla limpiamente la nueva operación. Vencer el afecto conserva la causa. |
| P13–P18, UDA06 | A incrementa su confianza profesional en B, B rehúsa una petición y se restaura en otro proceso | Dirección, contexto y negativa preservados. Ningún permiso implícito ni cambio inverso forzoso. |
| P11/P16/P22, UDA07 | Dos mundos con la misma vista y distinto volumen u orden de aristas privadas. Concesión vencida, páginas pequeñas y buffer reutilizado | Mismos datos públicos, errores, metadatos visibles y comportamiento de tokens. Examinar también latencia diferencial, sin prometer tiempo constante. Retirar vistas antiguas sin suponer revocadas las copias ya entregadas. |
| P19–P24 | Cambiar de tasa fuera de escena, cargar antes del primer cruce y variar la partición | Mismo cruce y estado bajo el mismo modelo. Se conserva la habilidad base y solo varía la capacidad afectada. |

## 4. Transferencia documental y discrepancias

Criterios seleccionados del [control maestro](../control/ud-id-control-maestro.md) y del [mapa de transferencia](../control/ud-roadmap-id-transfer.md) aplicables al modelo. Los ensayos originales conservan su estado histórico.

| Fuente interna y fichas | Aplicación en .05 | Límite y prueba futura |
|---|---|---|
| [INV-01](../investigacion/INV-01_Dwarf_Fortress/README.md) DF-03–05, CORE-A02–05/11 | I1 perfil, I2 memoria causal, I3 valoraciones dirigidas | P03/P10/P13/P16. El laboratorio Python archivado comunicó 12/12. No se reejecutó ni acredita el motor C++. |
| [INV-02](../investigacion/INV-02_Stanford_Google/INV-02_Diseno_implementable_Cognicion_CoreRPG_v1.md) COG02–08/18 | I1–I3 valoración individual, recuperación pura, procedencia y privacidad | P07–P16. Diferir reflexión avanzada y calibración. Descartar texto libre como verdad. |
| [INV-03](../investigacion/INV-03_RimWorld/01_Informe_tecnico_RimWorld.md) RW03/07/09/10 | I1/I2 separar impulso, saciedad, recuerdo y vencimiento, I4 integrar tramos | P04/P10/P20. RW06 conserva compromisos en .04 y ejecución en .06. |
| [INV-04](../investigacion/INV-04_Shadows_of_Doubt/README.md) SHD-06/13–17/21–29/35–37 | I1 origen y evolución, I2 canal y raíz, I3 identificación parcial y opinión contextual | P01/P08/P09/P14/P16. No inferir identidad por coincidencia ni ejecutar diálogos. |
| [INV-06](../investigacion/INV-06_Crusader_Kings_III/05_Fichas_transferencia.md) CK01–05/16–17 | I1 conflicto de valores, I2 procedencia, I3 opinión bajo demanda | P04/P10/P17. Coste y equivalencia antes de optimizar. Instituciones .06, genealogía .07. |
| [INV-07](../investigacion/INV-07_Caves_of_Qud/03_Fichas_CQ01_CQ24.md) CQ01/07–08/11–12/17–18/24 | I1 origen sin estereotipos, I2 relatos discrepantes, I4 capacidad funcional | P01/P09/P19. Historia sintética .07, anatomía detallada diferida. |
| [INV-08](../investigacion/INV-08_Kenshi/03_Fichas_KE01_KE26.md) KE04–09/13–16/23–24 | I1 aptitud, I2 experiencia, I4 función independiente de habilidad | P02/P07/P20. Crédito de práctica y recuperación de actividades en .06. |
| [INV-09](../investigacion/INV-09_Estudios_Cientificos/README.md) SC01–18/20/25–26/31/33–35/37/39–40/42/44–45/47–55/57–58/63 | I1 motivación y afecto, I2 creencias, I3 aceptación independiente, I4 señales funcionales | P02/P10/P15/P22. Revisión narrativa, E01–E64 pendientes. Interacción .06, observador pasivo .08. |
| [INV-10](../investigacion/INV-10_Cognicion/README.md) original y ampliaciones A–C, #55 | I1 cinco aptitudes e intereses, I2 evidencia, I3 afinidad según información disponible | P02/P09/P15/P17. X1–X4 pendientes. Comparar cambiando una variable a la vez. Aficiones activas, clubes y carrera en .06. |

**Conciliaciones propuestas para revisión**

1. El [original INV-10, §§3 y 5](../investigacion/INV-10-personalidad-identidad-conducta.md) usa `NPCId` y L0–L3. C02 y C07 prevalecen. Se conserva `EntityId`, se usa S0–S3 y se separan los seis ejes de §1. La [ampliación B](../investigacion/INV-10_Cognicion/02_Transferencia_fuentes_y_validacion.md) resuelve la identificación documental de Extreme AI sin validar su rendimiento ni introducir una dependencia.
2. El [diseño INV-01/02, §6](../proposals/inv-01-02-dwarf-fortress-implementation-design.md) y los encargos históricos de INV-02 distribuyen las funciones de otra manera. Rigen I1 perfil, I2 memoria, I3 relaciones e I4 función del plan aprobado. Las listas paralelas desaconsejadas en ese diseño pueden servir como control experimental A si se valida conjuntamente su correspondencia, cardinalidad, orden y referencias. El ensayo no autoriza su uso en producción.
3. Algunas filas antiguas del mapa indican «pendiente» para INV-09. La conciliación del 08/12 y el dictamen INV-10 del 09/12 ratifican selección documental. Se conservan las reservas de evidencia. INV-14/14.01 sigue planificada y exige revisión antes de I4.
4. [ADR-0004](../adr/0004-observer-knowledge-projections.md) y [ADR-0007](../adr/0007-authorized-context-builder-ai.md) describen las fronteras de 4.9 y 4.12. C01/C05 asignan a Core el estado individual y al pack su semántica. Conservar el borrado en cascada de conocimiento estructural al revocar existencia. Distinguirlo de retirar una concesión temporal y de conservar una experiencia legítima con referencias privadas inaccesibles. El episodio jamás puede reconstruir el permiso revocado.
5. **Decisión que debe ratificar G0.** UD-02 §10 exige para .05 que la memoria influya en una decisión. D10 reserva la ejecución autónoma para .06. Proponemos para el cierre de .05 un selector puro de prueba entre dos alternativas elegibles, alimentado por la proyección del dueño. En dos campañas equivalentes salvo un recuerdo autorizado, comprobar elección diferente atribuible a ese recuerdo y continuidad tras carga. Una causa oculta a ambos no debe alterar la selección. Validar también la representación de objetivo activo, prioridad y estado de C05 sin introducir planificador. La interacción efectiva entre dos NPC, su negativa y el conflicto de recursos siguen en UDA08 de .06. Si se exige ejecución autónoma en .05, elevar la discrepancia a Dirección antes de ampliar alcance.

## 5. Qué se puede comparar en I0

El [contrato común del laboratorio](../../benchmarks/dynamic-universe/psych-i0/lab.hpp) selecciona un subconjunto deliberadamente pequeño. Por residente hay presencia explícita de perfil. El perfil habilitado tiene cinco rasgos, cinco aptitudes y seis valores dinámicos, con ocho intereses por clave y peso. La arista mide una dimensión de confianza, un contexto por destino, tick y causa. El episodio lleva fuente, tick, causa, tipo, valoración y confianza. El dueño se obtiene de la fila. Los ticks y las causas son valores sintéticos. Comparar filas no acredita que el instante sea coherente con el reloj de campaña ni que un evento de .04 respalde la causa. Ambas alternativas deben recuperar esos mismos datos, incluidas las ausencias y referencias a residentes sin perfil.

Interpretación sintética para el ensayo de almacenamiento de episodios directos de un solo tipo de canal. Una percepción inmediata por causa y dueño permite usar la pareja como identidad del episodio, hacer coincidir los ticks observado y aprendido y limitar los participantes al dueño y la fuente. Modalidad directa, estado inicial recordado, relevancia uniforme y acceso privado son condiciones fijas de este ensayo. No se exporta un enlace público al evento. Estas restricciones no cubren la generalidad de C05. El coste adicional de múltiples participantes, entrega diferida, políticas de acceso, soportes contradictorios, dimensiones sociales simultáneas, evolución de origen y recibos verificables deberá medirse en sus puertas. La equivalencia de datos del laboratorio por sí sola no demuestra equivalencia de autoridad, guardabilidad integrada ni comportamiento.
