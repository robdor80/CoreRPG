# COMUNICADO TÉCNICO — I+D → CoreRPG
## INV-02 — Stanford y Google: Generative Agents

**Fecha: 30 de noviembre de 2026.**

Tras investigar los trabajos de Stanford y Google sobre agentes generativos y contrastarlos con los descubrimientos de INV-01 sobre Dwarf Fortress y DFHack, hemos identificado una serie de tecnologías de gran interés para la ampliación del Universo Dinámico de CoreRPG.

Se ha examinado el código real de CoreRPG, los contratos UD-02, la implementación de UD-03.02-I2, su fusión y la planificación de los siguientes incrementos.

## 1. Tecnologías propuestas

- Personalidad individual persistente y evolutiva.
- Generación procedural de perfiles psicológicos y biografías.
- Necesidades, motivaciones y estados emocionales.
- Memoria episódica individual.
- Memoria reciente, consolidada y fundamental.
- Recuperación selectiva de recuerdos mediante importancia, relevancia y recencia.
- Reflexión sobre experiencias y formación de opiniones.
- Relaciones sociales multidimensionales, direccionales y asimétricas.
- Diferenciación entre hechos objetivos, recuerdos, creencias y rumores.
- Propagación social de información.
- Objetivos, planificación e iniciativa autónoma de los NPC.
- Narrativa emergente mediante interacciones entre personajes.
- Simulación cognitiva con diferentes niveles de detalle.
- Inteligencia artificial híbrida y opcional.

La propuesta combina la simulación sistémica e histórica de Dwarf Fortress con la arquitectura cognitiva de Stanford y Google, adaptándolas a un motor C++20 determinista, persistente y multiuniverso.

## 2. Distribución propuesta dentro de UD

No se recomienda crear una planificación paralela. Las tecnologías descubiertas encajan en las fases existentes:

| Fase | Incorporación propuesta |
|---|---|
| UD-03.02-I3 | Preparar la extensibilidad de las transacciones, efectos combinados, participantes, referencias y procedencia causal. |
| UD-03.03 | Generación procedural de personalidades, biografías y perfiles iniciales coherentes. |
| UD-03.04 | Agenda cognitiva, acontecimientos, causalidad y distribución de observaciones entre personajes. |
| **UD-03.05** | **Personalidad, emociones, necesidades, memoria episódica, recuperación de recuerdos, reflexión, creencias y relaciones sociales.** |
| **UD-03.06** | **Objetivos, planificación, decisiones, iniciativa autónoma y comportamiento social emergente.** |
| UD-03.07 | Escalabilidad, niveles de simulación, consolidación de recuerdos y conservación histórica. |
| UD-03.08 | Certificación integrada, rendimiento, determinismo, persistencia y compatibilidad. |
| HOST UD-04 | Orquestación e integración opcional de modelos de IA generativa. |

Las fases principales para incorporar los resultados de esta investigación serán **UD-03.05 y UD-03.06**.

## 3. Consideraciones importantes para I3

No se solicita ampliar innecesariamente el alcance de I3 ni comenzar ahora la implementación de la psicología de los NPC.

Sin embargo, conviene asegurar que su arquitectura permita posteriormente:

- Combinar efectos psicológicos, sociales y de memoria dentro de una misma transacción.
- Validar operaciones que involucren a diferentes entidades.
- Conservar la identidad y procedencia causal de los acontecimientos.
- Incorporar nuevos tipos de efectos sin eludir las validaciones existentes.
- Garantizar la atomicidad de todas las consecuencias de una interacción.

## 4. Advertencia sobre almacenamiento y rendimiento

La implementación actual de estado tipado establece límites de 65.536 entidades registradas, 262.144 propiedades presentes, 64 efectos por transacción y 16 MiB para la sección tipada del guardado.

Representar indiscriminadamente la psicología mediante propiedades individuales podría agotar rápidamente estas capacidades.

Por ejemplo, 10.000 NPC con 32 propiedades psicológicas consumirían 320.000 propiedades, superando el límite actual sin contabilizar otros elementos del universo.

Se propone estudiar en UD-03.05 estructuras compactas y dispersas especializadas para recuerdos, relaciones y reflexiones, integradas en el estado autoritativo y transaccional de CoreRPG.

No crear una entidad independiente por cada recuerdo, matrices completas de relaciones entre personajes ni almacenes autoritativos paralelos.

Cualquier ampliación de límites deberá justificarse mediante pruebas de rendimiento.

## 5. Principios arquitectónicos

- CoreRPG conserva la autoridad sobre la realidad, identidad, memoria, relaciones y efectos.
- HOST coordina las operaciones y la integración con los consumidores.
- Los Content Packs definen las particularidades culturales, psicológicas y sociales de cada universo.
- Unreal Engine y Godot presentan los resultados.
- La IA generativa puede interpretar, conversar y proponer, pero nunca modificar directamente la realidad.
- Los NPC deben poder evolucionar autónomamente sin conexión a Internet, sin modelos de lenguaje y sin presencia del jugador.
- Deben conservarse el determinismo, la persistencia, la portabilidad y la compatibilidad histórica.
- Las relaciones NPC–NPC tendrán la misma importancia estructural que las relaciones NPC–jugador.

## 6. Solicitud al responsable de CoreRPG

Evaluar estas propuestas, coordinarlas con INV-01 y las restantes investigaciones de I+D e incorporarlas a la planificación técnica de UD en las fases correspondientes.

La documentación de I+D deberá utilizarse como referencia para preparar los futuros encargos de implementación a Codex, evitando repetir el trabajo de investigación y diseño.

Especialmente importante: comprobar si alguna de estas necesidades requiere una previsión arquitectónica inmediata en I3, sin introducir funcionalidades que correspondan a fases posteriores.

**Estado: propuesta técnica de I+D pendiente de evaluación y coordinación por CoreRPG.**

No se autoriza mediante este comunicado ninguna modificación del código de producción, de los contratos aprobados, de los pins ni de los oráculos históricos.
