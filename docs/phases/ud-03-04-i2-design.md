# UD-03.04-I2 — Diseño y persistencia

Base `055be3c740999f27552215221d4da5e00da22368`. Alcance P07–P12 de [UD-03.04](ud-03-04-agenda-causality-plan.md). C04 gobierna el orden, la transición y el prefijo. C06 deja la política de actividad en su fase de dominio. C07 mantiene los umbrales de referencia. C08 exige proyecciones autorizadas, ACK separado de los hechos y restauración conjunta. UDA04 se verifica en Core. UDA05 conserva las fronteras de Core y deja la activación F04/H09 en UD-04.

## Agenda, intentos y control

La clave `(due, clase, id)` sigue en el heap único. La clase 0 precede a legado y autónoma. Cancelación e interrupción registran una instrucción sobre un intento pendiente. Revocación registra el retiro de la pareja `(principal, autoridad)` de una solicitud tipada. El control es un terminal en su propio tick. El intento alcanzado queda sin efectos desde ese control y consolida su cancelación al llegar a su propia clave. La identidad del control se conserva en su recibo. Una interrupción posterior al commit identifica un checkpoint confirmado y un siguiente intento separado. Sólo el siguiente puede perder sus efectos. La urgencia conserva el orden por clase, las causas, el watermark y las ventanas.

La caducidad es exclusiva en el tick lógico de procesamiento. Las solicitudes con identidad de intento enlazan al predecesor directo por una causa y sólo se reintentan si su resultado fue terminal y fallido. El ID de raíz identifica el trabajo, la generación distingue el nuevo intento y el ID de agenda deduplica altas por igualdad exacta. La política privilegiada de controles se revalida durante avance. Las acciones tipadas conservan el validador de la transacción y la ruta inversa opt-in.

## Acontecimientos y propagación

Un acontecimiento objetivo es una vista del mismo nodo terminal, con identidad y referencia al recibo de transacción. El índice de orden se deriva de las claves consolidadas. Propagación interna conserva un cursor monotónico en el orden de los acontecimientos y destinatarios declarados, consumible con presupuesto independiente. La entrega antes de ACK se puede repetir con la misma identidad interna. El ACK sólo mueve ese cursor. La sesión lleva su propio recibo y una identidad invalidable por restauración. Se proyecta desde una frontera privilegiada con autorización actual y destinatario explícito. La observación genérica carece de IDs objetivos, causas, revisión y datos privados.

## Justificación y migración del formato

CRPGTIME v4 no tiene representación para control, ventanas de ejecución, generaciones ni cursor de propagación. Un sidecar impediría validar y recuperar conjuntamente mundo, RNG, agenda y entrega. Se introduce CRPGTIME v5 opt-in, con cabecera v4 extendida para el prefijo histórico y el cursor interno. Los registros v5 añaden metadatos de solicitud con longitud acotada y una referencia de intervención en recibos. Los mínimos de carga, las reservas por terminal y el presupuesto mundial se ajustan dentro del mismo límite del archivo. SAVE anidado conserva su formato. La validación reconstruye los índices y comprueba la precedencia de causas e intervenciones, generaciones, cursor, capacidades, longitudes y CRC antes de publicar mediante el intercambio existente. Los cursores de sesión quedan fuera de los bytes.

La migración explícita de copia parte de CRPGTIME v4 validado. Mantiene claves, reloj, causas, recibos y RNG. El prefijo terminal heredado se conserva sin volver a publicarse. Los pendientes heredan su semántica y se consolidan una vez. Validar la reserva adicional antes de instalar. La copia fuente permite volver a cargar el formato anterior. Los lectores y escrituras v1–v4 permanecen disponibles.

## Transferencia de I+D

INV-03 aporta precedencia y preempción. INV-05 aporta generaciones e invalidación localizada. INV-07 aporta separación de antecedentes y exposición. INV-08 aporta crédito de paso confirmado. INV-09 aporta dedup, fanout acotado y proyección. INV-11.01 aporta el oráculo por orden explícito y la continuación. INV-14 aporta la frontera futura de vencimiento y exposición por etapas. INV-10 puede consumir observaciones con procedencia por una frontera autorizada, con profundidad, frecuencia y representación independientes. INV-11.02 puede vincular el trabajo relevado al último paso confirmado y exigir nueva autorización. INV-15 puede registrar un resultado científico negativo como resultado válido de un paso confirmado y preservar sus consumos. Las políticas y los datos de esos dominios siguen en sus incrementos asignados.
