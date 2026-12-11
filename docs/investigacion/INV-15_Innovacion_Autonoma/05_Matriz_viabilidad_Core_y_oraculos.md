# INV-15 — Entregable final B: viabilidad sobre CoreRPG actual y oráculos
11/12/2026. **Lectura focal de `main` y de contratos/planes; sin compilación, ejecución ni modificación funcional.** `I` = implementado en código visible, **no necesariamente certificado en integración**; `P` = planificado/documentado; `F` = falta semántica científica o prueba de integración.

## Matriz de evidencia localizada
| Necesidad INV-15 | Evidencia actual en CoreRPG | Estado y límite | Destino existente / validación |
|---|---|---|---|
| Identidad y estado canónico | `include/corerpg/world_state.hpp`, `src/world_state.cpp`: entidades, relaciones, revisión, observaciones; el mundo tipado exige transacciones | **I** estructura básica; **F** proyecto/hipótesis/diseño científico tipado | .05/.06: perfil y propiedades por pack; rechazar lectura de secretos |
| Tipos, perfiles, valores | `include/corerpg/typed_state.hpp`: `CampaignId`, `EntityEnrollment`, `PropertyId`, `ValueView`, validador de dominio | **I** infraestructura tipada; **F** ontología y esquemas de ciencia | .05 I2 / .06 I2: perfil versionado de hipótesis/evidencia, sin nuevas APIs presumidas |
| Mutación atómica | `typed::Transaction` con `expected_revision`, `request_id`, efectos y validador; `docs/phases/ud-03-02-i2-typed-state-transactions.md` confirma stage/commit; `typed::CompositeTransaction` según `docs/phases/ud-03-04-i0-architecture-and-i1-contract.md` | **I** atomicidad tipada local y efectos compuestos; **F** integrar resultado, débito, recibo y reserva como lote científico, con admisión previa | .06 I2–I5: prueba de fallo tardío sin consumo parcial; no asumir RNG en composite |
| Autorización | `include/corerpg/action.hpp`: `ActionRequest.actor` **no concede permisos**; `ActionEngine` exige autenticación/autorización del llamador; `typed::Transaction` transporta principal/authority/provenance para host de confianza | **I** frontera privilegiada; **F** política de investigar, ensayar, revisar, instalar, revocar y doble firma | .06 I3, HOST y pack: revocación justo antes del commit debe bloquear sin efectos |
| Conocimiento parcial | `WorldState::learn_fact`, `knowledge_of`; `tests/action_persistence_test.cpp` prueba que una acción no revela hechos ocultos ni actualiza memorias automáticamente | **I** hechos recordados y visibilidad; **F** hipótesis falibles, cadenas de evidencia, secreto de diseños y aprendizaje | .05 I2; test sin fuga por consulta, dedup o PADD |
| Tiempo/agenda | `include/corerpg/timeline.hpp`: `TimedAction`, idempotencia exacta de agenda legacy, tope **4096**, acciones cerradas y rechazo de perfil tipado; `docs/phases/ud-03-04-i0-architecture-and-i1-contract.md` diseña extensión | **I** timeline legacy; **P** agenda única tipada, causas múltiples y ledger; **F** trabajos científicos en ella | .04 I1–I4 solo frontera, .06 I2 ejecución; no asumir que el diseño .04 esté fusionado |
| Idempotencia durable | `docs/phases/ud-03-02-i2-typed-state-transactions.md` declara explícitamente `request_id` **sin deduplicación durable**; timeline legacy sí reconoce duplicados exactos | **I** dedup legacy limitado; **P** ledger durable .04; **F** reintento de experimento en perfil tipado | Puerta .04 correspondiente: mismo ID+payload=misma respuesta; ID+payload distinto=rechazo; save/load conserva recibo |
| RNG y no reroll | `include/corerpg/action.hpp` usa `RandomStreams`; `include/corerpg/persistence.hpp` guarda streams; `include/corerpg/typed_state.hpp` no acredita RNG composite | **I** RNG determinista legacy y persistencia; **F** semilla científica, consumo y resultado atómicos con ledger tipado | .04 frontera y .06 experimentos: restaurar antes/después, mismo resultado y coste; nueva réplica exige nuevos recursos |
| Guardado/restauración | `include/corerpg/persistence.hpp` SAVE v1–v5; `include/corerpg/campaign_persistence.hpp` CRPGTIME v1–v3; restore tipado conjunto; el comentario señala **agenda vacía** en v2/v3 | **I** snapshot tipado con agenda vacía; **P** guardado de agenda tipada futura; **F** proyecto/evidencia/ledger en save conjunto | .04 I4 / .07: interrupción a mitad, reanudación, bytes y recibos canónicos iguales |
| Recursos y producción | `typed::TransferProperty` visible en `include/corerpg/typed_state.hpp`, documentación UD-03.02; no demuestra laboratorio, stock, reserva ni fabricación | **I** primitiva de transferencia tipada; **P/F** economía, instalaciones, inventario y consumo científico integrado | .06 I4/I5 y pack: recurso insuficiente bloquea; no gasto doble; prototipo no instala |
| Creatividad / revisión | Ningún código focal consultado demuestra generador de módulos, selección de hipótesis, revisión independiente o difusión | **F** semántica de dominio no implementada acreditablemente | .05 I2 / .06 I1–I7 / .07 / .08; fixture A como oráculo |
| B06 Star Trek | `science_technology_discovery_reference_contract_v0.1.json` declara `REFERENCE_ADAPTER_NOT_CORERPG_RUNTIME`; ST001–018 COMPLETE_REFERENCE | **P** referencia offline, **F** ejecución autónoma/instalación real | .08 + pack/HOST; doble autorización Capitán **Y** Flota, astillero y ensayo |

**Fuentes exactas consultadas en main (blobs):** `world_state.hpp` bee1497c; `world_state.cpp` 691c4f8e; `typed_state.hpp` 167737f9; `action.hpp` 7c0c753f; `timeline.hpp` 76e1d831; `persistence.hpp` e47f39bc; `campaign_persistence.hpp` 5435eae1; `tests/action_persistence_test.cpp` 54f6b13b; `ud-03-02-i2-typed-state-transactions.md` aba4fa23; `ud-03-04-i0-architecture-and-i1-contract.md` 54fe4fa9; `docs/control/ud-roadmap-id-transfer.md` 59d3d476. Lectura selectiva, **no inventario exhaustivo de Core ni prueba de integración actual**.

**Contrato superior UD-02 C04/C06/C07/C08:** referenciado por `docs/phases/ud-03-02-i2-typed-state-transactions.md` y `docs/phases/ud-03-04-i0-architecture-and-i1-contract.md` a [UD-02 Star Trek](https://github.com/robdor80/Videojuego_StarTrek/blob/757f83c49018951a625502f2a60c9494a5385257/proyecto/docs/architecture/host/UD_02_CONTRATOS_UNIVERSO_DINAMICO_v1_2026-11-29.md). La conformidad con cada cláusula concreta requiere lectura directa/puerta de certificación; **no se atribuye aquí cumplimiento por mera referencia**.

## Frontera transaccional propuesta (no API)
`preparar`: snapshot de campaña y revisión, autorización vigente, conocimiento accesible, instrumento, inventario y laboratorio; escoger candidato y coste. `ejecutar`: resultado de dominio con regla/semilla estable y prueba de origen; validar nuevamente autoridad, revisión, recursos, conflictos y capacidad. `commit único`: registrar recibo de resultado **y** débito de recursos **y** transición de proyecto en la misma transacción/causa; si cualquiera falla, **ninguno** cambia. Si la infraestructura actual no puede contener el recibo/semilla junto con los débitos, **bloquear implementación y elevar dependencia** a la puerta .04/.06; nunca escribir un fichero lateral autoritativo.

El recibo debe incluir campaña, experimento, intento, versión de reglas, muestra, condiciones, actor, instrumento, fuentes, costes, resultado y semilla/identidad del RNG. La autorización se revalida al commit: un permiso válido al programar pero revocado antes del ensayo **no basta**. Un `request_id` en la estructura no prueba idempotencia durable. La persistencia del RNG legacy no prueba atomicidad de RNG con `CompositeTransaction`.

## Escenarios de aceptación propuestos, no ejecutados
| Caso | Entrada mínima | Oráculo exacto | Banco reutilizado |
|---|---|---|---|
| A1 | B0,N1,N2,N3 y módulos fixture A | 74/78/rechazo interfaz/81 espera; costes 37/45/60 inválido/52 | T1, ST012 |
| A2 | mismo diseño normalizado, dos NPC, uno sin clearance | misma identidad interna; actor no autorizado no recibe existencia ni nombre | X2, ST016 |
| A3 | un experimento, dos observadores de mismo log | una sola cadena de fuente; no valida corroboración independiente | E01–E64, ST008/010 |
| A4 | instrumento sin calibrar y resultado positivo | evidencia no utilizable; sin validación ni mejora | ST006/007/010 |
| A5 | 45 créditos disponibles; coste 45; fallo tardío del recibo | saldo intacto, ningún prototipo, revisión/RNG/ledger intactos | V1–V5, T4, ST009/017 |
| A6 | repetir ID y payload de ensayo aceptado tras save/load | misma respuesta, mismo saldo, mismo recibo; conflicto de payload rechazado | V1–V5, ST017 |
| A7 | permiso revocado tras programar, antes de commit | rechazo sin consumo, ningún avance científico | T5, ST004/011 |
| A8 | save a mitad y restauración en mismo pack/version | idénticos recibos, agenda y decisiones; ninguna segunda tirada | V1–V5, ST003/017 |
| A9 | prototipo aprobado, una nave sin astillero y otra con astillero pero sin Flota | ninguna capacidad activa; no instala ni difunde | ST012–014 |
| A10 | dos equipos descubren lo mismo sin compartir | créditos separados; difusión solo tras acto autorizado | X1–X4, ST015/016 |
| A11 | comparar receta B0 vs N1 en mismo presupuesto de candidatos | N1 es estructura nueva y válida; registrar CPU, memoria, candidatos y calidad sin umbrales inventados | T1–T8, V1–V5 |
| A12 | igual evento con cámara presente/ausente | mismo resultado causal y coste | V1–V5, ST017 |

## Puertas y riesgos de adopción
- **.04**: verificar agenda/ledger/guardado e idempotencia tipada, sin reabrir arquitectura ni alterar #53. Riesgo **alto** si no hay commit atómico con RNG y recibo.
- **.05 I2**: semántica de creencia, hipótesis, evidencia, acceso. Riesgo **medio** por fuga de información.
- **.06 I1–I3/I6–I7**: iniciativa, selección, proyecto, ejecución, revisión y replanificación. Riesgo **alto** por autonomía y causalidad.
- **.06 I4/I5**: reservas, consumos, manufactura. Riesgo **alto** por duplicación de recursos.
- **.07**: persistencia, índices, difusión, legado. Riesgo **alto** por migración y tamaño.
- **.08/HOST/pack**: ciencia específica, permisos, laboratorios, astillero, representación. Riesgo **alto** por integración; B06 no es runtime.

**Decisión candidata:** baseline de recetas primero; autorizar recombinación solo tras superar A1–A12 y medir su valor incremental. No nuevos incrementos, contratos ni implementación en INV-15.
