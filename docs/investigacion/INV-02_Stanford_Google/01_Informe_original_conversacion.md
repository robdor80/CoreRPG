# INV-02 — Stanford y Google: Generative Agents
I+D — CoreRPG y Universos Dinámicos · Investigación técnica n.º 02 · 30/11/2026

Nota de archivo 30/11/2026: transcripción de la respuesta original recuperable de la conversación INV-02. Se convierten visualizaciones interactivas a tablas, esquemas y datos reproducibles en Markdown; no es un fichero original descargado ni una copia del código de los autores. Los identificadores internos de citas no son enlaces persistentes; se conservan las URL explícitas y las referencias identificables. Las imágenes de búsqueda y la interfaz interactiva original no se han podido conservar como artefactos. No se ha ejecutado el simulador.

**Relevancia para nuestros videojuegos: muy alta**, especialmente para la psicología de los NPC, las relaciones interpersonales, la memoria individual y la narrativa emergente.

He localizado dos investigaciones especialmente interesantes:

| Investigación | Año | Objetivo |
|---|---:|---|
| Generative Agents: Interactive Simulacra of Human Behavior | 2023 | Crear una sociedad de personajes autónomos. |
| Generative Agent Simulations of 1,000 People | 2024 | Reproducir características y comportamientos individuales de personas reales. |

La primera es especialmente importante para nosotros porque aborda directamente lo que queremos conseguir con Star Trek Legends y los futuros videojuegos basados en CoreRPG. La segunda complementa el trabajo estudiando cómo dotar a cada personaje de una identidad psicológica diferenciada.

## 1. El experimento Smallville (2023)
Investigadores de Stanford, Google Research y Google DeepMind construyeron un pequeño entorno virtual inspirado en Los Sims, denominado Smallville.

25 personajes autónomos; 48 h de simulación social evaluada; publicación científica de 2023.

Los habitantes podían desarrollar actividades cotidianas, recordar experiencias, conversar, elaborar planes y establecer nuevas relaciones sin que todas sus interacciones estuvieran previamente programadas.

Uno de los experimentos más interesantes consistió en introducir una única intención inicial: que una habitante organizara una fiesta de San Valentín.

A partir de ahí, surgieron conversaciones, invitaciones, preparativos, nuevas relaciones y coordinación entre personajes.

**Propagación autónoma de información** — número de NPC que conocían cada acontecimiento:

| Acontecimiento | Inicialmente | Después de dos días |
|---|---:|---:|
| Candidatura a la alcaldía | 1 | 8 |
| Fiesta de San Valentín | 1 | 13 |

16,7 % → 74 %: evolución de la densidad de la red de conocimiento entre personajes.

Finalmente, cinco de los doce invitados asistieron a la fiesta. Algunos tenían otras obligaciones y otros no llegaron a incorporar el acontecimiento a sus planes.

Esto tiene una enorme importancia para nosotros: **el desarrollador no necesita escribir individualmente todas las historias que suceden en el videojuego**. Puede establecer las condiciones iniciales y permitir que los personajes generen parte de esas historias mediante sus propias decisiones.

## 2. Arquitectura técnica: cómo consiguieron que los NPC parecieran vivos
El principal descubrimiento es que **no basta con conectar un NPC a un modelo de inteligencia artificial**. Lo verdaderamente interesante es la arquitectura que construyeron alrededor de ese modelo.

Esquema simplificado del ciclo cognitivo de los agentes generativos:
Mundo y otros NPC (acontecimientos e interacciones) → Percepción (lo que el personaje observa) → Memoria individual (experiencias y recuerdos) → Recuperación y reflexión (interpretación de experiencias, con retroalimentación a memoria) → Planificación (objetivos, necesidades y decisiones) → Acción (interacción con el mundo) → Mundo.

Cada NPC dispone de su propia información y toma decisiones condicionadas por lo que ha vivido anteriormente.

### 2.1. Memoria episódica individual
En lugar de guardar únicamente variables como amistad o reputación, los investigadores almacenan experiencias concretas.

El código fuente original distingue tres tipos de registros:
- Acontecimientos.
- Pensamientos.
- Conversaciones.

La clase `ConceptNode` contiene identificadores, fechas de creación y acceso, caducidad, importancia, palabras clave, descripción, sujeto, predicado y objeto, entre otros campos.

Esto nos permite plantear algo así para nuestros personajes:

**Ejemplo de memoria individual — Siete de Nueve** (ejemplo hipotético de implementación en Star Trek Legends):

| Fecha | Recuerdo | Valoración | Importancia |
|---|---|---|---:|
| 12/06/2388 | El jugador ayudó a Siete a solucionar un problema técnico. | Positivo | 4/10 |
| 24/06/2388 | El jugador defendió su criterio profesional ante otro oficial. | Positivo | 7/10 |
| 08/07/2388 | El jugador arriesgó su vida para rescatarla durante una misión. | Positivo | 9/10 |

La diferencia respecto a un sistema tradicional de afinidad es fundamental. El NPC no solamente sabe que le agrada el jugador: dispone de información sobre **por qué** le agrada.

Y esa información puede utilizarse años después, durante una conversación o una decisión importante.

### 2.2. Recuperación selectiva de recuerdos
Los investigadores comprendieron que enviar todos los recuerdos de un personaje a una IA sería ineficiente.

Diseñaron un sistema que selecciona recuerdos mediante tres factores:

| Factor | Significado |
|---|---|
| Recencia | Cuánto tiempo ha pasado desde su último acceso. |
| Importancia | Trascendencia personal del acontecimiento. |
| Relevancia | Relación con la situación actual. |

El artículo describe un decaimiento exponencial de la recencia. El código publicado, por su parte, combina puntuaciones normalizadas y utiliza pesos de 0,5 para recencia, 3 para relevancia y 2 para importancia en una de sus funciones de recuperación. No son parámetros universales ni necesariamente óptimos.

He preparado esta pequeña demostración interactiva para visualizar cómo funcionaría un sistema inspirado en ese planteamiento.

**Simulador de recuperación de recuerdos — datos de la demostración original.** Situación: el NPC debe decidir si confía en el jugador.

| Recuerdo | Recencia r | Importancia i | Relevancia c |
|---|---:|---:|---:|
| Desayunó esta mañana | 0,98 | 0,10 | 0,05 |
| El jugador le salvó la vida hace un año | 0,08 | 1 | 0,95 |
| Discutió ayer con otro oficial | 0,90 | 0,60 | 0,20 |
| El jugador defendió su criterio | 0,40 | 0,80 | 0,85 |
| Realizó su turno de trabajo | 0,85 | 0,20 | 0,10 |

Algoritmo de la visualización original: pesos rw=0,5, iw=2, cw=3 por defecto, cada uno ajustable de 0 a 5 en incrementos de 0,5. score=100*(rw*r+iw*i+cw*c)/(rw+iw+cw o 1 si cero); ordenar descendente por score; restablecer pesos a los valores iniciales. Mostrar porcentaje redondeado al entero. Datos ilustrativos. Las puntuaciones no representan probabilidades reales ni resultados de Stanford.

Esto puede implementarse perfectamente en C++ sin recurrir obligatoriamente a un modelo de inteligencia artificial.

### 2.3. Reflexión: aprender de las experiencias
Este es posiblemente el apartado más interesante de toda la investigación.

Los personajes no se limitan a acumular recuerdos. También extraen conclusiones a partir de ellos.

En el experimento original, la reflexión se activaba cuando la importancia acumulada de las experiencias recientes superaba un umbral de 150. Los agentes reflexionaban aproximadamente dos o tres veces al día.

Aplicándolo al ejemplo anterior:

**Experiencias acumuladas**
- El jugador me ayudó.
- El jugador defendió mi criterio profesional.
- El jugador arriesgó su vida por mí.

**Reflexión individual:** Considero que el jugador es una persona leal, fiable y dispuesta a proteger a los demás.

**Consecuencias posibles:** Mayor confianza, disposición a colaborar, iniciativa social y cambios en conversaciones futuras.

Aquí tenemos la base para una auténtica evolución psicológica del NPC.

Además, dos personajes con personalidades diferentes podrían interpretar de manera distinta exactamente el mismo acontecimiento.

### 2.4. Planificación y autonomía
El sistema desarrolla planes jerárquicos, descompone objetivos generales en actividades concretas y modifica esos planes al aparecer acontecimientos inesperados.

Podemos adaptar esta idea a las tripulaciones de nuestras naves.

Por ejemplo, un oficial podría terminar su turno, decidir acudir al bar, encontrarse allí con otro personaje, iniciar una conversación, entablar amistad y concertar otro encuentro para el día siguiente.

Todo ello sin participación del jugador.

Es importante que los NPC tengan objetivos propios, y que el jugador no sea necesariamente el centro de sus vidas.

## 3. Segunda investigación: simulación de 1.052 personas
El estudio posterior amplió la investigación sobre la identidad individual de los agentes.

Los investigadores realizaron entrevistas de aproximadamente dos horas a 1.052 personas y emplearon esa información para construir sus perfiles.

Evaluaron personalidad, opiniones, actitudes y comportamiento mediante pruebas sociales y económicas.

1.052 personas representadas; 85 % de precisión relativa a la consistencia de las propias personas en la encuesta GSS.

Ese 85 % no significa que la IA reproduzca correctamente cualquier comportamiento humano. Es un resultado normalizado respecto a la consistencia de los participantes al repetir la encuesta dos semanas después. Tampoco demuestra que 1.052 agentes puedan convivir autónomamente en un videojuego en tiempo real.

### Aplicación a nuestros NPC
Propongo que cada personaje importante tenga una ficha psicológica y biográfica persistente.

| Categoría | Características |
|---|---|
| Personalidad | Apertura, responsabilidad, extraversión, amabilidad y neuroticismo. |
| Identidad | Especie, cultura, educación y procedencia. |
| Biografía | Infancia, familia y experiencias anteriores. |
| Valores | Honor, lealtad, justicia, ambición, deber. |
| Motivaciones | Aspiraciones profesionales y personales. |
| Preferencias | Aficiones, intereses y actividades. |
| Vulnerabilidades | Temores, inseguridades y conflictos. |
| Estado emocional | Alegría, tristeza, ira, estrés y miedo. |
| Experiencias | Acontecimientos vividos durante la partida. |
| Relaciones | Vínculos personales, familiares y profesionales. |

Los cinco grandes rasgos de personalidad constituyen una referencia utilizada en el estudio. El resto de categorías son propuestas nuestras para el motor RPG.

No sería necesario escribir manualmente miles de biografías. Podríamos generarlas proceduralmente mediante reglas culturales, familiares y sociales, conservando la coherencia entre sus características.

## 4. Relaciones sociales multidimensionales
Esta investigación refuerza mi recomendación de no utilizar una única barra de amistad para representar las relaciones entre personajes.

Propongo que CoreRPG pueda representar vínculos independientes y direccionales.

Ejemplo: relación de un NPC con el jugador. Valores ficticios sobre una escala de 0 a 100.

| Dimensión | Valor |
|---|---:|
| Confianza | 86 |
| Respeto profesional | 92 |
| Amistad | 65 |
| Atracción física | 77 |
| Interés romántico | 42 |
| Lealtad personal | 81 |
| Resentimiento | 12 |
| Miedo | 5 |

Un personaje puede respetar profesionalmente al jugador sin sentir amistad por él. Puede sentir atracción física sin interés romántico. Puede ser un amigo íntimo y, al mismo tiempo, discrepar de determinadas decisiones.

Y estas relaciones pueden ser asimétricas: que un NPC confíe en otro no implica que este último corresponda a esa confianza.

También podríamos aplicar el mismo sistema a relaciones NPC–NPC, independientemente de la presencia del protagonista.

Ejemplo conceptual de red social dinámica, no perteneciente al experimento original: Jugador–NPC A amistad, Jugador–NPC B respeto, Jugador–NPC C interés, NPC A–NPC B rivalidad, NPC A–NPC C confianza, NPC B–NPC C lealtad. El grafo ilustrativo no codifica reciprocidad.

Este modelo podría generar rivalidades, amistades, parejas, reconciliaciones, conflictos profesionales y grupos sociales sin necesidad de escribir todos esos acontecimientos de antemano.

## 5. El gran problema de Stanford: rendimiento y escalabilidad
Aquí encontramos la principal limitación del experimento.

Los propios investigadores reconocen que simular a sus 25 personajes durante dos días virtuales requirió varios días de procesamiento y miles de dólares en consumo de tokens, con la tecnología utilizada en 2023. También detectaron problemas de recuerdos inventados, recuperación incorrecta de información y vulnerabilidad a la manipulación de recuerdos.

Nosotros queremos crear universos enteros, no solamente un pueblo.

Por tanto, **no recomiendo reproducir literalmente el sistema de Stanford y Google**. Debemos aprovechar su arquitectura cognitiva, pero sustituir gran parte de su procesamiento generativo por lógica nativa de CoreRPG.

### 5.1. Simulación mediante niveles de detalle cognitivo
De la misma forma que Unreal Engine reduce el detalle gráfico de los objetos lejanos, nosotros podemos reducir el detalle de simulación psicológica de los personajes que no lo necesitan en ese momento.

- Nivel 0 — Poblaciones agregadas: Planetas, civilizaciones y grupos demográficos. Evolución estadística.
- Nivel 1 — Personajes remotos: Identidad persistente, acontecimientos relevantes, objetivos y evolución resumida.
- Nivel 2 — Personajes activos: Rutinas, relaciones, decisiones individuales y memoria detallada.
- Nivel 3 — Personajes de alta relevancia: Reflexiones complejas, conversaciones contextualizadas e IA generativa opcional.

La transición entre niveles no debe borrar la historia de un personaje, cambiar su identidad ni regenerar arbitrariamente su personalidad.

Además, la relevancia no dependería exclusivamente de la distancia. Un NPC destinado en otra nave podría seguir siendo importante por mantener una relación estrecha con el protagonista.

Nota de coordinación posterior: estos niveles cognitivos ilustrativos no sustituyen la nomenclatura normativa UD-C07 (S3 es presentación, no nivel de autoridad).

### 5.2. Inteligencia artificial híbrida

| Sistema | Tecnología propuesta |
|---|---|
| Personalidad | C++ |
| Emociones | C++ |
| Relaciones sociales | C++ |
| Memoria estructurada | C++ |
| Selección de recuerdos | C++ |
| Necesidades y objetivos | C++ |
| Rutinas y planificación | C++ |
| Evolución del universo | C++ |
| Reflexión compleja | C++ + IA opcional |
| Conversaciones naturales | IA generativa opcional |
| Validación de acciones | CoreRPG |
| Persistencia | CoreRPG |

El videojuego debería seguir funcionando incluso sin conexión a Internet o sin un modelo de lenguaje disponible.

En tu MSI, con la RTX 4070 de 8 GB de VRAM, podríamos estudiar posteriormente modelos locales pequeños mediante LM Studio, teniendo en cuenta que Unreal Engine también necesitará recursos de la GPU.

No asumiría todavía que ambos sistemas puedan funcionar simultáneamente con un rendimiento satisfactorio. Tendremos que medirlo.

## 6. Comparación con nuestro CoreRPG real
He consultado directamente el repositorio de CoreRPG en GitHub, incluyendo su documentación y varias cabeceras C++.

Los resultados son especialmente interesantes porque **ya tenemos parte de los cimientos necesarios**.

| Tecnología | CoreRPG | Adaptación necesaria |
|---|---|---|
| Identidades persistentes | Existe | Reutilizar |
| Relaciones dirigidas | Existe | Ampliar semántica social |
| Poblaciones agregadas | Existe | Ampliar evolución |
| Materialización lógica | Existe | Incorporar detalle psicológico |
| Conocimiento por observador | Existe | Extender a experiencias |
| Contexto autorizado para IA | Existe | Selección cognitiva |
| Persistencia determinista | Existe | Versionar nuevos datos |
| Personalidad individual | Por desarrollar | Modelo psicológico |
| Memoria episódica | Por desarrollar | Módulo específico |
| Emociones dinámicas | Por desarrollar | Módulo específico |
| Reflexión | Por desarrollar | Motor cognitivo |
| Planificación social autónoma | Por desarrollar | Motor de decisiones |

La comparación se basa en el código y los contratos consultados, no constituye una nueva auditoría completa de todas las ramas de desarrollo.

### Componentes reales que podemos aprovechar

| Componente | Utilidad |
|---|---|
| WorldState | Estado autoritativo del universo. |
| EntityId | Identidad individual persistente. |
| EntityRelation | Base para relaciones entre entidades. |
| PopulationRecord | Representación de poblaciones agregadas. |
| KnowledgeRecord | Conocimiento individual del mundo. |
| ObserverView | Información autorizada para cada observador. |
| ContextBuilder | Selección acotada de información para la IA. |
| ActionEngine | Validación de las acciones solicitadas. |
| Simulation | Procesamiento ordenado de acciones. |
| Persistence | Conservación y recuperación del estado. |

Fuentes de nuestro repositorio: [README de CoreRPG](https://github.com/robdor80/CoreRPG/blob/main/README.md), [WorldState](https://github.com/robdor80/CoreRPG/blob/main/include/corerpg/world_state.hpp), [ContextBuilder](https://github.com/robdor80/CoreRPG/blob/main/include/corerpg/context_builder.hpp) y [contrato de integración con IA](https://github.com/robdor80/CoreRPG/blob/main/docs/ai-host-boundary.md).

### Una ventaja importante de nuestra arquitectura
CoreRPG tiene una separación de responsabilidades que considero especialmente apropiada para aplicar esta investigación.

Esquema original: Content Pack (cultura, especies, profesiones y reglas) → CoreRPG (realidad, memoria y decisiones validadas; persistencia y determinismo) → HOST (orquestación y adaptación) → Unreal Engine / IA generativa opcional.

La IA puede sugerir, interpretar y redactar, pero no debe tener autoridad para alterar directamente la realidad del universo.

Por ejemplo, si un NPC afirma durante una conversación que ha sido ascendido a capitán, esa afirmación no puede provocar automáticamente su ascenso. CoreRPG debe comprobar si realmente se ha producido.

También debemos diferenciar entre hechos reales, recuerdos, rumores, opiniones y creencias equivocadas. Un NPC puede creer algo que no es cierto sin que eso modifique la realidad del universo.

## 7. Narrativa emergente: aplicación a Star Trek Legends
Imaginemos una situación completamente dinámica, no escrita previamente.

1. Año 2383 — Academia: El jugador entabla amistad con una cadete durante su formación.
2. Año 2387 — Graduación: Ambos son destinados a naves diferentes. Sus vidas continúan independientemente.
3. Año 2390 — Evolución autónoma: La antigua compañera asciende, establece nuevas relaciones y participa en sus propias misiones.
4. Año 2394 — Reencuentro: El jugador vuelve a encontrarse con ella durante una misión conjunta.
5. Recuperación de recuerdos: Ambos personajes conservan sus experiencias de la Academia y su historia posterior.
6. Nueva historia emergente: Según sus circunstancias, podrían retomar su amistad, distanciarse, colaborar o desarrollar otro tipo de relación.

Lo interesante es que el reencuentro no tendría por qué estar programado mediante una misión específica.

Podría surgir de los propios sistemas de asignación de destinos, ascensos, navegación, relaciones y evolución temporal que estamos construyendo.

Esto aportaría una enorme rejugabilidad.

## 8. Código fuente disponible para estudiar
Una de las mejores noticias de esta investigación es que tenemos acceso al repositorio original de los investigadores, publicado bajo licencia Apache 2.0.

[Generative Agents — Stanford y Google](https://github.com/joonspk-research/generative_agents). Implementación original en Python y entorno de simulación.

He identificado los siguientes archivos como especialmente relevantes:

| Archivo | Función | Prioridad |
|---|---|---|
| associative_memory.py | Memoria a largo plazo | Muy alta |
| retrieve.py | Recuperación de recuerdos | Muy alta |
| reflect.py | Reflexión | Muy alta |
| plan.py | Planificación de actividades | Muy alta |
| scratch.py | Identidad y estado inmediato | Alta |
| perceive.py | Percepción del entorno | Alta |
| persona.py | Coordinación cognitiva | Alta |
| spatial_memory.py | Conocimiento espacial | Alta |
| converse.py | Conversaciones | Alta |
| reverie.py | Motor de simulación | Alta |

El repositorio incluye escenarios de tres y veinticinco agentes, memorias iniciales, almacenamiento, recuperación de simulaciones y reproducción de sesiones anteriores.

También está disponible el repositorio del segundo estudio: [StanfordHCI/genagents — Simulación de personas](https://github.com/StanfordHCI/genagents).

Los perfiles completos basados en entrevistas reales no están disponibles públicamente en ese repositorio por motivos de privacidad.

## 9. Valoración según las seis áreas del control maestro INV-00
Valoración técnica propia de la utilidad para nuestro proyecto. Escala de 0 a 10.

| Área | Puntuación |
|---|---:|
| Universos vivos | 8 |
| Psicología de los NPC | 10 |
| Relaciones sociales | 10 |
| Narrativa emergente | 10 |
| Rendimiento y escalabilidad | 5 |
| Inteligencia artificial híbrida | 10 |

Valoración global: 8,8/10. Prioridad muy alta.

## 10. Tecnologías que propongo incorporar al futuro de CoreRPG
Estos son nombres de trabajo provisionales, no módulos implementados ni decisiones definitivas de arquitectura.

| ID | Sistema propuesto | Prioridad |
|---|---|---|
| INV02-T01 | Personalidad individual persistente | P0 |
| INV02-T02 | Memoria episódica estructurada | P0 |
| INV02-T03 | Recuperación selectiva de recuerdos | P0 |
| INV02-T04 | Relaciones multidimensionales | P0 |
| INV02-T05 | Emociones y estados psicológicos | P1 |
| INV02-T06 | Reflexión y formación de opiniones | P1 |
| INV02-T07 | Planificación autónoma | P1 |
| INV02-T08 | Propagación social de información | P1 |
| INV02-T09 | Niveles de detalle cognitivo | P0 |
| INV02-T10 | IA generativa opcional | P2 |
| INV02-T11 | Generación procedural de biografías | P1 |
| INV02-T12 | Separación entre realidad, creencia y rumor | P0 |

### Pruebas que deberíamos realizar llegado el momento

| Banco experimental | Objetivo |
|---|---|
| 25 NPC | Reproducir fenómenos similares a Smallville. |
| 100 NPC | Simular una comunidad o tripulación. |
| 1.000 NPC | Comprobar relaciones y evolución prolongada. |
| 10.000 NPC | Evaluar abstracción y rendimiento. |
| 100.000 NPC | Evaluar escalabilidad mediante simulación agregada y selectiva. |
| 365 días virtuales | Comprobar coherencia, memoria y persistencia. |
| 10 años virtuales | Comprobar evolución psicológica y social prolongada. |

Son objetivos experimentales propuestos, no capacidades certificadas del motor.

Además de medir tiempos de ejecución, RAM, tamaño de guardados y consumo de IA, tendremos que verificar que no existan personajes omniscientes, recuerdos falsos introducidos como hechos, relaciones regeneradas al cambiar de nivel de simulación o pérdida de determinismo.

## 11. Fuentes principales de investigación
- [Artículo científico original — 2023: Generative Agents: Interactive Simulacra of Human Behavior](https://arxiv.org/html/2304.03442). Arquitectura, metodología, resultados y limitaciones.
- [Google Research — Publicación oficial de la investigación](https://research.google/pubs/generative-agents-interactive-simulacra-of-human-behavior/).
- [Segundo estudio — 2024: Generative Agent Simulations of 1,000 People](https://arxiv.org/abs/2411.10109).
- [Stanford Human-Centered AI — Simulating Human Behavior with AI Agents](https://hai.stanford.edu/policy/simulating-human-behavior-with-ai-agents).
- [Presentación de la investigación — Conferencia técnica de Generative Agents](https://www.youtube.com/watch?v=HPHwN5ZxF98).

## 12. Conclusiones y situación de INV-02
Considero que Dwarf Fortress y la investigación de Stanford y Google pueden complementarse extraordinariamente bien.

| Dwarf Fortress | Stanford y Google |
|---|---|
| Simulación histórica | Simulación cognitiva |
| Evolución de civilizaciones | Evolución psicológica |
| Poblaciones | Individuos |
| Historia del mundo | Historia personal |
| Acontecimientos emergentes | Comportamiento social emergente |
| Simulación sistémica | Inteligencia contextual |

Nuestra oportunidad consiste en combinar ambos planteamientos, conservando CoreRPG como núcleo determinista, persistente y reutilizable para distintos universos.

No debemos crear simplemente NPC que sepan conversar. Debemos crear NPC que **tengan una vida, recuerden su pasado, desarrollen opiniones, establezcan relaciones y evolucionen aunque el jugador no esté presente**.

Eso es mucho más importante para nuestros videojuegos que disponer de unos gráficos espectaculares.

### Estado de los trabajos (en el momento de la respuesta original)

| Trabajo | Estado |
|---|---|
| Investigación científica y documental | Realizada |
| Identificación del código fuente original | Realizada |
| Revisión técnica selectiva del código | Realizada |
| Comparación con CoreRPG | Realizada |
| Identificación de tecnologías aprovechables | Realizada |
| Propuesta de arquitectura híbrida | Realizada |
| Auditoría exhaustiva de todo el código original | Pendiente |
| Experimentación práctica en MSI | Pendiente |
| Incorporación a CoreRPG | No iniciada |
| Modificaciones en GitHub | Ninguna |
| Utilización de Codex | Ninguna |

No he ejecutado el simulador original ni certificado sus prestaciones actuales. Tampoco he modificado nuestros repositorios. La elección de una arquitectura híbrida, los niveles cognitivos y los doce sistemas propuestos son decisiones preliminares de investigación que deberán contrastarse con las restantes investigaciones de INV-00.

### Texto para actualizar el control maestro INV-00
🟢 INV-02 — STANFORD Y GOOGLE — INVESTIGACIÓN DOCUMENTAL REALIZADA

- Estudios Generative Agents (2023) y Generative Agent Simulations of 1,000 People (2024).
- Localizadas publicaciones científicas, documentación y repositorios originales.
- Analizados los mecanismos de memoria, recuperación, reflexión, personalidad, planificación y comportamiento social emergente.
- Comparación técnica con componentes reales de CoreRPG.
- Identificadas 12 tecnologías potencialmente aprovechables.
- Propuesta de IA híbrida y cuatro niveles de detalle cognitivo.
- Valoración de utilidad: 8,8/10.
- Prioridad: muy alta.

Pendiente: auditoría exhaustiva del código, consolidación documental y experimentación práctica.

Sin modificaciones en repositorios, sin fusiones y sin utilización de Codex.

Responsable: ChatGPT.
Proyecto: I+D — CoreRPG y Universos Dinámicos.
Fecha: 30/11/2026.

**Mi recomendación es conservar INV-02 como una de nuestras principales referencias de desarrollo para F12, las relaciones sociales y la futura arquitectura psicológica de CoreRPG.** No empezar todavía a implementar estos sistemas hasta que hayamos contrastado las conclusiones con las demás investigaciones.
