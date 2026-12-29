# UD-03.07 · I1.P01.3 — Cercado de estados vitales: entrega técnica parcial

Base funcional `afc9d7c727723ed6d67a330c80747de0bbc6042b`; HEAD de partida `703ec48cc99ed882637c884f1fce5b49a8c21eb6`. PGAD v1.0; [acta G0](https://github.com/robdor80/CoreRPG/pull/85#issuecomment-8167927819). El propietario ha autorizado en conversación el I1 completo. Esta entrega **no es G1**, no es certificación de fuente productiva ni autorización para I2. Se preserva la condición de matriz técnica ratificada antes de implementación dependiente de wire.

## Cambios realizados

- `typed_state_internal.hpp`/`typed_state.cpp`: una regla interna de transición compartida por escritor tipado y ledger protegido. Ambos rechazan salir de `deceased` y discriminantes inválidos. El legado sigue admitiendo mismo estado vivo (también conserva la revisión de la transacción); el hecho protegido nuevo requiere transición efectiva. Deduplicación sigue resolviéndose antes por la ruta existente.
- `bond_campaign.cpp`: el ledger usa la regla común y exige causa 1–3; el escritor comprueba que la fila tipada anterior coincide con la proyección del prefijo antes de cambiarla, también por la ruta de un solo tramo sin token de preparación. No cambia el formato, tags, prioridad, trabajo H1, reservas H02 ni protocolo de publicación.
- `psychology_campaign.cpp`: el cercado de `TransitionLifecycle` para un destino directo consulta el manifiesto confiable si falta la proyección del miembro; ausencia de entrada no concede permiso de edición. Un no miembro sigue por la ruta previa. Referencias locales permanecen cercadas; no se agrega escaneo global ni se toca agenda/logística por mera coincidencia de llamadas.
- `tests/time19/lifecycle.cpp`, `tests/CMakeLists.txt`: test focal sin dependencia directa de GTest, registrado junto a regresiones TIME19. Usa exclusivamente la fuente de ensayo heredada, que **no acredita** fuente vital productiva.

La comprobación de rutas complementa P01.1/P01.2: `Campaign` ofrece escritor único sin alias mutable público; `Plan::resolve` admite `EntityId` exclusivamente existente en base y los locales por lista reservada de creaciones, por lo que su rechazo previo cubre destino creado en la misma transacción. `Root::enroll` ya exige activo para nuevas altas miembro y reserva 108 B/ID/plaza/revisión antes de swap; no se altera. `Root::commit` conserva comprobación de autoridad, serial, presupuesto, causa y candidato. Restauración sigue reconstruyendo y cotejando la proyección. No se afirma que toda clase de obligación de P06 esté resuelta.

## Evidencia local focal reproducible

Recuperación de fuente mediante conector GitHub (git HTTPS directo no disponible por cadena TLS no confiable; no se deshabilitó la verificación). 141 archivos CMake, src/include y pruebas iniciales verificados contra SHA Git blob del HEAD de partida antes de editar. Entorno Linux GCC 14.2.0; sin CMake/Ninja/GTest instalados, compilación Core-only manual de las 55 unidades listadas en `CMakeLists.txt`, `-std=c++20 -O1 -DNDEBUG -Wall -Wextra -Wpedantic`, biblioteca estática. Salida de compilación publicada (advertencias no promovidas a error; **no** equivale a CI Release ni ASan/UBSan). No se ejecutó MSI ni Codex.

| Comprobación | Resultado local |
|---|---|
| Tabla explícita estado origen/destino en ambos modos | PASS, 50 comparaciones |
| Escritores históricos TypedState Transaction / CompositeTransaction | PASS, 14 operaciones, revisiones y rechazo terminal |
| Cercado directo, local con creación, no miembro, proyección ausente (fixture inconsistente) | PASS, bytes intactos ante rechazo |
| Ausencia, mismo estado nuevo, discriminante inválido, reintento, muerte de activo e inactivo en hecho conjunto, terminal, reserva y restore | PASS focal en fuente controlada |
| Transcript generador TIME17/18 contra REV-01 | Idéntico byte a byte |
| H1 CSV histórico | Idéntico byte a byte |
| Lector previo/oráculo independiente H1 | 33/33 vectores PASS |
| Ejecución del escritor funcional TIME19 | 33/33 vectores PASS, incluidos tramos privados; controles heredados de truncaciones 9845 y mutaciones CRC-válidas 8 |
| `recovery_process` bond-write/read | PASS 11 escenarios, todos los prefijos/ACK del driver |
| `recovery_process` authority history/revocation write/read | PASS en procesos distintos con fuente de ensayo |
| CI ordinaria de la PR, sanitizadores, 100 oráculos completos, C07, MSI | NOT_RUN localmente; consultar Actions por HEAD publicado; no certificar G1 |

Archivos y huellas: [evidencias P01.3](../evidence/ud-03-07-i1/p01-3/). Comandos precisos y log bruto en ese directorio. La tabla de transiciones no es un recálculo de todas las invariantes H1; la regresión histórica y el oráculo independiente se ejecutaron aparte con el mismo código candidato. El inventario de fixtures de la matriz es documental, no todos se ejecutaron. No repetir banco G8 ni debilitar presupuestos C07/D05/H02. No fijar nuevos límites de estrés.

## Estado de criterios

Evidencia **parcial** sobre LV01 (escritores históricos), LV07, LV08, VE02/08/09/14 y DM15 (reserva conservada/liberada en los casos probados). No se declara PASS integral de ningún ID G1; han de completarse fuente real, escenarios de frontera y matriz de aceptación D08. VE01 productivo, VE03 de alta nueva y capacidad, VE12 diferencial completo, otros criterios P02–P06, UDA09 y restauración con fuente productiva: NOT_RUN o bloqueados. P01.5/P01.6 quedan parciales en cuanto a esta regresión; cierre P01 no concedido.

## Puerta de continuación

El barrido P01.4 identifica carencia arquitectónica real, desarrollada en [P01.4 preflight](ud-03-07-i1-p01-4-authority-preflight.md). La regla vinculante del contrato P01.2 §4 es detener integración y elevar decisión si no puede acreditarse fuente real con interfaces existentes. No se sustituye por fixture, tabla de solicitud o mera atribución de causa. Se publica la entrega verificable y se detiene el código dependiente de la fuente y el wire hasta ratificación. P02–P06 no iniciados funcionalmente; sin fusión, certificación ni I2.
