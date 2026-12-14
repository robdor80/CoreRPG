# UD-03.06 I1 · Contrato técnico y preflight G1

Base `d0557ff30075670b7048fdc49bb47833c9e1a8bb`. Rigen [G0](https://github.com/robdor80/CoreRPG/pull/72#issuecomment-7693119339), D05 y los contratos C01–C08. Gate G1 pendiente de evidencia y ratificación.

## Política de almacenamiento y formato

El perfil optativo de autonomía usa SAVE10/CRPGTIME12. TIME12 conserva la cabecera de 224 bytes del perfil B4. SAVE10 conserva la cabecera extendida de SAVE9. Los dos CRC32C cubren las mismas regiones de sus respectivos marcos. La versión exterior selecciona el perfil antes de interpretar la agenda o admitir tamaños. El bloque personal usa esquema 5, mantiene la proyección B4 e incorpora la sección de autonomía. La ruta residente antigua conserva su política y su imagen canónica. La conversión de copia desde TIME11 valida íntegramente el original con su perfil histórico, vincula el perfil ampliado, comprueba los cargos y conserva los identificadores, el reloj y el prefijo causal. Sólo publica tras verificar el candidato. Los lectores anteriores rechazan las versiones nuevas. Los marcos internos de transcodificación carecen de validez como archivos públicos.

| Perfil | Sección tipada | Agenda con reservas | Orígenes | Archivo raíz |
|---|---:|---:|---:|---:|
| Histórico | 16 MiB | 16 MiB | 32 MiB | 64 MiB |
| Autonomía | 64 MiB | 64 MiB | 32 MiB | 256 MiB |

La admisión conjunta carga cabeceras, CRC, estructura, reserva íntegra de agenda, 16 bytes por stream reservado, sección tipada y orígenes. Cada delta se compara con el resto disponible antes de sumar o multiplicar. Las reservas corporales, sociales, episodios y receptores se incluyen aunque todavía carezcan de bytes materializados. El lector aplica también los límites más estrechos del llamante antes de reservar. Las cuotas de orígenes mantienen el mismo valor y las mismas garantías en ambas versiones. Se conservan los límites de conteo. C07 mantiene la referencia de archivo de 128 MiB, RAM incremental de 256 MiB, 10/25 ms p95/p99 por 64 y 3 s p95 en guardado durable y restauración.

## Frontera de decisión y persistencia

La agenda única activa la evaluación por actor y causa. El selector recibe la proyección personal y un catálogo versionado acotado. Compara clase de obligación, prioridad, suma entera y clave estable. Los filtros preceden la utilidad y se aplican de nuevo al publicar. La continuidad conserva una propuesta elegible mientras la mejora no supere la histéresis y siga vigente su ventana. Las propuestas y recibos citan su wake y tienen idempotencia por identidad causal. La etapa de publicación comprende la intención y su reserva bajo el mismo escritor. Una evaluación consume presupuesto de avance y carece de efecto material. La finalización, las actividades y los créditos se acreditarán en I2.

El expediente de G1 documentará los campos exactos de las filas y del payload de wake, la matriz P01–P06, el corte exacto del fixture activo, los oráculos independientes y la evidencia del candidato. El preflight de almacenamiento se ejecuta en esta rama antes de introducir lógica que dependa de su cuota. Se mantiene D-06-STORE para UD-03.07.
