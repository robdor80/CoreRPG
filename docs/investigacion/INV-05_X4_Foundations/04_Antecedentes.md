# Antecedentes de INV-05
Registro histórico de las respuestas iniciales de la conversación, convertido a Markdown. No se han identificado archivos independientes originales. Las visualizaciones interactivas se expresan en texto; no se certifica identidad byte a byte con la conversación. La numeración histórica INV-04 se conserva aquí. Las afirmaciones iniciales quedan matizadas por el informe ampliado.
## INV-04 — Investigación técnica de X4: Foundations
Autorizada · Iniciada. Fecha de inicio: 1 de diciembre de 2026. Repositorio: robdor80/CoreRPG. Responsable: I+D — CoreRPG y Universos Dinámicos. Modalidad: ChatGPT Instant, sin Codex. Alcance: investigación, diseño técnico, experimentación teórica y publicación documental.
### 1. Enfoque estratégico
Considero que X4: Foundations puede ser una de las investigaciones más importantes para nuestro Universo Dinámico, porque complementa directamente las anteriores.
| Investigación | Aportación principal a CoreRPG |
|---|---|
| INV-01 — Dwarf Fortress | Historia, sociedad y narrativa emergente. |
| INV-02 — Stanford y Google | Cognición, memoria y planificación individual. |
| INV-03 — RimWorld | Psicología, necesidades y comportamiento autónomo. |
| INV-04 — X4: Foundations | Economía, logística, facciones y evolución del universo. |
| INV-11.01 | Eficiencia computacional y continuidad temporal. |
Hasta ahora hemos centrado buena parte de la investigación en cómo conseguir que los personajes tengan vida propia. Con X4 estudiaremos cómo conseguir que también la tenga el universo que los rodea.
La finalidad no es copiar X4, sino extraer sus mejores mecanismos y combinarlos con los descubrimientos anteriores dentro de una única arquitectura genérica.
### 2. Modelo conceptual que investigaremos
[Gráfico convertido a texto: Recursos naturales → Extracción → Producción → Comercio y logística → Infraestructuras → Consumo y pérdidas → Recursos naturales. Centro: Facciones y NPC, decisiones autónomas, necesidades y objetivos. Ciclo económico persistente. Modelo conceptual inicial para CoreRPG, no representación verificada del código interno de X4.]
Imaginemos que una facción pierde varios cargueros. Esa pérdida podría provocar escasez de materiales, retrasos en los astilleros, incremento de precios, nuevas rutas comerciales, solicitudes de escolta y decisiones estratégicas de otras facciones.
Todo ello debería poder suceder sin que el jugador intervenga, e incluso sin que llegue a enterarse.
Ese encadenamiento de causas y consecuencias es precisamente lo que queremos investigar.
### 3. Primer descubrimiento técnico confirmado
X4-01 — Separación entre dirección global y comportamiento individual.
La documentación técnica revela dos sistemas de scripting diferenciados:
- Mission Director (MD): sistema de reglas, acontecimientos, condiciones y acciones de alcance global.
- AI Scripts: comportamiento de entidades individuales y ejecución de órdenes.
- Blackboard y señales: mecanismos para compartir información y activar comportamientos entre componentes.
Los dos primeros emplean XML, mientras que la interfaz utiliza Lua. La comunicación puede realizarse mediante acontecimientos, señales dirigidas a objetos y variables asociadas a entidades.
Esto apunta a una separación especialmente interesante para CoreRPG: una facción puede decidir qué necesita conseguir, mientras que sus miembros deciden cómo ejecutar las órdenes recibidas.
Propuesta inicial: estudiar la integración de esta separación mediante los mecanismos existentes de CoreRPG, evitando crear otro motor de simulación independiente.
Fuentes iniciales:
- https://wiki.egosoft.com/X%20Rebirth%20Wiki/Modding%20support/Mission%20Director%20Guide/
- https://wiki.egosoft.com/X4%20Foundations%20Wiki/Modding%20Support/UI%20Modding%20support/Talking%20with%20MD%20and%20AI%20scripts/
- https://chemodun.github.io/x4/modding-support/scripting-md-libraries-map/
### 4. Programa de investigación
Propongo dividir internamente INV-04 en doce bloques, todos ellos dentro de esta misma conversación.
| Bloque | Investigación | Prioridad |
|---|---|---|
| X4-A | Arquitectura interna y scripting | Crítica |
| X4-B | Generación y estructura del universo | Alta |
| X4-C | Economía y conservación de recursos | Crítica |
| X4-D | Producción y cadenas de suministro | Crítica |
| X4-E | Transporte, comercio y logística | Crítica |
| X4-F | IA, órdenes y actividades autónomas | Crítica |
| X4-G | Facciones, estrategia y territorio | Alta |
| X4-H | Simulación IS/OOS y niveles de detalle | Crítica |
| X4-I | Misiones emergentes y acontecimientos | Alta |
| X4-J | Prevención de colapsos sistémicos | Crítica |
| X4-K | Persistencia, rendimiento y escalabilidad | Crítica |
| X4-L | Transferencia tecnológica a CoreRPG | Crítica |
### 5. Banco experimental previsto
Estudiaremos cuatro escalas, distinguiendo entidades persistentes de entidades que requieren procesamiento activo.
[Gráfico: 1.000 validación funcional; 10.000 carga intermedia; 30.000 universo extenso; 100.000 escalabilidad avanzada. Escenarios propuestos. No representan resultados de rendimiento obtenidos.]
Las pruebas deberán medir CPU, memoria, determinismo, coherencia económica, continuidad de actividades, recuperación de partidas y comportamiento ante acontecimientos inesperados.
También será especialmente importante comprobar si un universo puede sobrevivir durante 365 y 730 días simulados sin intervención del jugador, ampliando la metodología de certificación histórica que ya utilizamos en CoreRPG.
### 6. Documentación permanente prevista
Estructura propuesta INV-04_X4_Foundations/: README.md, 01_Informe_tecnico_integral.md, 02_Fuentes_y_evidencias.md, 03_Catalogo_de_descubrimientos.md, 04_Algoritmos_y_estructuras.md, 05_Diseno_implementable_CoreRPG.md, 06_Protocolos_experimentales.md, 07_Comparativa_investigaciones.md, 08_Prompts_Codex_por_fase.md, 09_Conclusiones_y_transferencia.md.
Esta estructura es una decisión organizativa provisional que podrá ampliarse según los descubrimientos obtenidos.
### 7. Estado de control
Autorización concedida; planificación y consulta inicial realizadas; investigación técnica exhaustiva iniciada; auditoría repositorio, contraste INV-01/02/03/11.01, diseño definitivo, archivo GitHub y PR pendientes; fusión no autorizada.
Limitaciones actuales: todavía no he inspeccionado los scripts originales del juego ni contrastado los descubrimientos con el código vigente de CoreRPG. Tampoco he ejecutado pruebas ni publicado archivos en GitHub. No atribuiré al motor interno de Egosoft algoritmos que no podamos demostrar.
En términos sencillos: esta investigación pretende conseguir que nuestro universo no sea un escenario en el que viven los personajes, sino un sistema vivo en sí mismo. Que produzca, comercie, construya, prospere, entre en crisis, se recupere y genere oportunidades y conflictos de manera autónoma.
INV-04 queda iniciada en esta conversación. Mantendremos la investigación dentro de I+D, sin Codex, sin modificar código funcional y sin fusionar ninguna PR. No necesitarás abrir conversaciones adicionales para sus subfases.
## Corrección y ampliación — INV-05
Queda corregida oficialmente la numeración: INV-04 Shadows of Doubt; INV-05 X4: Foundations. La investigación anterior se conserva íntegramente. La ruta definitiva de publicación será docs/investigacion/INV-05_X4_Foundations/.
Prioridades de ampliación: simulación distante (mantener entidades individualizadas sin procesarlas continuamente); economía autónoma (conservar recursos y generar necesidades económicas reales); logística (coordinar producción, transporte, reservas y entregas); jerarquías organizativas (conectar decisiones estratégicas con actividades individuales); estabilidad sistémica (detectar y resolver bloqueos sin recurrir indiscriminadamente a acontecimientos artificiales).
El criterio será aprovechar lo que funciona en X4, identificar sus limitaciones y diseñar alternativas superiores cuando sea viable.
Antes de avanzar hacia UD-03.04, considero prioritario estudiar estas propuestas:
| ID | Propuesta para CoreRPG |
|---|---|
| X4-P01 | Un único estado persistente, independiente del nivel de detalle de simulación. |
| X4-P02 | Reservas de recursos y transferencias mediante transacciones atómicas. |
| X4-P03 | Actividades persistentes con etapas, compromisos y vencimientos. |
| X4-P04 | Generación de demanda económica a partir del estado real del universo. |
| X4-P05 | Planificación jerárquica de organizaciones y entidades individuales. |
| X4-P06 | Detección de bloqueos mediante grafos de dependencias. |
| X4-P07 | Generación de misiones vinculadas a necesidades verificables. |
| X4-P08 | Simulación selectiva coordinada con INV-11.01. |
Son propuestas iniciales propias, no descubrimientos certificados sobre la implementación interna de X4.
Para la siguiente etapa recomiendo ChatGPT con razonamiento medio, exclusivamente para el análisis técnico y arquitectónico.
El beneficio esperado es significativo: debemos contrastar múltiples investigaciones, examinar contratos y código real de CoreRPG, diseñar algoritmos compatibles y detectar decisiones difíciles de revertir.
No considero necesario utilizar Codex todavía.
Estado: corrección, conservación del trabajo anterior en la conversación y prioridades completadas; investigación ampliada, auditoría, publicación, PR y revisión pendientes.
He identificado las operaciones disponibles para trabajar con GitHub, pero todavía no he creado ninguna rama, publicado documentos ni abierto una PR. No se ha modificado código funcional.
Solicito autorización para utilizar razonamiento medio en la siguiente etapa. La investigación permanecerá abierta hasta completar la publicación, verificar su integridad y recibir la aprobación de la dirección técnica.
