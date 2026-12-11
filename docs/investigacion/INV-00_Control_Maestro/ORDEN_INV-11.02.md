# INV-11.02 — Simulación operativa, ejecución de actividades y escalabilidad de NPC

**Orden de Control Maestro I+D — 11/12/2026. Autorizada por el propietario. Estado: pendiente de investigación.**
**Entrega:** misma rama y PR permanente INV-00; no abrir otra PR de investigación, no fusionar, no autoaprobar. ChatGPT GPT-6.2 Instant, sin Codex ni MSI. Investigación documental, no implementación ni experimentos ejecutados.

## 1. Objetivo

Cerrar la brecha entre la decisión lógica de un NPC y la ejecución física o abstracta de una actividad coherente, persistente y eficiente. CoreRPG debe poder representar a personas que trabajan, cooperan, se desplazan, utilizan recursos, descansan y reaccionan a imprevistos incluso sin jugador ni cámara. Los mismos mecanismos deben servir en Star Trek Legends, Nimrodel, Roma republicana u otros juegos. No investigar de nuevo personalidad, aprendizaje, economía o agenda salvo la frontera imprescindible para ejecutar sus decisiones.

## 2. Lecturas previas obligatorias

- [Registro permanente INV-00](README.md) y [transferencia UD](../../control/ud-roadmap-id-transfer.md).
- [INV-03 RimWorld](../INV-03_RimWorld/01_Informe_tecnico_RimWorld.md): jobs, toils, prioridad, trabajo y RW06/RW09.
- [INV-04 Shadows of Doubt](../INV-04_Shadows_of_Doubt/07_Autonomia_narrativa_y_arquitectura.md): SHD-30/31/32, rutinas y desplazamientos.
- [INV-05 X4](../INV-05_X4_Foundations/05_Ampliacion_final.md): X4-16–19, jerarquía, asignación, interrupciones y recuperación.
- [INV-08 Kenshi](../INV-08_Kenshi/04_Arquitectura_y_validacion.md): trabajo, práctica, recursos y persistencia.
- [INV-09](../INV-09_Estudios_Cientificos/06_Ampliacion_autonomia_social.md), [INV-10 A/B/C](../INV-10_Cognicion/README.md), [INV-11.01](../INV-11_Escalabilidad/INV-11.01/01_Informe_simulacion_temporal.md).
- [Contrato UD-03.04 I0/I1](../../phases/ud-03-04-i0-architecture-and-i1-contract.md) y PR #53: agenda única, causalidad, atomicidad y guardabilidad. Consultar estado vigente; no modificar la PR activa.
- [Star Trek S05 PR #274](https://github.com/robdor80/Videojuego_StarTrek/pull/274), en especial fichas de puestos, turnos, relevos, ING-01–03 y hoja de ruta ING-04–08; consultar última rama, no sólo descripción de PR. [Fichas S01–10](https://github.com/robdor80/Videojuego_StarTrek/blob/main/proyecto/docs/sistemas/FICHAS_S01_S10_FORMALIZADAS_2026-11-19.md), [S11–19](https://github.com/robdor80/Videojuego_StarTrek/blob/main/proyecto/docs/sistemas/FICHAS_S11_S19_FORMALIZADAS_2026-11-19.md), [F12 Living World](https://github.com/robdor80/Videojuego_StarTrek/blob/main/proyecto/docs/roadmap/master/fases/F12/INVESTIGACION_LIVING_WORLD_2026-11-24.md).

## 3. Preguntas de investigación

1. **Actividades ejecutables:** modelar objetivo, método, pasos, condiciones, actor, recurso, duración/progreso, efectos y verificación; distinguir intención, tarea asignada, acción ejecutada y resultado confirmado. Procedimientos declarativos reutilizables por pack, composición pequeña, evitar programar cada NPC a mano.
2. **Asignación de trabajos:** comparar colas de demanda, job boards/blackboards, matching por elegibilidad, habilidades/credenciales, guardia, prioridad, localización, disponibilidad, fatiga, autorización, medios y coste. Distinguir cobertura mínima, titular, suplente, mando efectivo y rol de tarea. Evitar doble asignación, hambre de trabajos, búsqueda global por NPC y cobertura ficticia.
3. **Cooperación:** equipos con roles, dependencias, tiempos de llegada, rendezvous, recursos compartidos, aceptación/orden legítima, sincronización y traspaso. Incidencia conjunta sin doble mando ni duplicar efectos; permitir fallo, espera, retirada y refuerzo.
4. **Espacio y movilidad:** ubicación lógica, grafo de regiones/salas y conexiones, tiempos de tránsito, accesibilidad, puertas, escaleras/ascensores, permisos, capacidad, congestión y destinos alternativos; separar ruta lógica de navegación física. No teletransporte por LOD ni conocimiento omnisciente. Tránsito real aunque no haya representación 3D.
5. **Interacción con objetos y lugares:** puntos de interacción, consolas, herramientas, máquinas, sillas, mobiliario; disponibilidad, ocupación, uso autorizado, requisitos, poses, entrada/salida; distinguir acceso permitido de viabilidad mecánica. No crear un motor de inventario o acceso paralelo.
6. **Reservas:** reutilizar agenda y transacciones Core. Intervalos, exclusividad/capacidad compartida, expiración, arbitraje, deadlock, liberación, cancelación, pérdida de recurso y recuperación. Analizar adquisición ordenada y reservas tardías frente a anticipadas; evitar hold-and-wait sin límite.
7. **Interrupciones:** emergencia, cambio de turno, relevo, necesidad fisiológica, orden superior, avería, pérdida de acceso o destino. Preempción segura, prefijo confirmado, continuación/replanificación, rollback sólo cuando semánticamente legítimo; no duplicar crédito, consumo, reserva ni autoridad. Conectar I1–I4 sin reabrir contratos.
8. **Representación física:** frontera Core / HOST común / adaptador específico / Unreal. Pasar una intención autorizada a movimiento, pose, animación, uso de objeto y feedback observado; el actor gráfico no es fuente autónoma de verdad. Diferenciar resultado de animación, presencia lógica y éxito de operación. Investigar sincronización, puntos de interacción, retargeting/animaciones existentes, fallos de navegación y callbacks duplicados/tardíos. No fabricar assets ni fijar coordenadas.
9. **Simulación fuera de escena y retorno:** comparar actividad detallada, ejecución lógica por etapas, agregación válida. Preservar identidad, localización, tiempos, compromisos, resultados, inventario, aprendizaje y relaciones. Al entrar/salir el jugador, materializar coherentemente, no crear escenas ad hoc; distinguir equivalencia canónica con mismas entradas de aproximación autorizada y declarada.
10. **Escalabilidad:** comparar coste por evento, actor activo, paso, reserva, búsqueda, consulta espacial y representación. Índices locales/dispersos, cachés reconstruibles, presupuestos, actualizaciones selectivas y prioridad de urgencias, no N² ni ticks permanentes. Evaluar 1k/10k/30k NPC lógicos y cientos próximos como escenarios, no capacidad garantizada ni obligación de todos en 3D. Relacionar límites con .04 y coste tipado de PR #53, sin intentar optimizarla en esta investigación.
11. **Persistencia y diagnóstico:** guardar actividad, etapa, progreso, recursos, actor, reservas, causas y resultado; restaurar a mitad de trayecto/acción, reconciliar visual y lógica, revalidar permisos; replay canónico, observador privilegiado para QA separado de información del jugador/NPC. Trazabilidad de por qué se asignó, bloqueó, cambió o completó una tarea.

## 4. Referencias candidatas para contraste externo

Verificar fuentes primarias, documentación y código abierto accesible: RimWorld (histórico/modding, no atribuir algoritmo actual sin evidencia), Dwarf Fortress/DFHack (jobs, labor y ocupación), Shadows of Doubt, Kenshi, X4 y S.T.A.L.K.E.R. A-Life donde aporten novedades. Examinar The Sims (Smart Objects/affordances, comportamiento público frente a código no accesible), Oxygen Not Included, Factorio y otros juegos de gestión únicamente si presentan mecanismos útiles. Comparar task allocation, HTN/procedimientos, behavior trees, blackboards, affordances/Smart Objects, reserva temporal y pathfinding jerárquico, simulación discreta. Para HOST/UE: fuentes oficiales de Epic sobre StateTree, Smart Objects, MassEntity/MassGameplay, Navigation System, AI/Behavior Trees, animation montages y representación/LOD. No presuponer que componentes UE están disponibles, integrados o sean adecuados a nuestra versión; no seleccionar por prestigio. Cotejar licencias y madurez sólo si se propone reutilización real. Citar enlaces, fecha, alcance y limitaciones; distinguir D/I/H/P. No repetir INV-10 sobre inteligencia general ni copiar código propietario.

## 5. Verticales y casos de prueba candidatos (documentales)

- Star Trek: ingeniero recibe avería, verifica competencia, recoge herramientas, se desplaza por ruta permitida (incluido turboascensor), diagnostica, repara con medios reales, prueba, informa, adquiere experiencia acreditada, vuelve a su puesto; jugador puede encontrarlo durante actividad real. Interrupción por daños graves, relevo y restitución. Dos equipos solicitan misma herramienta; puerta averiada aun con autorización. No crear NPC sólo al acercarse jugador.
- Guardia de puente: cobertura crítica, ausencia breve vs baja de resto de guardia, sustituto técnico habilitado frente a titular y mando, relevo efectivo, descanso y tiempos de tránsito.
- Vida cotidiana: ir a comer, tocar piano, reunión de club y retorno a guardia; reservas reales y participación voluntaria.
- Nimrodel: herrero fabrica espada con materiales, taller, ayudante y pedido; interrupción y sustitución.
- Roma republicana: equipo de mantenimiento de acueducto, artesano reparando carro o relevo de centinelas; misma maquinaria genérica, reglas distintas.
- Guardar/cargar en tránsito, etapa de trabajo y tras efecto confirmado; cambio de representación sin pérdida ni doble efecto; emergencia simultánea y recurso ocupado; comparar coste y calidad con baseline simple.
- Consolidar con P01–P24 de UD-03.04, E01–E64 INV-09, X1–X4 INV-10, protocolos previos INV-03/04/05/08/11.01 y F12 donde correspondan. No crear decenas de experimentos redundantes; proponer un conjunto mínimo y umbrales a ratificar, sin ejecución ni cifras inventadas.

## 6. Transferencia candidata (no normativa)

| Destino existente | Aporte a evaluar |
|---|---|
| UD-03.04 I2–I4 | Sólo contrastar fronteras de tiempo, urgencias, causalidad, reservas y continuidad; elevar incompatibilidades, no ampliar automáticamente |
| UD-03.06 I2 | Actividades, procedimientos, movimiento lógico, ocupación, interacción y pasos verificados |
| UD-03.06 I3 | Asignación, equipos, cualificaciones, turnos, relevos y coordinación |
| UD-03.06 I6/I7 | Iniciativa, interrupciones, replanificación y recuperación |
| UD-03.07 I3/I4 | Escala, índices, fidelidad selectiva y persistencia |
| UD-03.08 | Verticales integradas multiproyecto y equivalencia/validación |
| HOST común/específico | Adaptación, ejecución visual y reconciliación; UI, animaciones, navegación física y recursos del juego |
| Content Pack | Definiciones de puestos, tareas, procedimientos, lugares, herramientas y reglas de dominio |

No nuevas fases ni incrementos por defecto; registrar decisiones de coste, dependencias, pruebas, prioridad y condiciones de adopción en el mapa tras auditoría. Innovación tecnológica autónoma se conserva como candidato posterior tras ING-04; no desplazarla ni investigar de nuevo por anticipado. INV-14 fisiología, INV-12 híbrida e INV-13 comparativa quedan reservadas.

## 7. Entrega exigida

Publicar en `docs/investigacion/INV-11_Escalabilidad/INV-11.02/` de la **misma rama permanente**: README/índice, informe técnico profundo con fuentes, comparación de alternativas y límites, propuesta mínima y ampliaciones, tabla de transferencia, escenarios/criterios de prueba no ejecutados. Documentar lo que ya está cubierto, lo novedoso, lo diferido y lo descartado con motivos. Proponer un flujo mínimo verificable con pocas actividades profesionales y cotidianas antes de generalizar. Actualizar [INV-00](README.md) con estado, enlaces, SHA candidato y resumen, y descripción de PR permanente con entrega. Mantener Draft, elevar a Control Maestro I+D para auditoría. No tocar código, contratos, pins, certificaciones, PR #53, S05 ni main; no iniciar otra INV. No usar Codex ni MSI. 
