# INV-00 — Control Maestro permanente de I+D de CoreRPG

**Fecha de apertura del registro operativo: 11/12/2026. Mandato del propietario.** Este expediente vivo y su PR permanente constituyen el punto de consulta y entrega compartido de todas las conversaciones I+D, desde INV-00 hasta INV-15 y sucesivas. El controlador general de I+D dirige prioridades, audita fuentes y resultados, decide incorporaciones y mantiene trazabilidad. Cada conversación investigadora lee este expediente, desarrolla su encargo y publica resultados en la misma rama/PR; no se autoaprueba.

La versión viva es la [PR permanente #57](https://github.com/robdor80/CoreRPG/pull/57); si se consulta este archivo desde main, es una instantánea histórica y prevalece la versión viva para nuevos encargos.

## 1. Fuente de verdad y procedimiento

- Originales, informes, ampliaciones, fuentes, experimentos y evidencias históricas permanecen en la biblioteca `docs/investigacion/`, ya incorporada a esta rama desde main. Este índice da acceso a los archivos íntegros, no los sustituye por resúmenes ni los copia innecesariamente.
- Autoridad oficial de planificación: [Control maestro UD/I+D](../../control/ud-id-control-maestro.md) y [Mapa de transferencia](../../control/ud-roadmap-id-transfer.md). El contenido nuevo de esta PR es investigación/propuesta hasta dictamen e incorporación oficial; la PR permanente queda abierta en Draft. Cuando una investigación se ratifique, trasladar sólo sus documentos y decisiones a main mediante una entrega separada, con auditoría y CI, sin cerrar la PR permanente. Conciliar su rama con main preservando informes activos; no arrastrar código ni alterar puertas.
- Consultar antes de trabajar: índice, orden vigente, originales relevantes, [Sistemas Star Trek #274](https://github.com/robdor80/Videojuego_StarTrek/pull/274) y [control de sistemas](https://github.com/robdor80/Videojuego_StarTrek/blob/main/sistemas/catalogo_sistemas/CONTROL_MAESTRO.md). Las conversaciones comparten GitHub, no memoria automática.
- Una investigación activa cada vez. Actualizar índice/estado, orden, informe, fuentes, transferencias candidatas y resultado de auditoría en esta rama. No fusionar la PR permanente ni iniciar otra investigación por cuenta propia.
- Diferenciar evidencia documentada, inferencia, hipótesis y propuesta. No certificar experimentos, rendimiento ni implementación sin evidencias. No abrir nuevas fases UD por inercia. Reutilizar protocolos, no duplicar motores. ChatGPT para I+D; Codex Cloud/MSI únicamente cuando dirección autorice ejecución.
- Mantener CoreRPG/UD multiproyecto, modular y autoritativo; Content Packs contienen reglas y contenido específico; HOST general reutilizable y adaptadores de cada juego proyectan e integran. Objetivo futuro CoreRPG Platform: instalación compartida del motor/HOST, paquetes de juegos separados, launcher/instalador con releases GitHub y almacenamiento pesado desacoplado (TeraBox candidato, integración sin validar). Sin fase nueva de empaquetado.
- Solidez antes que velocidad. Priorizar tripulación y personajes recurrentes con profundidad; población lejana por fidelidad selectiva, sin alterar verdad por cámara. No obligar 30k NPC a deliberación continua; escala a medir, no garantía.

## 2. Inventario histórico completo por investigación

[Índice de biblioteca preexistente](../README.md). Enlaces relativos a los originales en esta misma rama y PR históricas para recuperar cada entrega. Las listas de archivos se obtienen del historial de PR; no constituyen una nueva auditoría de contenido de cada fuente ni de todos los archivos del repositorio.

### INV-01 — Dwarf Fortress / DFHack

Archivada y evaluada; simulación social, identidad, aptitudes, necesidades, vínculos e historia; laboratorio de referencia histórico, no certificación del motor.

Histórico: [#21](https://github.com/robdor80/CoreRPG/pull/21), [#22](https://github.com/robdor80/CoreRPG/pull/22).

- [INV-01_Dwarf_Fortress/INV-01.01_DFHack_2026-11-30.md](../INV-01_Dwarf_Fortress/INV-01.01_DFHack_2026-11-30.md)
- [INV-01_Dwarf_Fortress/INV-01.02_laboratorio/resultados.txt](../INV-01_Dwarf_Fortress/INV-01.02_laboratorio/resultados.txt)
- [INV-01_Dwarf_Fortress/INV-01.02_laboratorio/social_reference.py](../INV-01_Dwarf_Fortress/INV-01.02_laboratorio/social_reference.py)
- [INV-01_Dwarf_Fortress/INV-01.02_laboratorio/test_social_reference.py](../INV-01_Dwarf_Fortress/INV-01.02_laboratorio/test_social_reference.py)
- [INV-01_Dwarf_Fortress/INV-01_Dwarf_Fortress_2026-11-30.md](../INV-01_Dwarf_Fortress/INV-01_Dwarf_Fortress_2026-11-30.md)
- [INV-01_Dwarf_Fortress/INV-01_Dwarf_Fortress_Informe_Ampliado_2026-11-30.md](../INV-01_Dwarf_Fortress/INV-01_Dwarf_Fortress_Informe_Ampliado_2026-11-30.md)
- [INV-01_Dwarf_Fortress/README.md](../INV-01_Dwarf_Fortress/README.md)

### INV-02 — Stanford/Google Generative Agents

Archivada; memoria episódica y semántica, percepción, reflexión, creencias parciales, objetivos y LLM opcional; transferencias a .05/.06 y HOST.

Histórico: [#22](https://github.com/robdor80/CoreRPG/pull/22), [#23](https://github.com/robdor80/CoreRPG/pull/23).

- [INV-02_Stanford_Google/01_Informe_original_conversacion.md](../INV-02_Stanford_Google/01_Informe_original_conversacion.md)
- [INV-02_Stanford_Google/02_Transferencia_fragmentos_originales.md](../INV-02_Stanford_Google/02_Transferencia_fragmentos_originales.md)
- [INV-02_Stanford_Google/03_Comunicado_tecnico_CoreRPG.md](../INV-02_Stanford_Google/03_Comunicado_tecnico_CoreRPG.md)
- [INV-02_Stanford_Google/INV-02_Diseno_implementable_Cognicion_CoreRPG_v1.md](../INV-02_Stanford_Google/INV-02_Diseno_implementable_Cognicion_CoreRPG_v1.md)
- [INV-02_Stanford_Google/INV-02_Prompts_Codex_por_fase_v1.md](../INV-02_Stanford_Google/INV-02_Prompts_Codex_por_fase_v1.md)
- [INV-02_Stanford_Google/README.md](../INV-02_Stanford_Google/README.md)

### INV-03 — RimWorld

Evaluada; trabajos, necesidades, prioridades, jobs/toils y simulación selectiva; RW06/RW09 transferidos a INV-11.01.

Histórico: [#24](https://github.com/robdor80/CoreRPG/pull/24).

- [INV-03_RimWorld/01_Informe_tecnico_RimWorld.md](../INV-03_RimWorld/01_Informe_tecnico_RimWorld.md)
- [INV-03_RimWorld/README.md](../INV-03_RimWorld/README.md)

### INV-04 — Shadows of Doubt

Archivada; generación de población, rutinas, evidencia situada, desplazamientos, carrera y narrativa emergente; SHD-30/31/32 relevantes para ejecución.

Histórico: [#31](https://github.com/robdor80/CoreRPG/pull/31), [#32](https://github.com/robdor80/CoreRPG/pull/32).

- [INV-04_Shadows_of_Doubt/01_Informe_tecnico.md](../INV-04_Shadows_of_Doubt/01_Informe_tecnico.md)
- [INV-04_Shadows_of_Doubt/02_Fuentes.md](../INV-04_Shadows_of_Doubt/02_Fuentes.md)
- [INV-04_Shadows_of_Doubt/03_Diseno_y_experimentos.md](../INV-04_Shadows_of_Doubt/03_Diseno_y_experimentos.md)
- [INV-04_Shadows_of_Doubt/04_Ampliacion_fuentes_y_formatos.md](../INV-04_Shadows_of_Doubt/04_Ampliacion_fuentes_y_formatos.md)
- [INV-04_Shadows_of_Doubt/05_Personalidad_y_generacion_social.md](../INV-04_Shadows_of_Doubt/05_Personalidad_y_generacion_social.md)
- [INV-04_Shadows_of_Doubt/06_Relaciones_percepcion_y_comunicacion.md](../INV-04_Shadows_of_Doubt/06_Relaciones_percepcion_y_comunicacion.md)
- [INV-04_Shadows_of_Doubt/07_Autonomia_narrativa_y_arquitectura.md](../INV-04_Shadows_of_Doubt/07_Autonomia_narrativa_y_arquitectura.md)
- [INV-04_Shadows_of_Doubt/08_Puertas_y_protocolos_de_certificacion.md](../INV-04_Shadows_of_Doubt/08_Puertas_y_protocolos_de_certificacion.md)
- [INV-04_Shadows_of_Doubt/README.md](../INV-04_Shadows_of_Doubt/README.md)

### INV-05 — X4: Foundations

Archivada; economía, logística, jerarquía, objetivos, traspaso de actividades, simulación fuera de escena y conservación de recursos; X4-16–19 relevantes para ejecución.

Histórico: [#28](https://github.com/robdor80/CoreRPG/pull/28), [#30](https://github.com/robdor80/CoreRPG/pull/30).

- [INV-05_X4_Foundations/01_Informe_tecnico.md](../INV-05_X4_Foundations/01_Informe_tecnico.md)
- [INV-05_X4_Foundations/02_Fuentes.md](../INV-05_X4_Foundations/02_Fuentes.md)
- [INV-05_X4_Foundations/03_Diseno_y_experimentos.md](../INV-05_X4_Foundations/03_Diseno_y_experimentos.md)
- [INV-05_X4_Foundations/04_Antecedentes.md](../INV-05_X4_Foundations/04_Antecedentes.md)
- [INV-05_X4_Foundations/05_Ampliacion_final.md](../INV-05_X4_Foundations/05_Ampliacion_final.md)
- [INV-05_X4_Foundations/README.md](../INV-05_X4_Foundations/README.md)

### INV-06 — Crusader Kings III

Archivada; personalidad, organizaciones, política, relaciones y ciclo vital; herencia sólo donde sea útil; procedencia y rendimiento.

Histórico: [#37](https://github.com/robdor80/CoreRPG/pull/37).

- [INV-06_Crusader_Kings_III/01_Informe_integral.md](../INV-06_Crusader_Kings_III/01_Informe_integral.md)
- [INV-06_Crusader_Kings_III/02_Fuentes_evidencia.md](../INV-06_Crusader_Kings_III/02_Fuentes_evidencia.md)
- [INV-06_Crusader_Kings_III/03_Arquitectura_y_algoritmos.md](../INV-06_Crusader_Kings_III/03_Arquitectura_y_algoritmos.md)
- [INV-06_Crusader_Kings_III/04_Contraste_CoreRPG.md](../INV-06_Crusader_Kings_III/04_Contraste_CoreRPG.md)
- [INV-06_Crusader_Kings_III/05_Fichas_transferencia.md](../INV-06_Crusader_Kings_III/05_Fichas_transferencia.md)
- [INV-06_Crusader_Kings_III/06_Experimentos_riesgos_decisiones.md](../INV-06_Crusader_Kings_III/06_Experimentos_riesgos_decisiones.md)
- [INV-06_Crusader_Kings_III/07_Ampliacion_exhaustiva.md](../INV-06_Crusader_Kings_III/07_Ampliacion_exhaustiva.md)
- [INV-06_Crusader_Kings_III/08_Rendimiento_CK16_CK17_CK18.md](../INV-06_Crusader_Kings_III/08_Rendimiento_CK16_CK17_CK18.md)
- [INV-06_Crusader_Kings_III/09_Definiciones_modding_y_procedencia.md](../INV-06_Crusader_Kings_III/09_Definiciones_modding_y_procedencia.md)
- [INV-06_Crusader_Kings_III/10_Diferencias_sinergias_y_puertas.md](../INV-06_Crusader_Kings_III/10_Diferencias_sinergias_y_puertas.md)
- [INV-06_Crusader_Kings_III/README.md](../INV-06_Crusader_Kings_III/README.md)

### INV-07 — Caves of Qud

Cerrada documentalmente; identidad y mundo procedural, hechos y continuidad; #42 cerrada por sustitución de control, no pérdida documental; 25 protocolos pendientes.

Histórico: [#40](https://github.com/robdor80/CoreRPG/pull/40), [#42](https://github.com/robdor80/CoreRPG/pull/42).

- [INV-07_Caves_of_Qud/01_Informe_tecnico.md](../INV-07_Caves_of_Qud/01_Informe_tecnico.md)
- [INV-07_Caves_of_Qud/02_Fuentes.md](../INV-07_Caves_of_Qud/02_Fuentes.md)
- [INV-07_Caves_of_Qud/03_Fichas_CQ01_CQ24.md](../INV-07_Caves_of_Qud/03_Fichas_CQ01_CQ24.md)
- [INV-07_Caves_of_Qud/04_Diseno_transferencia_experimentos.md](../INV-07_Caves_of_Qud/04_Diseno_transferencia_experimentos.md)
- [INV-07_Caves_of_Qud/README.md](../INV-07_Caves_of_Qud/README.md)

### INV-08 — Kenshi

Archivada; aprendizaje por práctica acreditada, trabajo, autonomía, recursos, interrupciones y salud; reutilizar K01–K26 donde proceda.

Histórico: [#43](https://github.com/robdor80/CoreRPG/pull/43).

- [INV-08_Kenshi/01_Informe_tecnico.md](../INV-08_Kenshi/01_Informe_tecnico.md)
- [INV-08_Kenshi/02_Fuentes.md](../INV-08_Kenshi/02_Fuentes.md)
- [INV-08_Kenshi/03_Fichas_KE01_KE26.md](../INV-08_Kenshi/03_Fichas_KE01_KE26.md)
- [INV-08_Kenshi/04_Arquitectura_y_validacion.md](../INV-08_Kenshi/04_Arquitectura_y_validacion.md)
- [INV-08_Kenshi/README.md](../INV-08_Kenshi/README.md)

### INV-09 — Estudios científicos del comportamiento

Investigación narrativa completada; 76 referencias, 64 fichas y E01–E64 pendientes; #45 cerrada por sustitución documental íntegra, conservar histórico.

Histórico: [#45](https://github.com/robdor80/CoreRPG/pull/45).

- [INV-09_Estudios_Cientificos/01_Informe_tecnico.md](../INV-09_Estudios_Cientificos/01_Informe_tecnico.md)
- [INV-09_Estudios_Cientificos/02_Fuentes_cientificas.md](../INV-09_Estudios_Cientificos/02_Fuentes_cientificas.md)
- [INV-09_Estudios_Cientificos/03_Fichas_SC01_SC32.md](../INV-09_Estudios_Cientificos/03_Fichas_SC01_SC32.md)
- [INV-09_Estudios_Cientificos/04_Transferencia_y_validacion.md](../INV-09_Estudios_Cientificos/04_Transferencia_y_validacion.md)
- [INV-09_Estudios_Cientificos/05_Ampliacion_fuentes_S39_S76.md](../INV-09_Estudios_Cientificos/05_Ampliacion_fuentes_S39_S76.md)
- [INV-09_Estudios_Cientificos/06_Ampliacion_autonomia_social.md](../INV-09_Estudios_Cientificos/06_Ampliacion_autonomia_social.md)
- [INV-09_Estudios_Cientificos/07_Fichas_SC33_SC64.md](../INV-09_Estudios_Cientificos/07_Fichas_SC33_SC64.md)
- [INV-09_Estudios_Cientificos/08_Arquitectura_observador_validacion.md](../INV-09_Estudios_Cientificos/08_Arquitectura_observador_validacion.md)
- [INV-09_Estudios_Cientificos/README.md](../INV-09_Estudios_Cientificos/README.md)

### INV-10 — Personalidad, inteligencia, aprendizaje, aficiones y comunidades

Cerrada documentalmente el 09/12/2026; #55 fusionada a5512888629e44672211d55168bcc18035e79297; CI posfusión PASS 48404718131; cinco documentos y X1–X4 no ejecutados.

Histórico: [#55](https://github.com/robdor80/CoreRPG/pull/55).

- [INV-10-personalidad-identidad-conducta.md](../INV-10-personalidad-identidad-conducta.md)
- [INV-10_Cognicion/01_Arquitectura_inteligencia_aprendizaje.md](../INV-10_Cognicion/01_Arquitectura_inteligencia_aprendizaje.md)
- [INV-10_Cognicion/02_Transferencia_fuentes_y_validacion.md](../INV-10_Cognicion/02_Transferencia_fuentes_y_validacion.md)
- [INV-10_Cognicion/03_Aficiones_intereses_comunidades.md](../INV-10_Cognicion/03_Aficiones_intereses_comunidades.md)
- [INV-10_Cognicion/README.md](../INV-10_Cognicion/README.md)

### INV-11.01 — Simulación temporal eficiente

Archivada; agenda única, integración diferida, invalidación causal, equivalencia, urgencias, presupuestos y persistencia; experimentos pendientes.

Histórico: [#26](https://github.com/robdor80/CoreRPG/pull/26).

- [INV-11_Escalabilidad/INV-11.01/01_Informe_simulacion_temporal.md](../INV-11_Escalabilidad/INV-11.01/01_Informe_simulacion_temporal.md)
- [INV-11_Escalabilidad/INV-11.01/README.md](../INV-11_Escalabilidad/INV-11.01/README.md)

### INV-11.02 — Simulación operativa, ejecución de actividades y escalabilidad de NPC

**CERRADA DOCUMENTALMENTE el 11/12/2026; auditoría favorable y transferencia oficial fusionada en PR #58.** [Dictamen de Control Maestro](../INV-11_Escalabilidad/INV-11.02/04_Dictamen_Control_Maestro.md). [Orden completa](ORDEN_INV-11.02.md) · [Índice INV-11.02](../INV-11_Escalabilidad/INV-11.02/README.md) · [Informe OP01–OP11](../INV-11_Escalabilidad/INV-11.02/01_Informe_tecnico.md) · [21 referencias](../INV-11_Escalabilidad/INV-11.02/02_Fuentes_y_contraste.md) · [Transferencia y cinco familias de escenarios](../INV-11_Escalabilidad/INV-11.02/03_Transferencia_y_validacion.md). Candidato de contenido técnico `e065fb819545a9c9de03e8dd182d43f28d103da9`. Procedimientos, asignación por demanda, cobertura efectiva, equipos, tránsito, affordances, reservas, preempción, proyección HOST, escala y persistencia. Sin pruebas ejecutadas ni cambios de producción. No sustituye INV-11.01. No iniciar otra INV hasta orden.

### INV-15 — Descubrimiento científico, investigación e innovación tecnológica autónoma de NPC

**CERRADA DOCUMENTALMENTE el 11/12/2026; transferencia oficial fusionada en PR #59.** [Orden](ORDEN_INV-15.md) · [Informe inicial](../INV-15_Innovacion_Autonoma/README.md) · [Ampliación](../INV-15_Innovacion_Autonoma/01_Ampliacion_tecnica.md) · [Conciliación B06/Core](../INV-15_Innovacion_Autonoma/02_Conciliacion_B06_y_fuentes.md) · [Fixture modular](../INV-15_Innovacion_Autonoma/04_Fixture_invencion_modular.md) · [Matriz de viabilidad y A1–A12](../INV-15_Innovacion_Autonoma/05_Matriz_viabilidad_Core_y_oraculos.md) · [Dictamen final](../INV-15_Innovacion_Autonoma/06_Dictamen_final_Control_Maestro.md).
Candidato auditado `103b0dea453fc3184825b8c55e073e189bb31a69`. MVP de experimentos/recetas verificables, oportunidades, hipótesis, evidencia, colaboración, proyectos y recursos; recombinación modular acotada condicionada a vertical y beneficio. Reutiliza INV-10, INV-11.02, LORE-02 D y B06 (18/18 COMPLETE_REFERENCE, sin runtime). Transferir a .05/.06/.07/.08/HOST/pack; .04 sólo fronteras genéricas. Mantener doble autorización Capitán/Flota y reformas en astillero. A1–A12 no ejecutados; sin nuevas fases, código, contratos, Codex/MSI. No iniciar otra INV sin orden.

### Reservas posteriores (no abrir ahora)

- INV-11 general: optimización integral y escalabilidad, continuará por subinvestigaciones focalizadas; persistencia segmentada/incremental antes de .07.
- INV-12: arquitecturas híbridas C++/IA, pendiente.
- INV-13: comparativa global, consolidación continua por puertas.
- INV-14/14.01: fisiología persistente, gestación y permisos institucionales; [plan original](../INV-14_Fisiologia_Persistente/README.md), [#36](https://github.com/robdor80/CoreRPG/pull/36) cerrada por sustitución documental. Investigación científica y protocolos pendientes; no declararla finalizada.
- Diplomacia/instituciones y narrativa emergente: líneas candidatas, no encargos. INV-15 autorizada por separado arriba.

## 3. Mapa transversal de cobertura y carencias (dictamen 11/12/2026)

| Área | Cobertura documental | Decisión |
|---|---|---|
| Identidad, personalidad, inteligencia, memoria, aprendizaje | INV01/02/06/08/09/10 | Base amplia; validar en .05/.06, no repetir |
| Relaciones, aficiones, vida social | INV02/04/09/10 y F12 Living World | Base amplia; .05/.06 |
| Economía, logística, instituciones y narrativa | INV04/05/06/07/08 | Base amplia, no implementación certificada |
| Trabajo, ejecución de actividades, cooperación, desplazamiento y recursos | INV03/04/05/08/09/10/11.01 | INV-11.02 auditada y seleccionada; implementación pendiente |
| Escala, fuera de escena, continuidad y persistencia | INV11.01 y trabajos anteriores | Profundizar selectivamente en ejecución, no sustituir agenda; persistencia integral futura |
| Investigación tecnológica autónoma | S05 ING-04 en #274; INV10 da cimientos cognitivos | INV-15 cerrada documentalmente; transferencia #59 fusionada |
| Fisiología | INV14/14.01 planificada | No anticipar |

S05: puente de Valhalla 8 estaciones y 48 rotatorios; subtotal Ingeniería 258 hasta ING-04A (+0 de servicio provisional), 264 tras ING-04B (+6 I+D dedicada ratificadas, 258 fuera del puente, 6 incluidos en 48); no plantilla definitiva; ING-05 autorizado. Puesto, cualificación, mando efectivo, disponibilidad, horario, reservas, emergencia y función no equivalen. S05 define contenido, UD ejecuta mecanismos genéricos, HOST adapta y Unreal representa. S12 rutas/espacio, S18 acceso, S16 ocio, S15 objetos, S06 relaciones, S17 minijuegos, F04/F05/F11 cadena de mando y formación. S21 datos de nombres cerrados, generador pendiente de traspaso CoreRPG #56. Catálogo S01–S21 no certificado funcionalmente por su control. [Fichas S01–S10](https://github.com/robdor80/Videojuego_StarTrek/blob/main/proyecto/docs/sistemas/FICHAS_S01_S10_FORMALIZADAS_2026-11-19.md) · [S11–S19](https://github.com/robdor80/Videojuego_StarTrek/blob/main/proyecto/docs/sistemas/FICHAS_S11_S19_FORMALIZADAS_2026-11-19.md) · [Matriz](https://github.com/robdor80/Videojuego_StarTrek/blob/main/proyecto/docs/sistemas/MATRIZ_TRANSVERSAL_Y_PENDIENTES_S01_S19_2026-11-19.md) · [F12 Living World](https://github.com/robdor80/Videojuego_StarTrek/blob/main/proyecto/docs/roadmap/master/fases/F12/INVESTIGACION_LIVING_WORLD_2026-11-24.md).

## 4. Registro de entregas y auditoría

| Fecha | Hito | Estado |
|---|---|---|
| 09/12/2026 | INV-10, #55 | Cerrada documentalmente, transferencia oficial; experimentos pendientes |
| 11/12/2026 | INV-00, PR permanente | Creación del expediente e inventario; originales preservados |
| 11/12/2026 | INV-11.02 | Encargo publicado, entrega OP01–OP11, R01–R21 y V1–V5 no ejecutadas; auditoría favorable y selección ratificada; transferencia independiente fusionada (#58) |

**Auditoría 11/12/2026:** se ratifican OP01–OP09 y OP11, OP10 por perfilado progresivo, sin abrir fases ni incrementos. Correcciones de precisión A1–A7 en dictamen. Transferir a .06 I2/I3/I6/I7, .07 I3/I4, .08 y HOST/pack; .04 sólo fronteras. Investigación cerrada en alcance documental; siguiente orden autorizada: INV-15. Fuentes contrastadas selectivamente (6/21), V1–V5 no ejecutadas.

- **Transferencia independiente:** [PR #58](https://github.com/robdor80/CoreRPG/pull/58), diez archivos documentales, siete blobs idénticos al expediente auditado, sin conflictos; CI previa PR/push 6/6 PASS cada una tras relanzar el job Windows por timeout de descubrimiento. #58 fusionada en accd0af39ec3fec13de583589de3ddf02569f5ee. CI posfusión 48802097976 completed/success comprobada. No fusionar #57. INV-11.02 cerrada documentalmente.


## Conciliación con main y apertura de INV-15 — 11/12/2026

- Conciliación de #57 con main `accd0af39ec3fec13de583589de3ddf02569f5ee`, merge de dos padres `294ec6982bb4a39836d3389ac2054a9901f61f21`. Verificados seis documentos originales y dictamen/orden compartidos por hash (seis archivos idénticos aparte del índice vivo); comparación candidato vs main: cero commits detrás, única diferencia el registro vivo de cierre. Preservado historial, sin force push ni modificación de main.
- INV-15 autorizada por el propietario, [orden vigente](ORDEN_INV-15.md). Lecturas obligatorias: ING-04B, LORE-02 D y B06; no rediseñar S05 ni duplicar motor. Mantener INV-12/13/14/14.01 reservadas, sin iniciar otras investigaciones.

- INV-15: candidato inicial `6b9dd11b552c726f67765319a390759f1da77010`, revisión preliminar favorable de orientación, siete bloques de profundización exigidos en el expediente de INV-15. No cerrar ni transferir todavía. INV-11.02 CI posfusión comprobada PASS.

- INV-15: ampliación en candidato `350813612ee1d39d923a65bc2b5d4944c539a076` revisada; contraste independiente focal de fuentes públicas, B06 y ADR/RFC Core efectuado por Control Maestro. Pendientes exclusivamente fixture de innovación verificable y matriz de viabilidad Core/oráculos concretos, según [segunda revisión](../INV-15_Innovacion_Autonoma/03_Segunda_revision_Control_Maestro.md). No ratificar ni transferir aún; no abrir otra INV.

- INV-15: entrega final `103b0dea453fc3184825b8c55e073e189bb31a69` revisada íntegramente en sus dos documentos finales; dictamen favorable con cinco precisiones. Cotejo focal de Core main y C04/C06/C07/C08, contraste externo selectivo de resúmenes científicos y documentación comunitaria. A1–A12 no ejecutados. Preparar transferencia independiente; no cerrar #57.

- **Transferencia independiente INV-15:** [PR #59](https://github.com/robdor80/CoreRPG/pull/59), 13 documentos, 17 filas existentes de hoja de ruta/registro actualizadas. CI previa PR/push 6/6 PASS cada una; #59 fusionada en 4ce6249a070bdd9f4f1fc2938644b2fad0eed453. CI posfusión pendiente de verificación. No cerrar #57.

- **Cierre y conciliación INV-15:** #59 fusionada en `4ce6249a070bdd9f4f1fc2938644b2fad0eed453` tras 12/12 PASS. Nueve archivos de INV-15 y orden cotejados con main e idénticos por SHA; se conserva el índice vivo y se incorporan las actualizaciones oficiales de main sin reescribir historial. A1–A12 no ejecutados; sin certificación funcional. PR #57 permanece Draft. No iniciar otra INV sin orden.
