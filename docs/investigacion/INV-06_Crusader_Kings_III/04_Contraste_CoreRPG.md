# Auditoría focalizada y matriz de fases
Base comprobada 3788a019e2968266f675491183276dac7f707396 (merge #29). Normativa [UD-02](https://github.com/robdor80/Videojuego_StarTrek/blob/757f83c49018951a625502f2a60c9494a5385257/proyecto/docs/architecture/host/UD_02_CONTRATOS_UNIVERSO_DINAMICO_v1_2026-11-29.md). [Control maestro](../../control/ud-id-control-maestro.md), [diseño .02](../../phases/ud-03-02-typed-state-effects.md), README raíz, world_state.hpp y persistence.hpp leídos. Auditoría estática focalizada; no toda implementación, no build. Estado I3 del control consultado no actualizado respecto a informes posteriores de otros frentes; no proclamar fusión o cambiar gate desde I+D.
| Capacidad | Evidencia actual | Diferencia/acción |
|---|---|---|
| Identidad y origen | WorldState::contains, entity_count, materialize_population, population_origin | contains significa emitido, no vivo. C02 ya define claves, admisión y no regeneración; añadir criterios de coherencia familiar/ocupacional, no nuevo generador Core. |
| Relación | relations_, relations_from y EntityRelation dirigida; tipos fuertes | no evidencia de opinión multidimensional, genealogía validada, índice reverso ni valoración. Evaluar páginas y aristas dispersas, no usar RelationKind universal. |
| Observación | learn_fact, knowledge_of, revoke_fact; ObserverView según README | conocimiento estructural no equivale a memoria/creencia; ampliar en .05, preparar entrega .04 sin secretos. |
| Transacción tipada | typed_profile_active, TypedSlot compartido inmutable; diseño I2 | staging y validador de dominio ya autoridad; no sidecar. C03 preserva atomicidad y distingue ausencia/desconocido. |
| Persistencia | CampaignSnapshot v1–v4, límites 64 MiB bytes / 1M relaciones/knowledge por defecto; typed SAVE v4 necesita perfil | escala 100k no certificada, 32 aristas/persona =3.2M, excede default; I2 control cita 65.536 entidades, 262.144 propiedades/list elements y 16 MiB sección tipada. No elevar límites ciegamente. |
| Tiempo | diseño .02: Timeline legacy con tags fijos; C04 exige orden y equivalencia | frecuencia por acción, cola, causalidad, preempción y cursor en .04, no nuevo scheduler ni cambios I3. |
| Historia | diseño .02: History v1 guardia contra pérdida tipada | historia generacional y retención en .07; no guardar proyección como partida completa. |
| Contenido | README raíz prohíbe ejecutar código/scripts del pack; C01 permite extensión pura versionada de confianza | adoptar datos cerrados, no scripting CK3; policies específicas de especie/organización. |
| Organización/carrera | C01 RFC-0001 distingue actor/principal/autoridad/capacidad | nuevos puestos y mandatos de dominio; no confundir rango con permiso técnico, ni consentimiento con jerarquía. |
| Fisiología | C03 estado tipado y contratos temporales previstos | nuevo dominio; no hay demostración de gestación/anatomía/permiso laboral integrado. |

## Comparativa no redundante
- INV-01: emociones, experiencias, aristas e historia ya propuestas; CK aporta causas de evolución de relación, carreras formales y continuidad de cargos/grupos por generaciones; no duplicar memoria.
- INV-02: observación, recuperación, reflexión y planificación; CK aporta reglas ponderadas sin LLM, frecuencia por acción y prefiltrado; no duplicar cognición.
- INV-03: RW03 episodio vs efecto, RW06 preempción/pasos, RW09 integración selectiva, RW10 índices. CK16/17 concreta granularidad acción×rol y análisis de coste real de evaluación; compactación estable documentada. No crear otra agenda ni otra capa afectiva.
- INV-04: PR #31 inventario leído en head 97d3e0f09afb07f9be9874d3688415bab5821603; SHD-01–03 coherencia hogares/plazas, SHD-06/12 información. CK añade genealogía longitudinal, sucesiones y carreras; cotejo exhaustivo de ampliación pendiente.
- INV-05: inventario y decisión #29 consultados, organización/recursos/compromisos y escala; CK añade selección de sucesores/mérito, intereses transgeneracionales y lealtades múltiples. Reutilizar proyectos/roles y recursos, no segundo planificador.
- INV-11.01: control maestro exige equivalencia, RW06/09; #26 referenciada por INV-04. Comparar calendario y snapshot/commit; informe íntegro no leído en esta revisión (ruta supuesta no existe en main). No afirmar conclusiones de INV-11.01 no consultadas.
- Propuesta fisiología/gestación: relación conceptual según alcance autorizado, no se localizó documento versionado en main en esta auditoría. CK no valida anatomía; CK07/08 formalizan hitos, obligaciones, sustituciones, permisos y continuidad.

## Matriz recomendada, no roadmap aprobado
| Puerta | Anticipar | Desarrollar sólo tras autorización |
|---|---|---|
| .03 | CK01/06/09/14/18: claves, roles, grafo candidato, validación de restricciones y origen, compatibilidad de catálogo; contratos de ciclo vital y referencia fría | admisión coherente de ejemplos mínimos; no psicología viva |
| .04 | CK02/05/07/08/12/15/16/17: fronteras, suscripción, orden, causalidad, referencias y vista estable; pruebas de igualdad serial/intervalos | agenda única, continuidad, dedup y entrega; no aplicar cambios de ritmo por cámara |
| .05 | CK01–05, CK11: representación compacta, disonancia, opinión, conocimiento | estado afectivo, memoria, relaciones y vistas autorizadas |
| .06 | CK08–13/15: mandato, permisos, metas, puesto, proyectos y evaluación | ejecución, carrera, selección, cooperación y narrativas condicionadas |
| .07 | CK06/07/11/17: demografía, historia tipada, retención y escala | generaciones, archivo y segmentos, 100k como objetivo experimental |
| .08 | todos | validación longitudinal multiproyecto, presupuesto, determinismo, compatibilidad |
| HOST UD-04 | CK07/08/15/18 | proyecciones anatómicas/autorizadas, interfaz de carrera y relato; no autoridad |
No cambios del control maestro. Diferir paralelismo hasta oráculo serial y perfiles; no introducir nueva persistencia sin autorización de C08. P0 significa decisión de diseño a evaluar, no implementación inmediata.

## Matriz revisada tras ampliación (complementa matriz inicial, no sustituye)
| Fase | Decisión mínima a anticipar | Desarrollo posterior condicionado |
|---|---|---|
| .03 | CK06/14/19: origen y expresión separados, filiación por clave, perfiles de especie/versiones, admisión coherente y puestos durables. CK18 validación declarativa. | No genética completa, psicología viva ni matching global obligatorio. |
| .04 | CK03/16/17/18: consulta pura vs vencimiento, invalidación por dependencia/phantom, lectura serial vs ronda, orden canónico, límites/fanout/recibos. CK07/08 fronteras vitales y de disponibilidad. | Agenda existente, pruebas INV11, no hilos obligatorios ni CK20 en ruta crítica. |
| .05 | CK01–05: modelo mínimo de rasgos/valores, estrés por experiencia, aristas asimétricas, memoria y creencia única. | Ampliar dimensiones si cambian comportamiento y coste medido. |
| .06 | CK08–13/15: carrera y nombramientos, autoridad contextual, cobertura, metas y proyectos X4/RW. | Políticas de dominio, no sistema universal burocrático. |
| .07 | CK06/07/17/19: nacimientos, archivo histórico, demografía, escala y persistencia segmentada; CK20 sólo experimento. | G1 antes de G2, no pérdida de identidad ni historia necesaria. |
| .08 / HOST UD-04 | campaña multigeneracional y regresiones, proyecciones permitidas de cuerpo/carrera/relación. | Sin autoridad HOST; conservar oráculos. |
Fuente adicional: 10, informe INV11.01 consultado a revisión fija #26. Verificar límites en SHA vigente al llegar a cada puerta. Sin cambios normativos. 
