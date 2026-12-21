# I7-A · Preflight de continuidad

[Acta vinculante de Control Maestro, REV-01](https://github.com/robdor80/CoreRPG/pull/84#issuecomment-7927216541) sobre `3a861a5017908b007db61dbf80a6343df7a3afee`. Se concreta el [§4](ud-03-06-i7-contrato.md#4-decisión-de-persistencia-que-requiere-ratificación) antes de despachar continuaciones autónomas. Las pruebas de protocolo construyen entradas deliberadas para aislar las condiciones de Data. Las verticales de decisión tienen que ejecutarse aparte.

## P2 · Corte y procedencia

La activación explícita de TIME17 valida en copia y devuelve `Migration.activation_id`, último ID admitido al tomar la copia. La restauración exige ese dato de identidad de campaña junto al linaje confiable. No se toma del pack ni se debe derivar de la imagen a comprobar. Se coteja con el anexo y el último ID presente antes de publicar. Un valor cero corresponde a una agenda vacía al activar. No se utiliza el tick de ejecución para clasificar el origen. Una orden histórica puede surtir efecto después del corte. Conserva su resultado, pero esa ejecución por sí sola no inicia adaptación. Las cancelaciones anteriores siguen cerradas. Una revocación nueva exige su propio acto aceptado. No se convierte un aviso en concesión.

Anexo en el descriptor, separado del catálogo I6, en orden little-endian. Versión 1 u32, corte u64, longitud u16, manifiesto del pack de 1–4096 bytes. El primer byte indica plazo positivo de recuperación en ticks, los restantes identifican la política del producto. Se compara la secuencia completa. Cargo adicional real 15–4110 bytes en tipado y raíz. Sin actividad nueva, TIME18 sigue siendo una versión distinta. Se conserva SAVE12 y el esquema personal 7. El lector I6 requiere TIME17. Ambas rutas de captura seleccionan el perfil explícito.

## P2 · Identidad y cercado

El hito confirmado se identifica por trabajo de origen, ordinal lógico acumulado y recibo aceptado del checkpoint del tramo. Se excluye el desplazamiento por tránsito. Autor y receptores se leen del acto original y su audiencia. El crédito de cada receptor sigue deduplicado por evento y receptor. Un cambio de método debe coincidir en la parte acreditada, receta, patrón y participación. El candidato nuevo necesita permiso propio, el actor excluido no puede consumir la generación y un checkpoint viejo en cola pierde el cercado. El ACK conserva el evento y el receptor, la credencial de entrega se vuelve a emitir al abrir. No se modifica la custodia por relevar al ejecutor.

## P3 · Tabla cerrada

Tag privado 11 sólo TIME18, longitud u32 exactamente 52, sin lifecycle. Cuerpo en el orden del contrato. Clase, motivo, intento y reactivaciones u8, origen, tramo, anterior, causa y fin u64, generación y cursor u32. Se exigen de una a cuatro asociaciones únicas ordenadas con ID previo para las referencias no nulas, colapsando coincidencias. Origen, causa, generación y fin positivos. Tramo cero sólo antes de admitir trabajo de proyecto y con cursor cero. Cursor de trabajo 0–8, intento 1–3 y reactivaciones 0–2.

| Clase | Clave de agenda | Campos y referencia | Recibo terminal del enlace |
|---|---|---|---|
| 1 suspensión | control 0 | Motivos 1–6, anterior cero en la primera, tick anterior al fin | accepted, sin delta |
| 2 revisión | decisión 5 | Motivos 1–6, anterior obligatorio, tick anterior al fin | accepted, sin delta |
| 3 continuación | autónoma 2 | Motivos 1–6, anterior obligatorio, actor entrante, tick anterior al fin | accepted, sin delta |
| 4 abandono | control 0 | Motivos 1–9, anterior si hay cadena, hasta el fin inclusive | accepted, sin delta |

Los enlaces no tienen tirada, intervención ni efectos. Un recibo de enlace acredita su propio hecho. Sólo los actos de los dominios acreditan efectos. El cargo por registro incluye 28 bytes comunes, 4 de longitud, 52 de cuerpo, 9 por causa y 36 de recibo futuro. Los cuatro importes son 129, 138, 147 y 156 bytes. Las pruebas usan un vector literal independiente, truncados, campos inválidos, 0–5 causas, lectura con cuota exacta y ±1 byte, catálogo y versión incorrectos, y descriptor mínimo, máximo y adyacentes.

[Vectores y pruebas](../../tests/adaptation_test.cpp) · [codec](../../src/adaptation.hpp) · [prefijo](../../src/adaptation_prefix.hpp) · [migración](../../src/psychology_persistence.cpp)
