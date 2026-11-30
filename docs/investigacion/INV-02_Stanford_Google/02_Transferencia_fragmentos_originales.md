# INV-02 — Transferencia tecnológica: textos recuperados de la conversación
Fecha: 2026-11-30. Archivo de las respuestas visibles, en su orden, con las visualizaciones convertidas a Markdown. Las entregas interrumpidas se marcan explícitamente. No se reconstruyen los dos Markdown anunciados como si fueran originales. No modifica los contratos UD-02 ni autoriza implementación.

## A. Diseño de implementación conjunta: Dwarf Fortress + Stanford + CoreRPG

**Vamos a pasar de la investigación a la ingeniería.** No quiero que, cuando lleguemos a desarrollar la psicología de los NPC, tengamos que volver a estudiar estos artículos, rediseñar la arquitectura o decidir desde cero cómo funcionan los recuerdos y las relaciones.

He recuperado las conclusiones de INV-01 y he contrastado ambas investigaciones con los contratos reales de UD-02, las cabeceras C++ de CoreRPG y el candidato de UD-03.02-I2 de la PR #20.

Hay una conclusión especialmente importante: **no necesitamos crear una planificación paralela a Universo Dinámico**. La planificación UD-03 que ya tenemos contempla precisamente los sistemas que hemos descubierto en estas investigaciones. Lo que vamos a hacer es enriquecerla y concretar su implementación, respetando sus cimientos y dependencias.

### 1. Qué vamos a construir
Esquema de la respuesta original:

- Dwarf Fortress + DFHack: Simulación histórica, personalidad estructurada, recuerdos fundamentales, persistencia de personajes y evolución social.
- Stanford + Google: Memoria episódica, recuperación contextual, reflexión, planificación autónoma e interacciones emergentes.
- CoreRPG: Sistema de simulación cognitiva y social determinista, persistente, escalable e independiente de la IA generativa. Identidad, personalidad, emociones, memoria, creencias, relaciones, objetivos, decisiones, actividades, historia personal, reflexión, evolución autónoma.
- Consumidores: Star Trek Legends (universo de ciencia ficción) y Nimroel (universo de fantasía).

No serán dos sistemas de personalidad distintos para nuestros dos videojuegos. Será una infraestructura común, sobre la cual cada universo establecerá sus reglas, culturas, especies, profesiones y posibilidades sociales.

### 2. Coordinación con el trabajo que ya estamos realizando
He comprobado que UD-03.02-I2 ya aborda el estado tipado persistente, el ciclo vital y las transacciones. Su candidato incorpora propiedades numéricas acotadas, enumeraciones, referencias entre entidades y validadores de dominio.

Pero todavía tiene limitaciones que debemos respetar: máximo de 64 efectos por transacción, 65.536 entidades con estado tipado, 262.144 propiedades presentes, colecciones acotadas y restricciones de compatibilidad con History.

Por eso sería un error construir ahora toda la psicología como un añadido improvisado sobre I2.

Esta es la distribución correcta:

| Fase existente | Trabajo que incorporaremos desde I+D |
|---|---|
| UD-03.02 | Cimientos transaccionales y propiedades de los personajes. |
| UD-03.03 | Generación procedural de identidades, biografías y personalidades. |
| UD-03.04 | Reloj, agenda, causalidad y acontecimientos. |
| UD-03.05 | Personalidad, emociones, relaciones, memoria, creencias y reflexión. |
| UD-03.06 | Planificación, comportamiento e iniciativa autónoma. |
| UD-03.07 | Escalabilidad, poblaciones, niveles de simulación y conservación histórica. |
| UD-03.08 | Certificación integrada de todos los sistemas. |
| HOST UD-04 | Integración con los videojuegos y adaptador de IA opcional. |
| Star Trek F12 | Aplicación jugable de las relaciones y psicología de los NPC. |

Conservaremos esta numeración. No vamos a añadir fases nuevas que dupliquen trabajos ya programados.

Fuentes verificadas: [contratos normativos UD-02](https://github.com/robdor80/Videojuego_StarTrek/blob/757f83c49018951a625502f2a60c9494a5385257/proyecto/docs/architecture/host/UD_02_CONTRATOS_UNIVERSO_DINAMICO_v1_2026-11-29.md), [CoreRPG PR #20](https://github.com/robdor80/CoreRPG/pull/20) y [diseño UD-03.02](https://github.com/robdor80/CoreRPG/blob/14dfb1855a55c74a7578124059a309ca96ae74fc/docs/phases/ud-03-02-typed-state-effects.md).

[Fin del fragmento visible. No hay texto adicional recuperable de esta respuesta.]

## B. Preparación de documentación para Codex — respuesta posterior visible

Sí, te entiendo perfectamente. **Hoy queremos adelantar el trabajo de arquitectura e ingeniería de ChatGPT, no el de programación de Codex.**

El objetivo es que, cuando dentro de unas semanas lleguemos a UD-03.05, por ejemplo, no tengamos que volver a dedicar horas de razonamiento a diseñar la memoria de los NPC. Que recuperemos la documentación, lancemos el encargo correspondiente a Codex y comience la implementación.

Para ello, he preparado dos documentos técnicos que reúnen los resultados de Dwarf Fortress, DFHack, Stanford y Google, adaptados a nuestro CoreRPG real.

### Documentación preparada (afirmación histórica de la respuesta; no verificable en el archivo actual)

- 01 — Especificación técnica de implementación. Aproximadamente 5.000 palabras de ingeniería, estructuras de datos, algoritmos, pseudocódigo, persistencia, arquitectura, rendimiento y 18 pruebas de aceptación. Nombre anunciado: INV-02_Diseno_implementable_Cognicion_CoreRPG_v1.md.
- 02 — Encargos preparados para Codex. Once encargos técnicos separados por fases, con dependencias, modelo recomendado, instrucciones de implementación, pruebas, restricciones y condiciones de parada. Nombre anunciado: INV-02_Prompts_Codex_por_fase_v1.md.

Nota del archivero: no se han recuperado los bytes de esos dos ficheros ni se ha confirmado su creación. No se reproducen los enlaces sandbox caducados.

### Qué hemos dejado diseñado (tabla visible)

| Sistema | Diseño preparado según la respuesta |
|---|---|
| Personalidad individual | Sí |
| Generación procedural de biografías | Sí |
| Necesidades y emociones | Sí |
| Relaciones multidimensionales | Sí |
| Memoria episódica | Sí |
| Selección de recuerdos relevantes | Sí |
| Memoria a corto y largo plazo | Sí |
| Rumores y creencias individuales | Sí |
| Reflexión y aprendizaje | Sí |
| Objetivos y decisiones autónomas | Sí |
| Planificación de actividades | Sí |
| Simulación sin | Fila truncada en el original visible |

[Fin del fragmento recuperado; falta el resto de la respuesta.]

## C. INV-02.01 — Transferencia tecnológica a CoreRPG

**Fecha: 30 de noviembre de 2026.**

He confirmado directamente en GitHub la fusión de la PR #20 y el commit de integración `4d0b4aedfabf20cd10199d3bd10aadef72280715` que indicas.

También he localizado la [PR #21 de INV-01.02](https://github.com/robdor80/CoreRPG/pull/21), que contiene la propuesta técnica elaborada a partir de Dwarf Fortress y DFHack.

Esto permite coordinar las dos investigaciones sin duplicar sistemas ni contradecir las decisiones arquitectónicas ya adoptadas.

### 1. Decisiones que conviene comunicar inmediatamente a CoreRPG

No es necesario ampliar el alcance funcional de I3 para incorporar todavía la psicología de los personajes. Sin embargo, hay cinco aspectos que debemos tener presentes desde ese incremento.

| Decisión | Motivo |
|---|---|
| Transacciones combinadas ampliables | Una interacción social deberá poder modificar emociones, recuerdos y relaciones de manera atómica. |
| Participantes y dependencias de lectura explícitos | Una decisión puede depender del estado de varias entidades. |
| Identidad y procedencia de los efectos | Los recuerdos futuros deberán poder identificar sus causas. |
| Almacenamiento disperso y extensible | Evitar que cada recuerdo consuma una entidad completa del motor. |
| Validación conjunta antes de publicar | Impedir relaciones, recuerdos o consecuencias psicológicas parcialmente aplicados. |

**I3 debe continuar según su planificación aprobada.** Estas son precauciones arquitectónicas para no cerrarnos puertas, no requisitos para empezar a implementar memoria o personalidad dentro de I3.

### 2. El riesgo técnico más importante detectado

La implementación actual de estado tipado posee límites explícitos que he comprobado en las cabeceras reales de CoreRPG.

- Entidades con estado tipado: 65.536.
- Propiedades presentes: 262.144.
- Efectos por transacción: 64.
- Sección tipada del guardado: 16 MiB.

Si almacenásemos indiscriminadamente todos los atributos psicológicos mediante las propiedades tipadas actuales, tendríamos este consumo:

| NPC | Propiedades necesarias |
|---:|---:|
| 100 | 3.200 |
| 1.000 | 32.000 |
| 5.000 | 160.000 |
| 10.000 | 320.000 |

Ejemplo teórico con 32 propiedades por personaje. No incluye recuerdos, equipamiento, naves ni otros objetos.

Con solo 10.000 personajes superaríamos el límite actual.

Por tanto, propongo utilizar las propiedades tipadas allí donde sean adecuadas y desarrollar en UD-03.05 estructuras compactas especializadas para episodios, relaciones sociales y reflexiones, integradas en el estado autoritativo de la campaña.

**No será una segunda base de datos ni un motor paralelo.** Será una ampliación del mismo CoreRPG, con la misma autoridad, persistencia y sistema transaccional.

[Fin del fragmento visible.]

## D. Referencias de coordinación preservadas por enlace
- [PR #21 — diseño de transferencia](https://github.com/robdor80/CoreRPG/pull/21).
- [Diseño a revisión fija d69456eb](https://github.com/robdor80/CoreRPG/blob/d69456ebcd4c5d8b858674a5e8198fd39d83db20/docs/proposals/inv-01-02-dwarf-fortress-implementation-design.md): contiene modelos, algoritmos de referencia, persistencia, pruebas y encargos Codex coordinados por fase. No duplicar ni confundir con los dos originales INV-02 no recuperados.
- [Control maestro a revisión fija](https://github.com/robdor80/CoreRPG/blob/d69456ebcd4c5d8b858674a5e8198fd39d83db20/docs/control/ud-id-control-maestro.md).
- [CoreRPG merge I2](https://github.com/robdor80/CoreRPG/commit/4d0b4aedfabf20cd10199d3bd10aadef72280715). Estado histórico: I2 fusionada, CI posfusión pendiente de verificación en el comunicado del usuario. I3 siguiente incremento.
- [Cabecera TypedState del merge I2](https://github.com/robdor80/CoreRPG/blob/4d0b4aedfabf20cd10199d3bd10aadef72280715/include/corerpg/typed_state.hpp), [Knowledge](https://github.com/robdor80/CoreRPG/blob/4d0b4aedfabf20cd10199d3bd10aadef72280715/include/corerpg/knowledge.hpp), [Visibility](https://github.com/robdor80/CoreRPG/blob/4d0b4aedfabf20cd10199d3bd10aadef72280715/include/corerpg/visibility.hpp), [implementación TypedState](https://github.com/robdor80/CoreRPG/blob/4d0b4aedfabf20cd10199d3bd10aadef72280715/src/typed_state.cpp).
