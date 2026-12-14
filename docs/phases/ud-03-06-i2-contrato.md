# UD-03.06 I2 · P07–P12 · Contrato G2

Base `b8d7daeea9da3869198c2eef5d122481b257dd3e`. [G0](https://github.com/robdor80/CoreRPG/pull/72#issuecomment-7693119339) y [G1](https://github.com/robdor80/CoreRPG/pull/73#issuecomment-7696541092) ratificadas. Alcance Core/headless. Se mantiene la decisión D05, con techos técnicos de 64/64/32/256 MiB para tipado, agenda, orígenes y raíz y deuda D-06-STORE a .07.

## Criterios congelados antes del banco

R1 profundo 1.000, R3 prioritario 10.000 y R5 diagnóstico 30.000. Base activa G1, semilla 3505, cuatro olas de decisión del 10, 25, 50 y 100 %. R3 conserva los 84.259 episodios, 41.250 valoraciones, 19.999 objetivos, 10.000 cuerpos y 10.001 anclas de partida. Se exige al menos una contribución acreditada por cada residente y actividad pendiente al guardar, con reanudación efectiva. Incluir reserva y ocupación, interacción voluntaria y aprendizaje. Medir series crudas, percentil de rango superior, lotes de 64 (10/25 ms p95/p99), RSS incremental de todo el proceso (256 MiB), archivo (128 MiB), guardado durable y restauración (30 muestras tras calentamiento, 3 s p95 cada uno). La lectura inmediata usa caché del SO. El diagnóstico de 30k conserva su historia diferenciada. Sin certificación física.

## Frontera de ejecución

Campaign mantiene el escritor y Timeline el orden, la disponibilidad y los recibos. `AgendaCommitmentStep` admite una única `AgendaTransfer` opcional con dos extremos distintos, uno de ellos el actor. No sirve como transacción arbitraria de grupo ni como escritura de conocimiento. Una transformación con varios tramos independientes conserva cada prefijo real, incluyendo los consumos confirmados aunque falle la siguiente etapa. El crédito por receptor pertenece al cursor .05 y su reintento no vuelve a transferir. Los permisos se revalidan, la aceptación es individual y no establece por sí sola un vínculo. G2 pendiente de pruebas y de dictamen. UDA08 acumulada se reserva a G8.
