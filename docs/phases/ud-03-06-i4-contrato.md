# UD-03.06 I4 · Contrato técnico P19–P24

Base auditada en `c748d38c042575fa5ed61dc7d3a0ddcb5ec08b43`, PR #75, CI posfusión #680. La [ratificación definitiva](https://github.com/robdor80/CoreRPG/pull/75#issuecomment-7724758165) conserva los perfiles acumulados de P14B, P16B y P17B. Este contrato fija el diseño y los oráculos previos a la implementación. El expediente G4 recogerá el alcance acreditado.

## Fuentes y frontera real

[Arquitectura](../architecture.md), [Control Maestro](../control/ud-id-control-maestro.md), [mapa de transferencia](../control/ud-roadmap-id-transfer.md), [I0](ud-03-06-i0-roadmap.md), [D01/D02](ud-03-06-i0-d01-d02-audit.md), [D03–D05](ud-03-06-i0-d03-d05-architecture.md), [D06–D08](ud-03-06-i0-d06-d08-domain.md) y [D09/D10](ud-03-06-i0-d09-d10-g0-i1.md). Se mantienen las garantías de UD-C01–C08 y las puertas [G1](ud-03-06-i1-g1.md), [G2](ud-03-06-i2-g2.md) y [G3](ud-03-06-i3-g3.md), con sus contratos [I1](ud-03-06-i1-contrato.md), [I2](ud-03-06-i2-contrato.md) e [I3](ud-03-06-i3-contrato.md).

X4 aporta el lote productivo con capacidad, bloqueos y saldo verificable. Kenshi aporta la separación entre aptitud adquirida, capacidad efectiva y atribución por trabajo confirmado. INV-15 y D08 exigen consumos reales, evidencia incluso ante fracaso y autorización posterior independiente de la evaluación. [X4](../investigacion/INV-05_X4_Foundations/03_Diseno_y_experimentos.md) · [Kenshi](../investigacion/INV-08_Kenshi/04_Arquitectura_y_validacion.md) · [INV-15](../investigacion/INV-15_Innovacion_Autonoma/06_Dictamen_final_Control_Maestro.md)

`AgendaCommitmentStep` admite actualmente un solo `AgendaTransfer`. `CommitmentLedger` admite una sola reserva consumida por checkpoint. Sus capacidades existentes sirven para instalaciones y herramientas. `TypedState::apply(CompositeTransaction)` valida todos los efectos antes de publicar, incluido el caso de varios ajustes de tamaño fijo. Se puede ampliar la publicación local sin clonar la campaña ni encadenar transacciones.

## P19–P20 · Escritor, saldo y etapas

Las existencias fungibles residen en propiedades numéricas tipadas de entidades de inventario. Cada cuenta tiene una identidad estable y una cantidad en unidades enteras crudas. El esquema versionado del producto define unidad, capacidad, identidad de recurso y atributos de propiedad y custodia. Las existencias individualizadas utilizan identidades y estructura del mundo. La futura producción es una intención y nunca una entrada en existencias.

Una reserva material apunta a una cuenta existente. El índice de reservas reconstruible contiene cantidades retenidas y el total reservado, derivado de recibos. La disponibilidad se calcula al validar contra el saldo tipado. Las reservas de capacidad continúan usando la infraestructura de I2. Los permisos de inventario y los de capacidad se revalidan en agenda. La consulta de saldo requiere visibilidad de la cuenta.

Un checkpoint material contiene un vector acotado y canónico de débitos con sus reservas y créditos. La clave del checkpoint, la versión y sus aristas causales identifican la operación. La validación exige que cada reserva esté viva, pertenezca al compromiso y cubra exactamente su débito. Un ajuste compuesto publica el vector completo. Tras su éxito, consumir reservas y avanzar el cursor es una operación sin asignaciones ni rechazos. Cualquier fallo antes de la publicación deja saldo, reservas y cursor intactos. Las validaciones de unidad, procedencia, máximo cuantitativo y restricciones del producto se aplican antes del commit. Los balances se reconstruyen con recibos aceptados. La unidad se conserva para movimientos y el vector declarado rige las transformaciones.

## P21–P24 · Aplicación

Las recetas son procedimientos versionados. Instalación, herramientas y trabajo reusan la capacidad, cualificación, decisiones, cobertura y ventanas de I1–I3. La instalación puede actuar como entidad en procedimientos automáticos. La autorización del producto valida el patrón y los límites tecnológicos. Los insumos, productos, energía, residuos y subproductos se representan con cuentas y cantidades tipadas. Los procedimientos y sus recibos preservan cada prefijo consumido cuando hay interrupción o sustitución.

Una necesidad se observa dentro del ámbito autorizado del actor u organización. La demanda y las órdenes conservan su identidad y sus causas. El producto configura prioridad, factores de productividad y reaprovisionamiento. La decisión valida los medios efectivos al asignar y antes del checkpoint. En un ensayo, diseño, autorización, resultado y revisión son actos distintos. El ensayo clasifica una medición en la frontera de la etapa mediante dos umbrales declarados. Los débitos son comunes a los resultados y los créditos pueden depender del resultado, que se registra en el recibo. Una revisión no habilita automáticamente una nueva receta.

Las tres verticales requieren saldos independientes: fabricación artesanal con interrupción y sustitución, fabricación bajo demanda sin operario permanente y ensayo favorable/desfavorable con revisión. Los límites de política y los cortes temporales son entradas de las pruebas, incluida la restauración de reservas pendientes y del prefijo confirmado.

## Persistencia y verificación

El perfil productivo amplía la versión exterior de agenda a CRPGTIME15. Conserva el encuadre SAVE12 cuando usa el bloque de continuidad de I3. Las modalidades anteriores siguen seleccionándose por su descriptor. La activación sobre campaña existente se hace en copia y debe validar el manifiesto productivo, índices, recibos y reservas antes de publicar el destino. D05 conserva 64/64/32/256 MiB para estado tipado, agenda, orígenes y raíz técnica.

El primer oráculo parte de A=10, reserva A=4, checkpoint A−4/B+2, cierre A=6/B=2 con reserva consumida. Añadir varios débitos, energía, productos y subproductos. El oráculo deriva el saldo por cuenta y recurso desde el estado inicial y los movimientos aceptados. Incluye fallo tardío del lote, falta de medios, doble reserva/consumo, revocación, interrupción, reanudación, fallos de asignación, archivo corrupto y equivalencia bajo partición temporal. R3 conserva toda la densidad ratificada a 10.000 NPC y agrega carga productiva reproducible con persistencia activa. C07 mantiene p95/p99 10/25 ms por lote de 64, RSS incremental 256 MiB, p95 guardar/restaurar 3 s y archivo 128 MiB. R5 conserva su carácter diagnóstico.
