# UD-03.07 · I1 — Pre-matriz de compatibilidad (no ratificada)

Contraste de código en `703ec48cc99ed882637c884f1fce5b49a8c21eb6` antes de cambios de formato. D08 §6/R03 y acta G0 exigen **matriz exhaustiva ratificada**, con fixtures y hashes, antes de código dependiente de wire. El presente documento adelanta la clasificación y huellas, sin añadir formato o afirmar acreditación de todas las combinaciones. No se puede cerrar matriz de nuevo productor sin resolver P01.4. Las entradas son condiciones necesarias de versión/perfil, no promesa de aceptar cualquier imagen con esa cabecera.

## Condiciones por lector

| Lector/estado | TIME | SAVE embebido o directo | Condiciones y rechazo |
|---|---:|---|---|
| `Persistence::deserialize`, no tipado | sin TIME | 1, 2, 3 | Perfil histórico; v2 estructura extendida, v3 conocimiento. Rechaza 4–12; no prueba de tipado. |
| `Persistence::deserialize_typed` | sin TIME | 4 o 5 | 4 sin admisión, 5 con admisión; no intercambiables. Perfil, esquema/validadores, catálogo cuando requerido; restauración con `publication` compatible para admisión. |
| `CampaignPersistence::deserialize` histórico, sin agenda | 1 | 1–3 | Política 1 y timeline legado; rechaza lector tipado equivocado. |
| `CampaignPersistence::deserialize_typed`, sin agenda | 2 | 4 | Sin admisión, cero registros del timeline legado. |
| Igual, con admisión | 3 | 5 | Admisión, cero registros del timeline legado. |
| `CampaignPersistence` público agenda histórica | 4 | 1–3 (no tipado), 4/5 (tipado exacto) | Sin evolución, sin temporal, sin compromisos. Flags 1/3, orden 1, tick 1, limites y reglas correspondientes; comprobar cada combinación legal, no producto cartesiano de payloads. |
| Igual | 5 | idem | Evolución, sin temporal/compromisos; orden 2. |
| Igual | 6 | idem | Evolución + temporal v1; orden 3; sin compromisos. |
| Igual | 7 | idem | Evolución + temporal v1 + compromisos; orden 3. Tipado exigido por operaciones que lo necesitan. |
| `psych::Campaign::restore` histórico, psicología | 8 | 6 | `transcode` schema1 hacia TIME7/SAVE4 o 5; política personal compatible y origen según sección. |
| Igual, memoria | 9 | 7 | Schema2, memoria. |
| Igual, social | 10 | 8 | Schema3, social; descriptor exacto. |
| Igual, fisiología | 11 | 9 | Schema4, cuerpo. |
| `psych::Campaign::restore`, autonomía | 12 | 10 | Schema5, `ArchiveStorage::autonomy`, autonomía/cuerpo, sin organización; `transcode` conserva TIME12 y SAVE4/5. |
| Igual, organización base | 13 | 11 | Schema6, organizaciones 1, sin continuidad, `transcode` a TIME13/SAVE4/5. |
| Igual, continuidad | 14 | 12 | Schema7, organizaciones 2; lectura personal directa. |
| Igual, producción | 15 | 12 | Schema7, organizaciones 2 + producción. |
| Igual, logística | 16 | 12 | Schema7, organizaciones 2 + producción + logística. |
| `restore_initiative` | 17 | 12 | Catálogo iniciativa obligatorio, sin adaptación ni sello. |
| `restore_adaptation` | 18 | 12 | Iniciativa + manifiesto adaptación y corte exactos, sin sello. |
| `Root::restore_bonds` | 19 | 12 | Iniciativa + adaptación, sello confiable del mismo linaje, descriptor y prueba histórica; lector anterior rechaza TIME19. El requisito .07 de fuente productiva no queda acreditado por el perfil de ensayo .06. |
| `HistoryPersistence` | `CRPGHST1`, `CRPGSEG1`, `CRPGROOT` v1 | hechos SAVE 1–3, escritor de segmento v3 | Historia antigua, no admite perfil tipado ni timeline extendido. Hash/encadenamiento, puntero y catálogo; no es persistencia segmentada .07. |

Rutas privadas: `CampaignPersistence::decode(profiled=true)` acepta para carga estructural interna TIME12–19 según flags y perfil autonomia; sin personal requiere SAVE4/5 y con personal exige SAVE12. No se añade esa ruta al contrato público. `Root::load_core` histórico acepta TIME7; el de autonomía 12–16 más iniciativa/adaptación/sello habilitados. `Root::decode` comprueba bandas y equivalencia de flags antes de carga; `Root::rebuild` verifica organizaciones, producción, logística y manifiestos. `Persistence::deserialize_profiled` personal exige SAVE12 y autonomía, aplica perfil 4/5 internamente. SAVE6–12 jamás son raw públicos. Flags de continuación 1/3, política tick 1, orden derivado por perfil; datos y validación de agenda, CRC interno/externo, transacciones y permisos conservados.

## Migraciones explícitas existentes

- TIME7 → TIME8 (o perfil personal histórico válido) mediante `Campaign::migrate`; exige reconstrucción equivalente de la trama fuente.
- Progresión personal mediante `Campaign::upgrade` según una política previa compatible a la que se incorpora memoria/social/fisiología; no salto arbitrario ni reinterpretación de origen.
- TIME11 → TIME12 `expand_storage`; TIME12 → TIME13/14 `enable_organizations` y TIME13 → TIME14 con continuidad. TIME14 → TIME15 `enable_production`; TIME15 → TIME16 `enable_logistics`; TIME16 → TIME17 `enable_initiative`; TIME17 → TIME18 `enable_adaptation`; TIME18 → TIME19 `Root::activate`, preservando fuente y verificando descriptor/linaje/corte/sello. No se declara permitido downgrade con pérdida ni activación productiva TIME19 sin autoridad auténtica.
- Rutas de lectura/reescritura histórica mantienen bytes donde el contrato los exige; cambios explícitos de formato comparan continuación lógica. Rechazos: perfil incorrecto, flags inválidos, catálogos/wire incompatibles, ausencia de autoridad histórica, CRC/corrupción/limites, truncación, referencias no válidas, reservas incompletas, restauración o ACK. No salir del prefijo seguro.

## Evidencia y deuda de matriz

[CSV de huellas](../evidence/ud-03-07-i1/p01-3/fixture-inventory.csv): SHA-256 de bytes decodificados y de fuente textual, versiones y tamaño por fixture en HEAD de partida; 39 registros cotejados con manifiesto histórico `sha256.txt`, 5 sin manifiesto individual (4 agenda y typed v4, se calculó su huella); 33 frames TIME19 reproducidos y ejecutados por H1, no confundir con cobertura de todo G1. Las versiones 17/18 generadas por `core.cpp` y cotejadas con el transcript previo figuran en `core.log`. El inventario no certifica por mera huella las combinaciones no ejecutadas.

Pendiente antes de solicitar ratificación: especificar el productor/fuente y formato opcional que resulte de P01.4; cerrar **por fila** perfiles válidos, aceptación/rechazo, catálogos/admisión, fixtures y hashes para SAVE1–3/TIME1–3, variantes tipadas de TIME4–7, TIME12–16, TIME17–18 completos, historia heredada, casos de restauración incompatible, todos los casos sin fixture dedicado, nuevo productor y prueba histórica. Fijar después oráculos de migración, recuperación en otro proceso, regresión y casos negativos de las combinaciones aprobadas; no cambiar criterio si falla. No se afirma matriz exhaustiva ni G1 PASS. Los flujos CI y G4/G5 deberán contrastar matriz definitiva en la revisión aprobada.
