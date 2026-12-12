# UD-03.04 I4 — Diseño previo de compromisos

Base autorizada `4849ad2315eb209dcc40e33caf0b490e089de32f`. Se conservan las puertas [G1](https://github.com/robdor80/CoreRPG/pull/53#issuecomment-7649564878), [G2](https://github.com/robdor80/CoreRPG/pull/60#issuecomment-7651243127) y [G3](https://github.com/robdor80/CoreRPG/pull/61#issuecomment-7653754336). Rigen [C03–C08 y UDA04/05 de UD-02](https://github.com/robdor80/Videojuego_StarTrek/blob/757f83c49018951a625502f2a60c9494a5385257/proyecto/docs/architecture/host/UD_02_CONTRATOS_UNIVERSO_DINAMICO_v1_2026-11-29.md).

## Persistencia y autoridad

El candidato usa operaciones de compromiso en la cola y los recibos de Timeline. El ID de propuesta identifica el compromiso. El ID de alta identifica cada reserva. El ordinal de etapa se interpreta dentro del compromiso. Cada confirmación lleva cursor y generación esperados, autor, procedencia y causa. Los mapas de consulta se reconstruyen en orden de ejecución a partir de los recibos confirmados del nuevo tipo. El presupuesto existente carga los datos canónicos y el espacio de cada recibo.

Se requiere CRPGTIME v7 opt-in porque los lectores v6 validan una unión cerrada y el nuevo tag tiene significado autoritativo. El diseño mantiene la cabecera v6, la política temporal y de orden, los codecs SAVE y el CRC-32C. La versión de raíz distingue el nuevo tag. La migración valida v6 antes de crear una copia v7 y valida la copia. Los bytes de una campaña anterior se conservan al recuperar y guardar en su modo original. History v1 rechaza las raíces extendidas.

La autorización I2 se comprueba por operación. La transición de aceptación es explícita. Los campos de participación, reserva y procedencia aportan contexto al autorizador. El relevo y la recuperación incrementan la generación y preservan el cursor. Los efectos sobre propiedades tipadas usan la transacción existente con el recibo de etapa en la misma frontera. La entrega conserva la identidad durable existente de campaña/linaje, evento y destinatario.

## Ventanas y recursos

La ejecución se limita a `[inicio, fin)`. Existe una orden de vencimiento a `fin` en la clase de control de Timeline. El alta de un compromiso exige que esa frontera esté admitida antes de que confirme la propuesta. Las reservas se adquieren a partir de una capacidad registrada sobre una entidad existente, se debitan al consumir y se liberan explícitamente o al cerrar el compromiso. Una liberación devuelve capacidad retenida. Un consumo reduce capacidad y se conserva al cerrar, relevar y volver a cargar. La asignación autorizada que ocupa capacidad gana según la clave de agenda. La reserva de capacidad inmediata protege el recurso desde su confirmación. Las políticas pueden programar altas futuras para ventanas sucesivas.

## Transferencia de investigaciones

INV-03/05 aportan precedencia, interrupción e índices locales. INV-07 aporta distinción entre hecho confirmado y su exposición. INV-08 aporta la conservación del trabajo acreditado. INV-09 aporta ventanas, deduplicación y relevos autorizados. INV-10 aporta la distinción entre práctica y obligación. INV-11.01 aporta fronteras e integración temporal exacta. INV-11.02 aporta identidad del procedimiento, capacidad y relevo con revalidación. INV-14 aporta casos candidatos de frontera documentados, pendientes de validación de dominio. INV-15 aporta el consumo que se preserva incluso cuando un resultado científico sea negativo. Se mantiene la transferencia documental y el grado de ratificación en el [Control Maestro](../control/ud-id-control-maestro.md) y en la [hoja de ruta](../control/ud-roadmap-id-transfer.md).

## Contrato de estados y efectos

| Estado anterior | Orden confirmada | Resultado |
|---|---|---|
| Sin propuesta | Proponer con participante, ventana válida, etapas y vencimiento ya encolado | Propuesto |
| Propuesto | Aceptar con la autoridad exigida por el dominio | Aceptado |
| Aceptado | Programar | Programado |
| Programado | Iniciar dentro de la ventana con el participante asignado | Activo, generación 1 |
| Activo | Interrumpir con cursor y generación vigentes | Interrumpido |
| Activo con una reserva en uso | Liberar o revocar esa reserva | Interrumpido desde ese tick |
| Interrumpido | Recuperar con el mismo participante o relevar a un participante autorizado | Activo, siguiente generación y mismo cursor |
| Activo | Confirmar etapa, citando el inicio de su generación y el checkpoint anterior cuando exista | Activo, siguiente cursor |
| Activo con cursor final | Completar | Completado y liberación de reservas retenidas |
| Activo o interrumpido | Registrar fracaso | Fallido y liberación de reservas retenidas |
| Cualquier estado abierto | Cancelar | Cancelado y liberación de reservas retenidas |
| Cualquier estado abierto | Vencimiento en el extremo exclusivo | Vencido y expiración de reservas retenidas |

El vencimiento se admite con el ID de la propuesta como asociación. Su fecha y emisor deben coincidir con la propuesta. Hay un único vencimiento por compromiso y la propuesta sólo confirma si tiene ese trabajo pendiente. El vencimiento deriva de la ventana ya autorizada y puede ejecutarse aunque el actor original esté indisponible. Las órdenes ordinarias conservan las comprobaciones de autoridad, prevención y recibo de I2. La revocación del permiso de una solicitud usa I2. La revocación de una reserva libera capacidad y, si estaba en uso, interrumpe el compromiso.

La reserva retiene capacidad desde su confirmación. Existe una capacidad registrada por identidad de recurso y se permiten hasta 64 reservas vivas por compromiso. La disponibilidad se calcula como capacidad restante menos retenciones. Un checkpoint puede requerir una reserva vigente y consumir otra. El perfil tipado debe confirmar el movimiento del recurso consumido con una transferencia conservativa. La prevalidación del checkpoint no muta el ledger y la publicación local posterior a la transferencia no reserva memoria. El perfil neutral registra el consumo de su capacidad abstracta. La autoridad de declararla, la capacidad efectiva del dominio y las validaciones sobre el inventario tipado se ejercen en las rutas de autorización y transacción correspondientes. Una devolución es una orden de compensación independiente que cita el consumo. En modo tipado exige la transferencia inversa y pasa los validadores actuales. Cada reserva admite una sola devolución y conserva el ID de consumo.

La recuperación conserva las etapas confirmadas y cambia la generación de ejecución. El relevo además cambia el participante y deja la autoría de cada etapa en su recibo. Un reintento I2 conserva la operación del compromiso, su cursor y su generación. La acreditación temporal suma sólo los intervalos activos hasta el checkpoint y conserva los tramos efectivamente ejecutados antes de una interrupción. Los presupuestos de acciones, efectos y eventos siguen siendo los de la agenda. Los receptores mantienen su deduplicación durable antes del ACK.

## CRPGTIME v7

La cabecera tiene 224 bytes antes de SAVE. La versión de raíz vale 7. La política de orden sigue siendo 3 y la de tick sigue siendo 1. Se conservan las secciones v6, el formato de recibo de 36 bytes, la codificación de causas y el CRC. El tag 6 añade una operación de 98 bytes seguida, si procede, de una transferencia con la representación del tag 2 y de las causas y metadatos I2 en sus posiciones ordinarias.

| Orden en el tag 6 | Tamaño | Campos |
|---|---:|---|
| 1 | 1 | Operación |
| 2 | 64 | Compromiso, reserva a mutar, reserva requerida, participante, recurso, inicio, fin y cantidad |
| 3 | 8 | Cursor y generación como uint32 LE |
| 4 | 24 | Principal, autoridad y procedencia |
| 5 | 1 | Indicador de transferencia tipada |
| 6 | Variable | Transferencia, causas y metadatos I2 según las banderas |

El replay comprueba forma, identidad, precedencia, límites, recibos y legalidad de los efectos locales confirmados. Reconstruye sólo la proyección de compromisos y reservas. El SAVE contiene el efecto tipado confirmado y se valida con su perfil. No se vuelve a aplicar una transacción tipada durante la reconstrucción. Las clases de legado, cruces y cambios I3 conservan las prioridades anteriores. Un cambio de tasa inducido por un dominio puede seguir a un recibo de interrupción mediante una causa explícita.

La lista de operaciones del payload usa valores consecutivos del 1 al 17 siguiendo el orden de `CommitmentOperation` en la cabecera. Los índices sólo contienen identidades emitidas. Cada operación localizada consulta pocos mapas con coste logarítmico en el número de registros relevantes. Un cierre recorre las reservas vivas de ese compromiso. La cola, el límite de pendientes y la reserva de espacio para recibos se comparten con I1–I3. Validar y restaurar vuelven a recorrer el historial y ordenan las claves según el mismo criterio de Timeline. El coste del perfil de validación tipada sigue dependiendo de si el pack habilita el índice.
