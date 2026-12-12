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
