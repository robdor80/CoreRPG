# Matriz de compatibilidad I1 — contrato previo a la subsanación REV-02
Contrasta la pre-matriz con los lectores de la base certificada y el productor optativo C. No sustituye la evidencia de G1/G4/G5 ni corrige retrospectivamente el orden de A/B/C. Tabla de aceptación condicionada a validación semántica y del perfil. Cualquier pareja no enumerada se rechaza por el lector indicado. CRC, límites, referencias, catálogo, política, descriptor, continuidad y autoridad se verifican siempre. Los flags 1/3 de continuación solo se admiten con su estado real; orden, temporal, compromiso y capacidades se derivan de la versión, no son seleccionables.
| Lector | TIME | SAVE | Perfil exacto / escritor | Fixture representativo y SHA256 decodificado |
|---|---:|---:|---|---|
| Persistence | — | 1 | No tipado; escritor histórico según estado | Oráculo histórico determinista y rechazo cruzado; NOT_RUN |
| Persistence | — | 2 | No tipado; escritor histórico según estado | Oráculo histórico determinista y rechazo cruzado; NOT_RUN |
| Persistence | — | 3 | No tipado; escritor histórico según estado | Oráculo histórico determinista y rechazo cruzado; NOT_RUN |
| Persistence typed | — | 4 | Tipado sin admisión (4) / origen y catálogo (5) | Oráculo histórico determinista y rechazo cruzado; NOT_RUN |
| Persistence typed | — | 5 | Tipado sin admisión (4) / origen y catálogo (5) | Oráculo histórico determinista y rechazo cruzado; NOT_RUN |
| CampaignPersistence | 1 | 1 | Legado sin agenda, no tipado | Sin golden dedicado; oráculo: exportación histórica determinista, restauración y continuación; NOT_RUN |
| CampaignPersistence | 1 | 2 | Legado sin agenda, no tipado | Sin golden dedicado; oráculo: exportación histórica determinista, restauración y continuación; NOT_RUN |
| CampaignPersistence | 1 | 3 | Legado sin agenda, no tipado | Sin golden dedicado; oráculo: exportación histórica determinista, restauración y continuación; NOT_RUN |
| CampaignPersistence typed | 2 | 4 | Sin agenda; 4 sin admisión, 5 con catálogo | tests/fixtures/typed_v4_golden.hpp (d7f222ffe6f04b42e01e4542d181fa646869c148315a49b2d5b4e598baa3b1d5) |
| CampaignPersistence typed | 3 | 5 | Sin agenda; 4 sin admisión, 5 con catálogo | Sin golden dedicado; oráculo: exportación histórica determinista, restauración y continuación; NOT_RUN |
| CampaignPersistence agenda | 4 | 1 | No tipado; agenda base orden 1 | tests/fixtures/agenda-v4-golden.hex (bdf0fb3be099cc49080e21ac8577621bb08627eac9288f76379b223bcb6e729d) |
| CampaignPersistence agenda | 4 | 2 | No tipado; agenda base orden 1 | Sin golden dedicado; oráculo: exportación histórica determinista, restauración y continuación; NOT_RUN |
| CampaignPersistence agenda | 4 | 3 | No tipado; agenda base orden 1 | Sin golden dedicado; oráculo: exportación histórica determinista, restauración y continuación; NOT_RUN |
| CampaignPersistence agenda | 4 | 4 | Tipado sin admisión; agenda base orden 1 | Sin golden dedicado; oráculo: exportación histórica determinista, restauración y continuación; NOT_RUN |
| CampaignPersistence agenda | 4 | 5 | Tipado con admisión y catálogo; agenda base orden 1 | Sin golden dedicado; oráculo: exportación histórica determinista, restauración y continuación; NOT_RUN |
| CampaignPersistence agenda | 5 | 1 | No tipado; evolución orden 2 | tests/fixtures/agenda-v5-golden.hex (9ecfddb3034312baaa79a65a6145e5a9e08f2412dd96ab0a2c822bc86d7773d9) |
| CampaignPersistence agenda | 5 | 2 | No tipado; evolución orden 2 | Sin golden dedicado; oráculo: exportación histórica determinista, restauración y continuación; NOT_RUN |
| CampaignPersistence agenda | 5 | 3 | No tipado; evolución orden 2 | Sin golden dedicado; oráculo: exportación histórica determinista, restauración y continuación; NOT_RUN |
| CampaignPersistence agenda | 5 | 4 | Tipado sin admisión; evolución orden 2 | Sin golden dedicado; oráculo: exportación histórica determinista, restauración y continuación; NOT_RUN |
| CampaignPersistence agenda | 5 | 5 | Tipado con admisión y catálogo; evolución orden 2 | Sin golden dedicado; oráculo: exportación histórica determinista, restauración y continuación; NOT_RUN |
| CampaignPersistence agenda | 6 | 1 | No tipado; temporal orden 3 | tests/fixtures/agenda-v6-golden.hex (c7bf0a707afd38ef142e59b741d6808a4e0969385c8ec29b716bd751064804d7) |
| CampaignPersistence agenda | 6 | 2 | No tipado; temporal orden 3 | Sin golden dedicado; oráculo: exportación histórica determinista, restauración y continuación; NOT_RUN |
| CampaignPersistence agenda | 6 | 3 | No tipado; temporal orden 3 | Sin golden dedicado; oráculo: exportación histórica determinista, restauración y continuación; NOT_RUN |
| CampaignPersistence agenda | 6 | 4 | Tipado sin admisión; temporal orden 3 | Sin golden dedicado; oráculo: exportación histórica determinista, restauración y continuación; NOT_RUN |
| CampaignPersistence agenda | 6 | 5 | Tipado con admisión y catálogo; temporal orden 3 | Sin golden dedicado; oráculo: exportación histórica determinista, restauración y continuación; NOT_RUN |
| CampaignPersistence agenda | 7 | 1 | No tipado; compromisos orden 3 | tests/fixtures/agenda-v7-golden.hex (5e0f00db7a9cbc70dbc7d23fe67c41b9f4080fdd46d743f4ceb6f6cc61d8fbfe) |
| CampaignPersistence agenda | 7 | 2 | No tipado; compromisos orden 3 | Sin golden dedicado; oráculo: exportación histórica determinista, restauración y continuación; NOT_RUN |
| CampaignPersistence agenda | 7 | 3 | No tipado; compromisos orden 3 | Sin golden dedicado; oráculo: exportación histórica determinista, restauración y continuación; NOT_RUN |
| CampaignPersistence agenda | 7 | 4 | Tipado sin admisión; compromisos orden 3 | tests/fixtures/psychology/source.hex (48f1a52f102dd8573b828ebfe776877971aced613ccc514e05f9a95567268b2b) |
| CampaignPersistence agenda | 7 | 5 | Tipado con admisión y catálogo; compromisos orden 3 | tests/fixtures/psychology/source_origins.hex (ae31acefab6b2d32eec891b66190cd27d46ea7b01b598ce27ca177a05d48a2ea) |
| psych::Campaign | 8 | 6 | psicología; perfil personal exacto, origen según sección y catálogo; sin capacidades posteriores | tests/fixtures/psychology/ack.hex (80fe47bceb892059c7e2aa0d0b5259d51b322f4fe0869e6563be502d4859dc57) |
| psych::Campaign | 9 | 7 | memoria; perfil personal exacto, origen según sección y catálogo; sin capacidades posteriores | tests/fixtures/memory/ack.hex (35b3837206363c00e19a3e3e1144bfb108d822a25a2bbf6bb97ff4462a861073) |
| psych::Campaign | 10 | 8 | social; perfil personal exacto, origen según sección y catálogo; sin capacidades posteriores | tests/fixtures/social/ack.hex (9022fc886c8d0840401d5ecd9b76912f02af77993cb03764a32a23c8383d9adb) |
| psych::Campaign | 11 | 9 | fisiología; perfil personal exacto, origen según sección y catálogo; sin capacidades posteriores | tests/fixtures/physiology/ack.hex (8b50a2a4c790b39d44d4a3281c29e62bd7a097d9a5de345a2c0bf3a25c9e8de3) |
| psych::Campaign | 12 | 10 | autonomía; perfil personal exacto, origen según sección y catálogo; sin capacidades posteriores | Sin golden dedicado; oráculo: exportación histórica determinista, restauración y continuación; NOT_RUN |
| psych::Campaign | 13 | 11 | organización v1; perfil personal exacto, origen según sección y catálogo; sin capacidades posteriores | Sin golden dedicado; oráculo: exportación histórica determinista, restauración y continuación; NOT_RUN |
| psych::Campaign | 14 | 12 | continuidad v2; perfil personal exacto, origen según sección y catálogo; sin capacidades posteriores | Sin golden dedicado; oráculo: exportación histórica determinista, restauración y continuación; NOT_RUN |
| psych::Campaign | 15 | 12 | producción; perfil personal exacto, origen según sección y catálogo; sin capacidades posteriores | Sin golden dedicado; oráculo: exportación histórica determinista, restauración y continuación; NOT_RUN |
| psych::Campaign | 16 | 12 | logística; perfil personal exacto, origen según sección y catálogo; sin capacidades posteriores | Sin golden dedicado; oráculo: exportación histórica determinista, restauración y continuación; NOT_RUN |
| restore_initiative | 17 | 12 | iniciativa; perfil personal exacto, origen según sección y catálogo; sin capacidades posteriores | Sin golden dedicado; oráculo: exportación histórica determinista, restauración y continuación; NOT_RUN |
| restore_adaptation | 18 | 12 | adaptación; perfil personal exacto, origen según sección y catálogo; sin capacidades posteriores | Sin golden dedicado; oráculo: exportación histórica determinista, restauración y continuación; NOT_RUN |
| Root::restore_bonds | 19 | 12 | sello V1 histórico o fuente V1/V2 integrada; perfil personal exacto, origen según sección y catálogo; sin capacidades posteriores | generated TIME19/admin-0 (58561d851e491db287e490434f6847bc1d38c2fa2cef72b9f627d2848bafd8c8) |
| Root::restore_bonds | 20 | 12 | Fuente independiente V1/V2, descriptor optativo y sello exactos; sin iniciativa/adaptación/organización requeridas | Inventario C (standalone_source, standalone_initial, standalone_pending, standalone_proof, standalone_terminal; hashes en CSV C) |
| HistoryPersistence | CRPGHST1 | 1 | Legado no tipado; escritor segmentos v3; sin agenda avanzada | Oráculo histórico determinista y rechazo cruzado; NOT_RUN |
| HistoryPersistence | CRPGHST1 | 2 | Legado no tipado; escritor segmentos v3; sin agenda avanzada | Oráculo histórico determinista y rechazo cruzado; NOT_RUN |
| HistoryPersistence | CRPGHST1 | 3 | Legado no tipado; escritor segmentos v3; sin agenda avanzada | Oráculo histórico determinista y rechazo cruzado; NOT_RUN |
| HistoryPersistence | CRPGSEG1 | 1 | Legado no tipado; escritor segmentos v3; sin agenda avanzada | Oráculo histórico determinista y rechazo cruzado; NOT_RUN |
| HistoryPersistence | CRPGSEG1 | 2 | Legado no tipado; escritor segmentos v3; sin agenda avanzada | Oráculo histórico determinista y rechazo cruzado; NOT_RUN |
| HistoryPersistence | CRPGSEG1 | 3 | Legado no tipado; escritor segmentos v3; sin agenda avanzada | Oráculo histórico determinista y rechazo cruzado; NOT_RUN |
| HistoryPersistence | CRPGROOT v1 | 1 | Legado no tipado; escritor segmentos v3; sin agenda avanzada | Oráculo histórico determinista y rechazo cruzado; NOT_RUN |
| HistoryPersistence | CRPGROOT v1 | 2 | Legado no tipado; escritor segmentos v3; sin agenda avanzada | Oráculo histórico determinista y rechazo cruzado; NOT_RUN |
| HistoryPersistence | CRPGROOT v1 | 3 | Legado no tipado; escritor segmentos v3; sin agenda avanzada | Oráculo histórico determinista y rechazo cruzado; NOT_RUN |

## Reglas de migración y evidencia
Las progresiones explícitas son exclusivamente las de la [pre-matriz](ud-03-07-i1-wire-preflight.md); TIME12 → TIME20 solo mediante activación de copia validada con perfil independiente y fuente vinculada. TIME18 → TIME19 conserva compatibilidad integrada. TIME20 no se abre con lector TIME19 ni se degrada. En TIME19/20 fuente V2 se exige además custodia independiente de imagen confirmada y fronteras exactas de admisión, no obtenible de los bytes a restaurar; V1 y legado sin cambios. No se modifican cabeceras ni tags. El sello de activación solo autentica la imagen inicial exacta para V2. La custodia de recuperación posterior se entrega y conserva por el custodio confiable; publicación durable/segmentada sigue pendiente de su fase.
Inventarios completos: [histórico](../evidence/ud-03-07-i1/p01-3/fixture-inventory.csv), [A/B/C](../evidence/ud-03-07-i1/p01-4-c/fixture-inventory.csv). Las filas sin golden dedicado no son PASS ni SKIP: deben materializarse y fijarse sus huellas antes de la ejecución certificadora; preservar todos los goldens. Matriz de rechazo: lector/perfil cruzados, flags/orden incorrectos, versión origen/catálogo incompatible, ausencia de sello/custodia auténtica, corrupción con CRC recalculado, truncamiento, referencias huérfanas, límites ±1, reservas incompletas, restauración independiente, ACK, fallo de migración antes/después de publicación y continuación sin duplicación. No se admite downgrade con pérdida.
Ratificación de alcance técnico para REV-02: no cambia criterios C07/C08, no certifica G1 ni ratifica la entrega A/B/C anterior.

## Desglose REV-03 (vigente para la nueva revisión focal)

La [matriz normalizada por caso](../evidence/ud-03-07-i1/p01-4-rev03/compatibility.csv) completa la especificación de cada ruta/version/perfil/flags (131 filas), separa catálogo/admisión, migración y el negativo identificable con mutación y lector. Distingue TIME19 externo, V1, V2 dominio, V2 mixto; TIME20 V1/V2 dominio/V2 mixto. La entrada standalone_source corresponde a TIME12/SAVE10, no es un TIME20. Cada fila tiene su fixture histórico/materializado con huella verificable, o ID/ruta y receta explícitas con PENDING_MATERIALIZATION/NOT_RUN donde aún no existe. No reutilizar un golden de otro perfil o flag. Los negativos y la tabla integral permanecen NOT_RUN_FULL_MATRIX hasta sus puertas; no se pretende acreditar aceptación por cabecera. Los requisitos D08 no se reducen y su ratificación prospectiva no corrige el orden histórico.

## Corrigendum focal REV-04

La [matriz REV-04](../evidence/ud-03-07-i1/p01-4-rev04/compatibility.csv) sustituye a la de REV-03 para consultas vigentes y conserva la evidencia histórica sin reescribirla. El golden `typed_v4_golden.hpp` contiene **TIME2/SAVE4**, no SAVE4 crudo: se vincula exclusivamente a `mx-2-s4-typed-no-admission-f--historical` con su SHA-256 verificada. La fila SAVE4 cruda queda PENDING_MATERIALIZATION/NOT_RUN. No se regeneran goldens ni se alteran los estados de las puertas de certificación. Las referencias al ZIP histórico apuntan al directorio REV-03.
