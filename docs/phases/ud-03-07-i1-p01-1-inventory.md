# UD-03.07 · I1.P01.1 — Inventario técnico de estados vitales
Estado: inventario de fuentes de primer nivel completado; no implementación ni certificación. Base funcional afc9d7c727723ed6d67a330c80747de0bbc6042b; corte documental b0aca3c7bb136154794298658a2366ae78c293cc. Orden Control Maestro [8167927819](https://github.com/robdor80/CoreRPG/pull/85#issuecomment-8167927819), G0 ratificado, PGAD v1.0. Subdivisión operativa autorizada por propietario: solo P01.1. D02/D03/D08 y TIME19 H1/H02 vinculantes.

## Inventario de escritores y controles
Rutas relativas al corte indicado; números de línea orientativos del mismo corte.
| Ruta | Evidencia existente | Pendiente de contraste/contrato |
|---|---|---|
| include/corerpg/typed_state.hpp:22,32,40,153–156 | Lifecycle active/inactive/deceased, TransitionLifecycle y CompositeEdit | No crear enum paralelo; definir dominio optativo |
| src/typed_state.cpp:185–215,885–925 | edit rechaza fallecido, valida destino; apply valida actor activo, campaña, revisión, autoridad no vacía, dominio, candidato y presupuesto | Transición genérica admite mismo estado y destinos válidos; no equivale a hecho H1. Mantener legado; delimitar cercado por perfil |
| src/typed_state.cpp:703,828,858 | Validación de estados en altas y construcción de registros | Revisar bootstrap, altas históricas y nuevas incorporaciones al dominio |
| src/composite_effects.cpp:320–383,400–440 | Actor activo, creación con estado, validación de candidato; transición excluida de optimización properties_only | Contrastar referencias locales, alta y edición en una transacción, rollback e índices |
| src/procedural_admission.cpp:188–198,268,345–385 | Actor/fuentes activos, altas con estado declarado y candidato privado | Revisar admisión inicial, reintento, materialización y reserva antes de publicación |
| src/psychology_campaign.cpp:690–795 | Root::enroll reserva 108 y plaza para nuevas identidades miembro activas, verifica fits_bonds antes de swap; protected_edit veta transición de miembro o referencia local; Campaign::apply/admit cercan perfil sellado y logística | Reutilizar, no afirmar ausencia de cercado. Contrastar dominio completo, rutas no selladas, identidades previamente emitidas y cobertura de todos los escritores |
| src/bond_internal.hpp:20–65 | Authority::available/member/verifies con contexto histórico; Seal con manifiesto/linaje | Interfaz no demuestra productor auténtico; localizar implementación productiva y prueba persistente |
| src/bond_wire.cpp:61–75 | Control 0, causa 1–3, serial/autoridad/evidencia, sujetos ordenados únicos distintos del actor | Conservar formato; sintaxis no acredita autoridad |
| src/bond_campaign.cpp:219–250,641–700,730–790,850–905 | Ledger::transition valida origen, libera reserva terminal, reúne dependencias; preparación privada, dedup por serial, verifica autoridad histórica, clave legal y presupuesto por tramos, candidato tipado y aristas | Reutilizar H1/H02; verificar todas las rutas de publicación y recuperación; no afirmar productor auténtico ni cobertura nueva |
| src/typed_persistence.cpp:192,244–245 | Estado serializado y validado al leer | No modificar wire; matriz ratificada antes de código dependiente |
| src/agenda.cpp:61,253; src/autonomy_campaign.cpp:249; src/initiative_campaign.cpp:562,616; src/activity.cpp:751,764; src/logistics.cpp:34,113; src/organization.cpp:41 | Controles de actividad/eligibilidad en consumidores concretos | Revisar actos pendientes, continuidad y efectos posteriores a frontera; no confundir rechazo de actor con cobertura universal |
| src/world_state.cpp, population.cpp, action.cpp, continuity.cpp, commitment.cpp, temporal.cpp, physiology.cpp, history.cpp, psychology_persistence.cpp, agenda_persistence.cpp, simulation.cpp | Búsqueda focal de escrituras lifecycle/TransitionLifecycle sin coincidencias directas en esos archivos | No demuestra ausencia de escrituras indirectas o alias; revisar llamadas y publicación antes de integración |

## Pruebas existentes localizadas
tests/typed_state_test.cpp:163–174 (terminal explícito, rechazo de reactivación); tests/composite_effects_test.cpp:113–146 (acceso y ciclo vital), 503–508 (transiciones y dependencias); tests/bond_test.cpp:137–138,213,348 (cercado y hechos vitales); tests/time19/functional.cpp y preflight H1 (expediente histórico, no prueba de productor .07). No ejecutadas en esta subfase. LV/VE/DM siguen NOT_RUN para .07.

## Brechas y prioridades para P01.2
1. Definir frontera de perfil y dominio vital sin romper semántica histórica; no duplicar Lifecycle ni reloj.
2. Matriz de escritores, altas, restauración y consumidores, con controles de autoridad y publicación. El cercado TIME19 existente es punto de partida, no defecto demostrado.
3. Identificar fuente real y manifiesto, prueba histórica, serial y frontera control 0; no usar fixture como autoridad. Determinar qué parte corresponde a P01 y qué integración adicional a P06, sin adelantar P02–P06.
4. Preservar reserva H02, indivisibilidad H1, privacidad C08 y límites C07/D05. Matriz exhaustiva de compatibilidad ratificada antes de código dependiente de wire.
5. Contrastar pruebas positivas/negativas, ausencia/retorno, muerte desde activo/inactivo, reintento, capacidad y rutas heredadas; no declarar cobertura por lectura.

## Límites de evidencia
Árbol completo no truncado consultado. Barrido léxico de los 83 archivos src de primer nivel completado en ocho bloques de diez y uno de tres; un fallo transitorio del bloque 3 se recuperó. Se buscaron TransitionLifecycle, asignaciones lifecycle, Lifecycle::/Life::, verifies y llamadas explícitas typed::TypedState::apply. Las rutas de escritura directa y altas se contrastaron además mediante lectura focal de cuerpos. No equivale a análisis estático exhaustivo de alias, llamadas indirectas, headers públicos, adaptadores externos o cobertura funcional; estos contrastes pertenecen al contrato/cercado posteriores. No se afirma defecto explotable. Sin compilación, ejecución, Codex, MSI, cambio de código, wire, límites, HOST, ABI, pins, fusión o auditoría integral. P01.2 no iniciado. Recomendación: continuar análisis documental en Instant; decidir Medio/Alto solo ante dificultad concreta de implementación.

## Complemento de barrido P01.1 — nueve bloques
| Bloque | Archivos (orden alfabético src) | Hallazgos adicionales |
|---|---|---|
| 1 | action.cpp–autonomy.cpp (10) | agenda.cpp:229,272 llamadas composite; 61,253 controles activos. |
| 2 | autonomy_campaign.cpp–content_catalog.cpp (10) | bond_campaign.cpp:602,781,804,928 verifica autoridad; 881 escritura directa; 432 reconstrucción alta. |
| 3 | content_catalog_loader.cpp–context_builder.cpp (10) | Sin coincidencias del patrón; reintento completado. |
| 4 | continuity.cpp–inspector.cpp (10) | initiative_campaign.cpp:562,616 elegibilidad activa. |
| 5 | knowledge.cpp–personal_index.hpp (10) | logistics.cpp:897 llamada composite, 34,113 controles; organization.cpp:41. |
| 6 | physiology.cpp–psychology_persistence.cpp (10) | procedural_origin.cpp:454 lectura de estado; psychology.cpp:371 control activo; psychology_campaign.cpp:785,787 llamadas composite. |
| 7 | random.cpp–temporal.cpp (10) | Sin coincidencias del patrón. |
| 8 | timeline.cpp–visibility.cpp (10) | typed_state.cpp:201 escritura directa; 195,315 terminal; 900 actor activo. |
| 9 | world_state.cpp–world_validation_internal.hpp (3) | Sin coincidencias del patrón. |

Resultado: 83/83 archivos del alcance léxico consultados. Las llamadas internas de agenda/logística requieren comprobar construcción de efectos y cercado en P01.2/P01.3, no se califican como bypass demostrado. Las altas por inicialización y restauración ya inventariadas no se deducen exclusivamente del patrón. P01.1 cerrado en alcance de inventario, sin certificación funcional ni autorización de P01.2. Todos los oráculos nuevos NOT_RUN.
