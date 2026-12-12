# UD-03.04 I3 — Contrato de archivo CRPGTIME v6

## Activación y presupuesto

`CampaignPersistence::temporal_copy` valida y copia una campaña CRPGTIME v5. La copia habilita el perfil temporal v1 y se valida con la reserva de guardado de v6. Se carga por las mismas entradas de restauración privilegiada que v5. Inscribir una instancia requiere una política de autorización determinista en C++ y un tick completo. La regla y su estado de habilitación se fijan en la inscripción. Cada mecanismo temporal se habilita individualmente. El archivo SAVE interior conserva su versión según campaña. Los lectores v1–v5 y sus goldens se conservan.

La cabecera adicional cuesta 8 bytes. Se reservan 136 bytes de la capacidad de entradas por instancia inscrita y 106 bytes por cruce futuro representable en el tramo. Cada cruce convierte su reserva en los bytes reales del registro y recibo. La admisión, el cambio de tramo y la reconstrucción reservan también un ordinal por cada cruce futuro. La publicación del ordinal después del efecto no asigna memoria. Una orden temporal que exceda la capacidad al ejecutarse recibe un rechazo terminal. Una inscripción que no cabe queda sin publicar. Una asignación fallida durante un avance deja el trabajo pendiente. El guardado exige que el mundo y el RNG cumplan sus reservas previas. Continúan los máximos de 16 MiB de entradas y 65.536 posiciones pendientes, compartidas entre solicitudes y fronteras activas. La inscripción tiene tope de 65.536 anclas y queda sujeta al límite de bytes.

## Disposición

Little endian. Los campos firmados temporales se guardan como `value + 2^63` en u64. El CRC32C de v5 cubre todos los bytes previos del archivo. En la cabecera existente, v6 fija versión 6, orden 3 y política de tick 1. `last_id` cuenta solicitudes ordinarias y cruces ya confirmados. Al final de la extensión v5 se añaden versión temporal u32 y número de anclas u32. La extensión va seguida del SAVE interior, el bloque de anclas y las listas de pendientes y terminales existentes.

| Ancla en orden de alta | Bytes |
|---|---:|
| Entidad u64, subsistema u32 | 12 |
| Tick, valor, tasa, mínimo, máximo | 40 |
| Versión de regla, habilitado, número de umbrales, máscara de lados | 4 |
| Cuatro posiciones de umbral i64 | 32 |
| Cuatro claves de dependencia u64 | 32 |
| Generación y última orden causal u64 | 16 |

Umbrales ordenados y únicos, relleno firmado cero. Cada clave de dependencia es positiva, creciente y se rellena con ceros al final. Una generación inicial vale 1 y carece de orden causa. El lector comprueba tamaños antes de reservar, límites, identidades, versiones, máscara, validez de la última orden aceptada y frontera compatible con el prefijo. Comprueba los cruces almacenados contra el tramo actual cuando comparten generación y las causas y orden de las generaciones anteriores. La integridad del almacenamiento depende del CRC y de las invariantes estructurales. La comprobación de generaciones históricas no reconstruye todos los estados intermedios ya consolidados.

| Registro | Clase | Tag | Payload |
|---|---:|---:|---|
| Orden temporal | 4 | 4 | Entidad u64, subsistema u32, selector dependencia u64, tasa/mínimo/máximo i64, cuatro dependencias u64, bandera de reemplazo, principal/autoridad/procedencia u64 |
| Cruce | 3 | 5 | Posición de alta u32, subsistema u32, generación u64, umbral y valor i64, indicador ascendente |

Los recibos conservan su estructura v5. Los cruces entran exclusivamente por ejecución del heap y su recibo carece de efecto sobre el mundo y RNG. La asociación indica la orden que abrió el tramo, si existe. Durante el avance de una orden se mantienen la validación de actor, autorización, causas, caducidad y revocación en las rutas existentes. Se preparan todas las asignaciones antes de cambiar anclas, suscripciones o publicarlas junto con el recibo.

La posición de alta identifica la clave de heap del cruce pendiente. Al confirmarlo recibe el siguiente ID de agenda para el ledger causal. Las tres clases anteriores conservan sus posiciones. Un cursor de empate de v6 se reconstruye con el mínimo de las solicitudes pendientes y las fronteras calculadas a partir de las anclas y sus lados confirmados. El lector valida ese mínimo contra el prefijo y el horizonte. La restauración prepara el heap y los índices antes de publicar mundo, RNG y agenda. La consulta perezosa accede al tramo actual y a ticks confirmados del mismo tramo. Puede devolver no disponible para el tick que todavía tiene trabajo pendiente.

El golden independiente contiene un cruce ya confirmado, otro cruce de la misma instancia en el empate y una suscripción. Se genera con `python3 tests/fixtures/generate_agenda_v6_golden.py`. Las pruebas conservan bytes históricos y verifican v6 en procesos distintos con el mundo legado y tipado.

La auditoría G3 reforzó los límites estructurales de generaciones históricas. El contrato de bytes y la migración conservan su versión v6. [Subsanación A-I3-01](ud-03-04-i3-a-i3-01.md)
