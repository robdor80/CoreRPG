# INV-10 — Ampliación cognitiva (A): inteligencia, razonamiento, aprendizaje y arquitectura

**Encargo de Control Maestro: 09/12/2026. Estado: propuesta documental, NO implementada.**  
**Informe original íntegro:** [INV-10-personalidad-identidad-conducta.md](../INV-10-personalidad-identidad-conducta.md).  
**Fuentes, transferencia y pruebas:** [02_Transferencia_fuentes_y_validacion.md](02_Transferencia_fuentes_y_validacion.md).

## 0. Resumen ejecutivo y método

**Conclusión técnica [P]:** no construir un «cerebro artificial universal», sino un **ciclo cognitivo verificable y limitado** que conecte: información parcial → problemas y oportunidades → objetivos/compromisos → alternativas contextualizadas → acción autorizada → resultado → aprendizaje de hechos, habilidades y estrategias. Composición recomendada: **BDI ligero + Utility AI + procedimientos jerárquicos acotados + casos de experiencia + reglas causales específicas del pack**. Reservar búsqueda GOAP pequeña para problemas que requieran recombinar acciones y no tengan procedimiento válido. La representación audiovisual queda en HOST; ningún LLM es necesario para la autonomía.

**Qué se añade frente a INV-10 v1:** aptitudes diferenciadas, conocimiento y creencia con evidencia, incertidumbre y autolimitación, diagnóstico causal, competencia profesional, metas jerárquicas, aprendizaje de estrategias y cooperación operativa. **Qué no se duplica:** identidad, emociones, vínculos y sociabilidad de INV-09, INV-02 y del informe inicial; temporalidad de INV-11.01; documentos de INV-01/03/04/05/06/08.

**Convenciones:** [D] dato directamente documentado; [I] inferencia sustentada, no constatación de código interno; [H] hipótesis falsable; [P] diseño propio; [X] mecanismo descartado como base. No se asignan umbrales, tasas, bytes, tiempos ni resultados no medidos. «Inteligencia» es una abstracción de diseño de juego, no un diagnóstico de personas ni una puntuación psicométrica clínica.

### Antecedentes CoreRPG respetados
- [INV-02 — diseño cognitivo ya existente](../INV-02_Stanford_Google/INV-02_Diseno_implementable_Cognicion_CoreRPG_v1.md): percepción, memoria, creencias, episodios, consolidación, objetivos, privacidad y cuatro niveles de simulación. Esta ampliación propone diferencias cognitivas y razonamiento sobre ese diseño, no nuevas tablas autoritativas alternativas.
- [INV-09 — arquitectura observador pasivo](../INV-09_Estudios_Cientificos/08_Arquitectura_observador_validacion.md) y [autonomía social](../INV-09_Estudios_Cientificos/06_Ampliacion_autonomia_social.md): 64 fichas/64 protocolos pendientes. Evitar duplicarlos.
- [INV-01/DFHack](../INV-01_Dwarf_Fortress/INV-01_Dwarf_Fortress_Informe_Ampliado_2026-11-30.md): aptitud/skill/psicología y vínculos; [INV-08 Kenshi](../INV-08_Kenshi/04_Arquitectura_y_validacion.md): crédito por práctica efectiva.
- [INV-11.01](../INV-11_Escalabilidad/INV-11.01/01_Informe_simulacion_temporal.md): agenda única, avance temporal diferido y equivalencia; [mapa maestro UD](../../control/ud-roadmap-id-transfer.md): distribución de incrementos. Se leen como **restricciones vigentes o antecedentes**, nunca se reescriben.
- [Contrato UD-03.04 I0/I1](../../phases/ud-03-04-i0-architecture-and-i1-contract.md) y PR #53: dependencia y trabajo externo protegido; esta investigación no valida ni altera ese contrato ni su implementación.

## 1. Ontología mínima: once conceptos distintos

| Concepto | Qué representa | Persistencia | Ejemplo | No confundir con |
|---|---|---|---|---|
| **Inteligencia/capacidades cognitivas** | Potencial operacional para inferir, discriminar y reorganizar información en un contexto | relativamente estable; maduración lenta si se autoriza | detectar correlación entre dos alarmas | saber ingeniería |
| **Personalidad** | Tendencias de valoración y comportamiento | estable con cambios lentos | prudencia, curiosidad, responsabilidad | acierto diagnóstico |
| **Conocimiento** | Proposiciones/procedimientos adquiridos con dominio y condiciones | duradero, revisable, puede quedar obsoleto | ley de enfriamiento, protocolo de evacuación | haberlo aplicado |
| **Habilidad** | Ejecución competente, velocidad y precisión práctica por tarea/dominio | adquirida, entrenable y con eventual deterioro | soldar conducciones | conocer la teoría |
| **Experiencia** | Exposición concreta acreditada a situaciones, éxitos, fallos y práctica | historial selectivo; resumen consolidado | diez reparaciones de este modelo | inteligencia general |
| **Memoria** | Registro y recuperación de percepciones, episodios, aprendizajes y hechos | selectiva + procedencia | qué ocurrió en el incidente 42 | verdad universal |
| **Emociones** | Evaluación afectiva breve que modifica atención/valoración | temporal | miedo durante incendio | personalidad cobarde |
| **Motivaciones** | Valor de resultados perseguidos: deber, pertenencia, curiosidad, bienestar | persistencia variable | querer ser ingeniero jefe | permiso de mando |
| **Voluntad** | Persistencia de intención/compromiso y disposición a actuar pese al coste | compromiso con causa/condiciones de cancelación | terminar diagnóstico pese a aburrimiento | fuerza intelectual |
| **Capacidad de aprendizaje** | Facilidad para incorporar conocimiento o automatizar destrezas según dominio y contexto | aptitud relativamente estable y modulación situacional | beneficiarse de mentoría | nivel actual de conocimiento |
| **Estado fisiológico** | Fatiga, dolor, sueño, lesión, enfermedad, hambre u otros condicionantes legítimos | temporal/evolutivo, autoridad fisiológica externa | no sostiene la atención tras una guardia | incapacidad permanente |

**Regla de no duplicación [P]:** el mismo fenómeno tiene un solo dueño. Ej.: estrés es estado emocional/fisiológico referenciado, no un segundo «coeficiente intelectual»; liderazgo es competencia y acción social acreditada, no una copia de extroversión; conocimiento pertenece a memoria semántica con permisos, no a una cifra de inteligencia; experiencia es evidencia, habilidad es estado inferido/actualizado desde práctica. El operador de decisión consume vistas autorizadas, nunca copia hechos privados.

**Distinción psicométrica [D/I]:** modelos CHC diferencian razonamiento fluido, conocimiento acumulado, memoria operativa y velocidad. La taxonomía no obliga a trasladar toda la batería a un videojuego ([R01–R03] en documento de fuentes). No usar «IQ» como única fuente de comportamiento, ni para inferir moralidad, disciplina o valor.

## 2. Aptitudes funcionales: pocas bases, muchas manifestaciones

**Núcleo mínimo recomendado [P] (cinco aptitudes diferenciadoras, escala abstracta dependiente de versión de pack):**

| Aptitud | Efecto observable en la cadena de decisión | No implica |
|---|---|---|
| Razonamiento nuevo | discriminar hipótesis, conectar causas, comparar consecuencias dentro de un presupuesto | conocer la causa si no hay evidencias |
| Atención/observación | descubrir indicios accesibles, notar discrepancias y evitar omisiones; depende del canal sensorial | visión omnisciente |
| Memoria operativa | mantener y comparar premisas/alternativas de una tarea en curso | recordar hechos nunca percibidos |
| Flexibilidad cognitiva | considerar hipótesis alternativas tras un fallo, sustituir estrategia y evitar fijación | tener creatividad infinita |
| Aprendizaje/abstracción | acreditar y consolidar experiencia; generalizar sólo donde existan similitudes declaradas | subida de nivel en todas las habilidades |

**Derivadas, no quince atributos base [P]:**
- Deducción = reglas conocidas + premisas disponibles + capacidad de razonamiento + presupuesto; inducción = patrones observados + evidencia + revisión, no salto mágico.
- Análisis/síntesis = operaciones del mismo mecanismo de razonamiento con diferente representación.
- Creatividad/improvisación = búsqueda limitada y recombinación de procedimientos/analogías + conocimiento + flexibilidad + apertura/motivación; generación de una propuesta **no** garantiza que sea viable ni autorizada.
- Pensamiento estratégico y táctico = escala del horizonte, representación de recursos, planificación y experiencia del dominio; no «intelecto estratégico» global duplicado.
- Comprensión emocional/teoría de la mente = observación social + inferencia sobre comportamiento visible + conocimiento social aprendido; nunca lectura de emociones reales privadas.
- Juicio del riesgo = probabilidades/impactos **estimados por el NPC** + información disponible + personalidad + obligaciones; no moralidad.
- Retención/recuperación = procesos de memoria con parámetros opcionales; no conocimiento duplicado ni éxito aleatorio de cada recuerdo.
- Rapidez de respuesta = plazo de deliberación, entrenamiento, presión y estado; posible dimensión opcional únicamente si añade jugabilidad mensurable.
- Metacognición = **calibración por dominio** entre confianza estimada y éxitos observados; en la versión mínima es una derivada aprendida, no una sexta inteligencia universal.
- Habilidad social, liderazgo, medicina, ingeniería, etc. = habilidades y conocimientos por dominio, no virtudes automáticas del NPC «más inteligente».

**Variación procedimental [H/P]:** un NPC con más razonamiento puede revisar más hipótesis relevantes, reconocer incoherencias antes y requerir menos ayuda **si dispone de pistas**; uno con menor habilidad analítica pero experiencia específica puede reconocer un caso y superarlo. Mayor capacidad no se traduce en mejor conducta moral ni en éxito determinista. No multiplicar probabilidades de victoria sin cambiar pasos observables, propuestas, errores y tiempos.

## 3. Comparación de arquitecturas, no elección por prestigio

Escala orientativa [I/P]: coste relativo **B** bajo, **M** medio, **A** alto, **V** muy alto; depende de cardinalidad de acciones, memoria, frecuencia de evaluación y calidad de implementaciones. D=determinismo posible con inputs/semillas fijados, no automático.

| Arquitectura/técnica | Problema que resuelve | Diferencia conductual conseguible | Coste | Riesgo/límite | Decisión |
|---|---|---|---|---|---|
| Utility AI [R04] | priorizar oportunidades concurrentes | necesidades, gustos y riesgo ponderados | B–M, ~candidatos | curvas mal calibradas, oscilación | **Prioritaria** acotada |
| GOAP/A* sobre acciones [R05] | recombinar acciones para alcanzar metas | hallar ruta causal alternativa | M–A según ramas | explosión de estados; hechos parciales | **Recomendable** sólo problema local |
| HTN/procedimientos jerárquicos [R06] | descomponer tareas reales con métodos conocidos | distintos procedimientos y roles | B–M si reglas cortas | rigidez/autoría, fallo sin método | **Prioritaria** |
| BDI ligero [R07] | persistir metas, creencias e intenciones | iniciativa, obligaciones y revisión | B–M | intención que nunca termina | **Prioritaria** como modelo, no motor formal entero |
| Behavior Trees [R08] | controlar ejecución reactiva y cancelaciones | interrupciones y reacción local | B–M | árbol gigante, no aprendizaje intrínseco | **Recomendable** en HOST/ejecutor |
| Reglas/producciones [R09] | inferencias y comprobaciones explícitas | diagnósticos explicables | B si pocas, A si red enorme | conflictos y encadenamientos | **Prioritaria** pequeña |
| Sistema experto de dominio | diagnóstico y pautas codificadas | protocolo distinto según evidencia | M por autoría | cobertura incompleta, obsolescencia | **Recomendable** en packs |
| Case-Based Reasoning, CBR [R10] | reutilizar experiencias similares | mejora real de estrategia | M (índice + top-K) | mala analogía, inflación de casos | **Prioritaria** limitada |
| Razonamiento causal [R11] | distinguir correlación de intervención | pedir la prueba decisiva | M por modelado | causalidad inventada | **Recomendable** por reglas autorizadas |
| Probabilístico/Bayes acotado [R12] | gestionar incertidumbre de hipótesis | priorización según evidencias | M si pocas hipótesis | falsa precisión/priors arbitrarios | **Opcional** según dominio |
| Soar [R13] | arquitectura completa de memoria/producciones/aprendizaje | razonamiento general en simuladores | V integración | sobrearquitectura | **Diferida**; tomar principios |
| ACT-R [R14] | modelado cognitivo declarativo/procedimental | límites cognitivos teóricos | V | precisión científica ≠ juego | **Diferida**; tomar separación de memorias |
| CLARION [R15] | conocimiento explícito/implícito y motivación | aprendizaje híbrido | V | múltiples subsistemas | **Diferida**; sólo inspiración |
| LIDA [R16] | ciclo cognitivo/atención/workspace | competencia por atención | V | alta dificultad calibración | **Diferida**; sólo concepto |
| Aprendizaje por refuerzo [R17] | valor de política por recompensa | hábitos adaptativos en contexto | M–V | recompensa mal definida/exploración peligrosa | **Opcional** bandit acotado, no RL online global |
| Multiagente [R18] | coordinación de agentes limitados | cooperación y conflictos de agenda | M–A por contactos | cascadas/sobrecomunicación | **Prioritaria** protocolos mínimos |
| Simbólico+generativo [R19–R21] | expresión/ideas sobre hechos conocidos | diálogos variados, hipótesis propuestas | alto/incierto externo | alucinación, coste, privacidad | **Opcional** sin autoridad |

**Alternativas examinadas [P]:**
A. Solo BT+rasgos: barata, adecuada a figurantes, insuficiente para diagnóstico/aprendizaje/compromisos.
B. GOAP integral por cada NPC: generalidad aparente pero caro e imprevisible al crecer operadores; no apto como mínimo universal.
C. Soar/ACT-R/CLARION/LIDA integrales: académicamente valiosos, poca proporcionalidad para un motor RPG multiproyecto.
D. Agente basado en LLM como autoridad: rompe invariantes de estado, cuesta por deliberación y dificulta replays; **descartado como base**.
E. **Híbrida seleccionada:** eventos + creencias parciales + intención persistente + valoración acotada + métodos jerárquicos + casos/diagnóstico local. Separar inteligencia de disponibilidad de cómputo; presupuestos no deben convertir un NPC en omnisciente.

## 4. Diagrama de ciclo cognitivo e interfaces

~~~mermaid
flowchart TD
 A["Core: acontecimientos autoritativos y tiempo UD-03.04"] --> B["Percepción y autorización"]
 B --> C["Vista de hechos, rumores, hipótesis y procedencia"]
 C --> D["Recuperar conocimiento, recuerdos y casos"]
 X["Identidad + personalidad + aptitudes"] --> E["Evaluación contextual limitada"]
 Y["Emoción + fisiología + compromisos"] --> E
 D --> E
 E --> F{"¿Problema, oportunidad u obligación?"}
 F -->|Sí| G["BDI ligero: metas e intención persistente"]
 G --> H["Utility: elegir objetivo y estrategia"]
 H --> I["HTN de pack / caso reutilizable / búsqueda GOAP local"]
 I --> J["Plan candidato; recursos y permisos"]
 J --> K{"Core valida acción y causalidad"}
 K -->|Aceptada| L["Resultado autoritativo + evidencias de ejecución"]
 K -->|Rechazada| M["Fallo, causa y replanificación acotada"]
 M --> D
 L --> N["Aprendizaje acreditado; actualizar habilidad/creencias/casos"]
 L --> O["Evento semántico filtrado para HOST"]
 O --> P["Voz, animación, gesto, UI, LLM opcional"]
~~~

**Fronteras y orden [P]:** todo hecho y cambio duradero nace de Core (o inputs externos autorizados y validados). Content Pack declara dominios, métodos, competencias, riesgos y reglas de mundo, sin ejecutar código arbitrario en Core; HOST solo presenta. Una propuesta de «consultar a otro NPC» o «reparar» es intención, no mutación. El destinatario evalúa aceptación y permisos. Una acción fallida no concede habilidad por arte de magia ni duplica crédito.

## 5. Representación de mundo subjetivo y no omnisciencia

**Capas**:
1. Mundo real autoritativo (Core privilegiado; jamás directamente accesible a la mente).
2. Eventos percibibles: estímulo, posición/canal, permisos, calidad del sensor, instante y emisor.
3. Observación: contenido disponible al sujeto y condiciones de percepción; puede ser incompleta, ambigua o ruidosa.
4. Creencia: proposición, fuente, timestamp, soporte/oposición, confianza estimada, vigencia, dominio y revisión; «desconocido» distinto de «falso».
5. Hipótesis causal: explicación tentativa con predicciones y pruebas discriminantes; no se almacena como hecho probado.
6. Conocimiento/formación: conceptos generales, protocolos aprendidos, límites de validez y fuentes acreditadas.
7. Memoria episódica: «yo vi X»; se puede recordar erróneamente, corregir, olvidar o mantener conflicto hasta resolución.
8. Rumor/testimonio: «B dice X» no equivale a «X es cierto»; fiabilidad de B es creencia propia revisable.
9. Proyección del observador: únicamente datos autorizados para jugador/NPC/LLM; expedientes separados y con derechos específicos.

**Actualización [P]:** predicados tipados y evidencia trazable. Al recibir contradicción, conservar referencias, registrar conflicto e investigar; no sustituir un hecho falso por otro con simple overwrite. Valorar testimonios con reputación **sobre información de ese dominio**, independencia de fuentes y fecha; evitar contar cinco repeticiones del mismo rumor como cinco pruebas. Caducidad de sensores y formación antigua. Probabilidad se propone solo cuando el Content Pack tenga semántica y datos suficientes; si no, categorías ordenadas de confianza ('desconocido', 'débil', 'razonable', 'alto') y reglas explícitas. Nunca usar puntuaciones numéricas de precisión simulada sin validación.

**Error cognitivo explicable [P]:** no percibir una pista por baja atención; olvidar/recuperar tarde un procedimiento; sobregeneralizar un caso anterior; confiar demasiado en testigo; perseverar en hipótesis por escasa flexibilidad; no consultar un manual por arrogancia; actuar temprano por urgencia; sobreestimar disponibilidad del equipo; confundir correlación con causa; pedir ayuda tarde por presión social. La limitación debe cambiar la *secuencia de decisiones*, no insertar un fracaso aleatorio al final.

## 6. Algoritmo conceptual: resolver problemas sin omnisciencia

**Protocolo PROP-01 [P], plan semántico sin APIs normativas:**

1. Un acontecimiento/objetivo legítimo crea una **necesidad de diagnóstico** y un plazo.
2. Observaciones autorizadas crean indicadores incompletos; la aptitud de observación afecta qué pruebas detecta/solicita y bajo qué costes, no el estado real.
3. Extraer de conocimiento y episodios N casos y M hipótesis relevantes con top-K y presupuesto; **si no hay hipótesis conocidas**: investigar, consultar, remitir o suspender.
4. Comparar predicciones observables y recursos, distinguiendo «confirmado», «refutado», «sin datos».
5. Si faltan datos, elegir prueba informativa, documento o colega disponible según valor de información y plazo.
6. Si hay solución candidata, verificar prerrequisitos, daños potenciales, permisos, homologaciones, límites de competencia, consumibles y bloqueos.
7. Elegir estrategia: procedimiento conocido (HTN), variante de caso (CBR), pequeñas combinaciones de acciones permitidas (GOAP local), o delegación/abandono.
8. Mantener intención y plan con causa, prioridad, versión, dependencias y condición de invalidez. Prevenir rediagnósticos en bucle y reanudaciones sin contexto.
9. Ejecutar mediante operaciones autoritativas de Core, por pasos con reservas/idempotencia. Controlar interrupciones de UD-03.04.
10. Verificar resultado mediante hechos observables; fracaso produce señal causal y revisión de hipótesis, nunca se certifica el éxito por declaración del NPC o del LLM.
11. Acreditar aprendizaje según participación efectiva y evidencia, no por mera presencia/diálogo; registrar versión de estrategia reutilizable.
12. Comunicar al superior/jugador hallazgos con nivel real de certeza y fuentes autorizadas.

**Diferencias individuales [P]:** con idéntico knowledge base y pistas, un NPC puede detectar contradicción antes (razonamiento), estudiar un manual (curiosidad/orden), probar una alternativa arriesgada (impulsividad y plazo), organizar ayuda (habilidad social/autoridad) o avisar de incertidumbre (calibración aprendida). Ningún eje es garantía de éxito. **Razonar no es declarar que se ha razonado**; debe existir una cadena de elecciones, pruebas y resultados trazables.

### Mini-ejemplo numérico ilustrativo, NO calibración
Dos procedimientos elegibles: «consultar manual» y «aplicar arreglo provisional». La utilidad conceptual considera urgencia, riesgo estimado, conocimiento, compromiso y fatiga; **primero** se filtran permisos y seguridad. Con poca urgencia, consultar puede ganar; con amenaza inmediata y autorización de emergencia, una contención provisional puede ganar. Si reparar requiere acreditación que el NPC no posee, puntuación alta no concede la acción. Los pesos son candidatos del pack y se ensayan, no se incorporan al contrato aquí.

## 7. Aprendizaje funcional de cuatro clases

| Canal | Evento que permite progreso | Resultado legítimo | Fallo que hay que evitar |
|---|---|---|---|
| **Conocimiento declarativo** | formación, estudio, testimonio contrastado, observación válida | nueva proposición con fuente, alcance y revisión | convertir rumores en verdades universales |
| **Habilidad procedimental** | práctica real con tarea, feedback y recursos | competencia específica / menor error o tiempo esperado | subir habilidad por abrir un menú o repetir acción vacía |
| **Experiencia/caso** | incidente contextual confirmado, desenlace y participación | episodio, similitud de contexto, precauciones y solución posible | almacenar cada repetición como plan infinito |
| **Estrategia/metacognición** | comparar predicción vs desenlace, revisión/mentoría | priorizar pruebas útiles, pedir ayuda antes, reconocer límites | cambiar carácter entero por un único fallo |

**Curva candidata [P]**: progreso marginal decreciente condicionado por desafío adecuado, práctica acreditada, calidad del feedback, conocimiento previo, sueño/fatiga, motivación y aptitud de aprendizaje; no una ecuación universal. Un principiante puede mejorar rápido; experto necesita problemas novedosos. Distintos individuos aprenden a distinta velocidad en distintos dominios. Evitar bloqueo por «techo genético» absoluto; si existe límite por especie o reglas de pack, justificarlo expresamente.

**Mentoría y cooperación:** tutor debe poseer conocimiento pertinente, disponibilidad, comunicación válida y aceptación; aprendiz debe participar y recuperar feedback. El mérito no se duplica al pausar/reanudar, salir de escena, cargar o recibir dos testimonios del mismo hecho. Transferencia entre destrezas solo por matriz de parentesco configurada (p. ej., electrónica básica ayuda a instrumentación, no implica saber medicina).

**Olvido / desuso:** distinguir olvidar un hecho, dificultad temporal de recuperación y caída de destreza por falta de práctica; no borrar una credencial oficial porque disminuya habilidad. Consolidar episodios repetidos en conocimiento/casos resumidos con procedencia; retención de recuerdos vitales por relevancia. Evitar coste de recorrer memoria completa en cada evaluación.

**Aprender estrategias sin redes online:** CBR con cuatro fases: recuperar caso similar → adaptar el plan dentro de operadores permitidos → comprobar ejecución real → retener versión contextual del caso con éxito/fracaso. Puede añadirse contador acotado de utilidad por estrategia con feedback, pero **nunca** alterar arbitrariamente el sistema de reglas o crear nuevos operadores en runtime.

## 8. Objetivos, iniciativa, subordinados y autoridad

**BDI ligero [P]**:
- **Belief** = visión privada y falible; **Desire** = metas de interés; **Intention** = una o pocas metas activas con compromiso, prioridad y condiciones de abandono.
- Generación de oportunidades por vencimiento de trabajo, problema, petición social, estado/objetivo personal, evidencia nueva o propuesta ajena. No evaluar un árbol de objetivos enteramente nuevo por fotograma.
- Mantener horizontes: inmediato (seguridad/urgencia), operativo (turno/actividad), vital (estudios/carrera/relaciones). Largo plazo activa hitos/agenda, no cadenas de acciones 3D lejanas.
- Replanificación solo si cambian premisas relevantes, se cumple vencimiento, falla acción o autoridad revoca. Histeresis/cooldowns **no** retrasan emergencias.
- Iniciativa = detectar y proponer o ejecutar dentro de delegación vigente. **Autonomía profesional ≠ autoridad jerárquica**. Falta de permiso: informar, pedir autorización, solicitar asistencia o limitarse a medidas expresamente permitidas.
- Replanificar equipo: cada participante acepta rol y reserva recursos; coordinador no puede forzar conocimiento perfecto, permisos, tiempo o conformidad de otro. Un jefe responsable puede delegar ante menor capacidad técnica.

**Límites de búsqueda:** presupuestos explícitos por NPC/problema; K hipótesis candidatas, profundidad H acotada y edad máxima de caché; el exceso produce «análisis pendiente» y oportunidad futura, **no** una elección silenciosa sin datos cuando afecta a seguridad o compromisos. Selección/empates canónicos con RandomStreams separado; cachear por hash de estado observado, permisos, versiones de conocimiento, recursos y reglas (no por estado omnisciente).

## 9. Inteligencia social y colectiva

**Teoría de la mente operativa [P]:** cada agente almacena creencias de primer orden: «A cree que B sabe operar el sensor porque B lo demostró», «C parece molesto por su gesto», «D probablemente estará ocupado». Pertenecen **a A**, tienen procedencia y pueden estar equivocados; prohibida lectura del estado mental interno real de B. No recursión ilimitada («A cree que B cree que C cree…»); profundidad 1 por defecto.

**Cooperación/negociación:** descomponer misión en subproblemas y requisitos; proponer roles por habilidad y evidencia disponible, no por amistad exclusivamente; pedir confirmación, negociar prioridad, comparar capacidad y disponibilidad, mantener tareas conjuntas y sincronizar resultados. Conflictos: política de organización y permisos primero; argumentos y vínculos influyen en acuerdo, nunca anulan derechos. Es posible una decisión colectiva mejor que la de cada integrante por complementariedad de pistas/habilidades, pero hay coste de coordinación, conflicto y error compartido.

**Riesgos explícitos:** cámara de eco por copiar rumores, sobreconfianza colectiva, sobrecoordinación, cuellos de botella de líderes, coordinación basada en pensamientos privados. Mitigar con trazabilidad de fuente, desduplicación del origen, plazos/reservas, revisión cruzada y petición de segunda opinión.

## 10. Aplicaciones profesionales — simulaciones completas [P/H]

### P1. Avería compleja en ingeniería (Star Trek Legends, reglas en el pack)
**Situación real privilegiada:** una válvula falla y produce sobrecalentamiento; ninguna persona conoce inicialmente la causa. Hay dos alarmas ambiguas y un manual parcial. Tres oficiales observan señales diferentes.
- **Ingeniera A:** gran razonamiento, baja experiencia con esa válvula, alta impulsividad. Detecta correlación eléctrica, propone reinicio inmediato pero **no está autorizada** mientras el circuito siga presurizado. La regla de seguridad rechaza la maniobra; A puede consultar al jefe o buscar diagnóstico alternativo. No es «tonta» por cometer una hipótesis errónea.
- **Ingeniero B:** capacidad analítica moderada, gran práctica acreditada, disciplinado. Recupera un incidente comparable, comprueba el manómetro y solicita contención. Conoce un procedimiento documentado pero advierte de su caducidad; obtiene autorización antes de ejecutarlo.
- **Ingeniera C:** mucha flexibilidad, observación alta, conocimientos parciales de otro subsistema, motivación científica. Propone comprobar si la alarma eléctrica es consecuencia y no causa del fallo; diseña una **prueba segura** utilizando herramientas y permisos disponibles. Pide la ayuda del especialista.
- El jefe **selecciona equipo** usando cualificaciones, disponibilidad y expedientes autorizados; delega diagnóstico en C, manipulación en B y análisis del registro en A; cada uno confirma.
- Los pasos producen medidas y efectos de Core, no de narración. Si el primer intento fracasa, el plan se invalida y se evita repetirlo sin hechos nuevos; el fallo no concede automáticamente experiencia plena.
- Tras la reparación, B gana experiencia en intervención; C registra hipótesis validada y procedimiento permitido; A mejora calibración del diagnóstico y aprende la restricción, **no** sufre cambio brusco de personalidad. Sus expedientes conservan quién evaluó qué, cuándo, con qué pruebas y grado de certeza. HOST muestra órdenes, gestos y reportes; sin HOST la traza lógica sigue existiendo.

### P2. Decisión médica sin información completa
Médica experimentada en síntomas habituales elige prueba básica y aislamiento prudente; investigadora con alta aptitud analítica señala una causa infrecuente, pero no puede prescribir por carecer de certificación. Se piden resultados y consulta especializada. Una falsa alarma recibida de terceros se registra como rumor; un resultado negativo reduce confianza, sin borrar el historial. No asignar diagnóstico omnisciente ni reemplazar medicina real por heurística del juego.

### P3. Diplomacia, exploración y mando
Un diplomático con formación cultural detecta protocolo social; otro, muy rápido para inferir motivos pero impulsivo, interpreta mal un silencio. Un oficial consulta antecedentes y limita hipótesis según lo observado; el superior autoriza negociación o retirada. Las reglas de cultura y mando pertenecen al pack; Core solo valida permisos, comunicación, conocimiento y acuerdos.

### P4. Contraste multiproyecto: aldea o ciudad
Un artesano aprende de mentor, consulta un plano, consigue materiales, propone solución y repara una rueda; un vendedor transmite un rumor incorrecto; otro habitante verifica y rectifica. Mismos componentes de percepción, objetivos, caso, habilidad, cooperación y tiempo; sin dependencia de Star Trek, motores gráficos ni diálogos LLM.

## 11. Rendimiento, determinismo, persistencia y límites de alcance

**Actualización selectiva [P]:** L0 recurrentes (episodios ricos y casos relevantes), L1 importantes (razonamiento solo cuando hay problema), L2 secundarios (reglas y horarios; pocas oportunidades), L3 lejanos (estado/compromisos/eventos, aprendizaje documentado por actividades agregadas si causalmente válido). Pasar de nivel no puede inventar recuerdos, success flags, relaciones o recursos. Al rematerializar, reconstruir consecuencias de eventos efectivamente ocurridos, no «simular de golpe» una biografía inverificable.

**Costes asintóticos**: evaluación K acciones para A activos aproximada O(A×K) antes del filtrado y coste de predicados; CBR indexado depende de episodios candidatos; búsqueda GOAP puede crecer exponencialmente con profundidad/ramificación, por eso debe estar acotada. Vínculos dispersos ~O(E) en lugar de O(N²). Evitar LLM por NPC por tick. Los gastos reales en CPU, RAM, latencia, I/O y guardados se **medirán**, nunca se infieren del tamaño de los datos.

**Reproducibilidad:** mismo estado autoritativo, versión de pack, misma secuencia ordenada de inputs/eventos, clocks, streams y límites de razonamiento → misma traza; resultados pueden diferir legítimamente si hay acciones verdaderamente distintas, pero **no** por ángulo de cámara/LOD. LLM opcional queda fuera de causalidad o su propuesta serializada se valida y registra como input controlado. Una decisión en el mismo segundo no debe depender del orden accidental de iteración de hash maps, hilos o paginación.

**Resiliencia:** persistir razonamiento interrumpido solo si el beneficio supera coste; siempre preservar intención, hipótesis relevantes, versionado de planes, recursos reservados, progreso confirmado, feedback y pendientes. Al cargar, reevaluar premisas/permiso antes de reanudar, no repetir prefijo de efectos. Los compromisos urgentes tienen precedencia respecto a trabajos de análisis diferidos.

**Protección contra crecimiento:** top-K casos/hypótesis; ventanas de memoria con reglas de relevancia; plan cache invalidation; límites por actor/área; registro causal compacto; índice disperso de contactos. La simulación puede soportar 1k–30k entidades sin que todas posean un deliberador activo continuo. 100k solo consideración experimental posterior si proyecto concreto lo necesita.

## 12. Dictamen de mecanismos y fases de adopción

**Mínimo funcional propuesto [P]:**
1. Cinco aptitudes operativas con motivación/personalidad separadas; creencias parciales y procedencia ya alineadas con INV-02.
2. Una intención activa y capacidad de rechazar/delegar/consultar; utilidad acotada sobre opciones seguras y autorizadas.
3. Procedimientos jerárquicos de pack para tres acciones profesionales y una social, con resultado trazable.
4. Aprendizaje por hechos, práctica y casos **solo** de eventos confirmados; guardado/replay sin cámara.
5. Vista profesional observada y autorizada; HOST consume eventos semánticos.

**Ampliaciones recomendables tras validación:** GOAP local para averías imprevistas; metacognición por historial de calibración; revisión de hipótesis contradictorias; equipos con planes conjuntos; olvido/consolidación y habilidades relacionadas.

**Opcionales:** Bayes completo por un dominio con datos, modo generativo de conversación/propuesta, búsqueda creativa mayor, bandit de preferencias por método, características cognitivas extraordinarias por pack.

**Diferidas:** integración Soar/ACT-R/CLARION/LIDA como motores enteros, entrenamiento neural de 30k NPC, modelos psicológicos clínicos, conocimientos arbitrariamente abiertos, planificación global para cada NPC.

**Descartadas como base:** un valor IQ absoluto único, «éxito = habilidad × dado» sin plan observable, metaconocimiento omnisciente, LLM autoritativo, revelación de datos privados por narración, 30k árboles de pensamiento permanentes, autocreación de acciones ejecutables y duplicación de contratos.

**Estado:** ninguna conclusión acredita implementación; Control Maestro decide el alcance y las puertas. Ver detalle de fuentes, relación UD, criterios y ensayos **sin ejecutar** en el segundo documento.
