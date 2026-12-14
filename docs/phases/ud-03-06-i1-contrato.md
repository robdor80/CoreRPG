# UD-03.06 I1 路 Contrato t茅cnico y preflight G1

Base `d0557ff30075670b7048fdc49bb47833c9e1a8bb`. Rigen [G0](https://github.com/robdor80/CoreRPG/pull/72#issuecomment-7693119339), D05 y los contratos C01鈥揅08. Gate G1 pendiente de evidencia y ratificaci贸n.

## Pol铆tica de almacenamiento y formato

El perfil optativo de autonom铆a usa SAVE10/CRPGTIME12. TIME12 conserva la cabecera de 224 bytes del perfil B4. SAVE10 conserva la cabecera extendida de SAVE9. Los dos CRC32C cubren las mismas regiones de sus respectivos marcos. La versi贸n exterior selecciona el perfil antes de interpretar la agenda o admitir tama帽os. El bloque personal usa esquema 5, mantiene la proyecci贸n B4 e incorpora la secci贸n de autonom铆a. La ruta residente antigua conserva su pol铆tica y su imagen can贸nica. La conversi贸n de copia desde TIME11 valida 铆ntegramente el original con su perfil hist贸rico, vincula el perfil ampliado, comprueba los cargos y conserva los identificadores, el reloj y el prefijo causal. S贸lo publica tras verificar el candidato. Los lectores anteriores rechazan las versiones nuevas. Los marcos internos de transcodificaci贸n carecen de validez como archivos p煤blicos.

| Perfil | Secci贸n tipada | Agenda con reservas | Or铆genes | Archivo ra铆z |
|---|---:|---:|---:|---:|
| Hist贸rico | 16 MiB | 16 MiB | 32 MiB | 64 MiB |
| Autonom铆a | 64 MiB | 64 MiB | 32 MiB | 256 MiB |

La admisi贸n conjunta carga cabeceras, CRC, estructura, reserva 铆ntegra de agenda, 16 bytes por stream reservado, secci贸n tipada y or铆genes. Cada delta se compara con el resto disponible antes de sumar o multiplicar. Las reservas corporales, sociales, episodios y receptores se incluyen aunque todav铆a carezcan de bytes materializados. El lector aplica tambi茅n los l铆mites m谩s estrechos del llamante antes de reservar. Las cuotas de or铆genes mantienen el mismo valor y las mismas garant铆as en ambas versiones. Se conservan los l铆mites de conteo. C07 mantiene la referencia de archivo de 128 MiB, RAM incremental de 256 MiB, 10/25 ms p95/p99 por 64 y 3 s p95 en guardado durable y restauraci贸n.

## Frontera de decisi贸n y persistencia

La agenda 煤nica activa la evaluaci贸n por actor y causa. El selector recibe la proyecci贸n personal y un cat谩logo versionado acotado. Compara clase de obligaci贸n, prioridad, suma entera y clave estable. Los filtros preceden la utilidad y se aplican de nuevo al publicar. La continuidad conserva una propuesta elegible mientras la mejora no supere la hist茅resis y siga vigente su ventana. Las propuestas y recibos citan su wake y tienen idempotencia por identidad causal. La etapa de publicaci贸n comprende la intenci贸n y su reserva bajo el mismo escritor. Una evaluaci贸n consume presupuesto de avance y carece de efecto material. La finalizaci贸n, las actividades y los cr茅ditos se acreditar谩n en I2.

El expediente de G1 documentar谩 los campos exactos de las filas y del payload de wake, la matriz P01鈥揚06, el corte exacto del fixture activo, los or谩culos independientes y la evidencia del candidato. El preflight de almacenamiento se ejecuta en esta rama antes de introducir l贸gica que dependa de su cuota. Se mantiene D-06-STORE para UD-03.07.

## Fixture congelado para la primera medici髇 activa

R1 y R3 reutilizan la carga profunda G5 en Release con semilla 3505. R3 comienza sobre 10.000 cuerpos, 84.259 episodios, 41.250 valoraciones, 19.999 objetivos y 10.001 anclas. A continuaci髇 el banco activa cohortes de 1.000, 2.500, 5.000 y 10.000 personas en cuatro ticks consecutivos. Las cohortes se solapan deliberadamente para medir continuidad. Cada residente debe recibir una intenci髇 v醠ida. Se congela un cat醠ogo com鷑 de descanso, pr醕tica y estudio con fronteras a 12, 16 y 20 ticks desde la primera se馻l. Se comparan decisiones emitidas, latencias por avance de 64 unidades y latencias de reserva. Las propuestas carecen de efectos materiales, en consonancia con el alcance de I1. El banco conserva fronteras pendientes durante la prueba de 30 escrituras durables y reaperturas, despu閟 drena hasta la 鷏tima frontera. El proceso recoge pico RSS, bytes de archivo, solicitudes al asignador y cargos internos. Las observaciones de Actions se identifican como Cloud.
