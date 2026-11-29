# UD-03.02 I2 — Estado persistente, ciclo vital y transacciones

Base autorizada `5c16efb7d4fda096abd45aeeb44e81177c467617`. La activación, los efectos y la persistencia de I2 son privilegiados. [UD-03.02](ud-03-02-typed-state-effects.md), [I1](ud-03-02-i1-typed-schema.md) y [UD-02 C01/C03/C08](https://github.com/robdor80/Videojuego_StarTrek/blob/757f83c49018951a625502f2a60c9494a5385257/proyecto/docs/architecture/host/UD_02_CONTRATOS_UNIVERSO_DINAMICO_v1_2026-11-29.md).

## API y autoridad

| API | Garantía |
| --- | --- |
| `TypedState::activate(WorldState&, const Timeline&, const Profile&, enrollment)` | Vincula una identidad de campaña opaca de 16 bytes (todos cero es inválido), el registro inmutable de I1 y un validador nativo enlazado identificado y versionado. El host asigna una identidad nueva y conserva su unicidad entre campañas. Admite mundos preparados en memoria con agenda vacía. El candidato valida enrollment y propiedades antes de incrementar una vez la revisión. |
| `TypedState::entity`, `property`, `campaign` | Lectura privilegiada. La propiedad distingue perfil ausente, ID no emitido, ID sin enrollment, campo desconocido, valor ausente y valor presente. Una lista vacía o un cero son presentes. El llamador consume las vistas antes de publicar otra versión del estado. |
| `TypedState::apply(WorldState&, const Transaction&)` | Entrada reservada a un host de confianza que resuelve principal, actor, autoridad y procedencia. Comprueba campaña, contrato 1, revisión exacta y actor activo. Aplica en orden set, unset opcional, delta crudo y cambio de ciclo vital. Devuelve revisión antes/después. El ID de petición se comunica al validador y aún carece de deduplicación durable. |
| `Persistence::capture/validate/serialize`, `deserialize_typed` | API Core para el snapshot SAVE. Captura v4 si existe perfil y retiene una versión inmutable del estado. El decode v4 exige el perfil confiable. |
| `CampaignPersistence::deserialize_typed/restore_typed/load_typed` | Entrada pública de restauración v4 a través de CRPGTIME v2 con el reloj y RNG. La restauración verifica datos completos antes de cambiar los tres destinos y aplica el validador de restore. |

El enrollment explícito es una lista estrictamente creciente de IDs emitidos y un conjunto por entidad de claves de propiedad estrictamente crecientes. Se comprueba todo el enrollment antes de validar referencias, por lo que puede nombrar un destino posterior en la lista. Los destinos deben estar registrados con el tipo exacto. Se permite conservar referencias a entidades inactivas o fallecidas como identidad, y el dominio puede restringir sus usos. El registro de ciclo vital consiste en activo, inactivo y fallecido. Fallecido es terminal también para los efectos sobre sus propiedades. Los IDs previos sin enrollment conservan ciclo vital sin registrar. La residencia en History se consulta por su propia API y la reserva latente sigue siendo agregada.

El descriptor guarda mutabilidad y visibilidad. Se pueden inicializar campos de solo lectura en activación. Las mutaciones requieren `effect_mutable` y los valores nuevos se verifican por completo según el registro. Las vistas de observador e IA conservan su contrato histórico. `authorized_observation` queda como política declarada para un proyector de una etapa posterior.

El validador recibe una vista const de base y candidato, acotada al actor y los IDs afectados en un lote (65 máximo). En activación y restore se llama con una entidad por vez y sin transacción. Un validador ausente o de versión incorrecta provoca rechazo. El validador puede emitir false o lanzar. Es código de confianza enlazado por el host, con prohibición contractual de I/O, reloj de pared, RNG, reentrada o mutación. C++ dentro del mismo proceso comparte privilegio técnico y corresponde al host controlar la sesión y excluir concurrencia.

En activación y restauración el dominio puede verificar reglas de una entidad, como la consistencia entre sus valores, su tipo y su estado vital. En esas fases no tiene vista anterior y una referencia almacenada solo identifica al destino. Por su parte, Core resuelve esas referencias contra el enrollment completo y comprueba estructura, tipos, cardinalidad y obligatoriedad. Las llamadas individuales no prueban unicidad global, simetría de vínculos, compatibilidad entre campos de dos entidades ni presupuestos agregados. En `apply` el dominio puede comparar base y candidato en el alcance del actor y las entidades afectadas. I3 necesitará declarar los participantes y las dependencias de lectura con cotas y autorización explícitas, y validar su estado combinado antes de confirmar transferencias o efectos estructurales.

## Staging, aritmética y recursos

`WorldState` posee una versión inmutable de las tablas esparsas de enrollment y propiedades. Los vectores están ordenados por EntityId y por par EntityId/PropertyId. Sus claves y átomos textuales apuntan exclusivamente al registro I1 que la versión posee. Las listas son buffers const compartidos. La activación copia toda entrada prestada antes de publicar. Una copia del mundo comparte la versión inmutable. Cada transacción copia solo las tablas tipadas y comparte el esquema, el descriptor y las listas intactas. Los arrays de referencias y alcance del validador son limitados por las cotas I1/I2. El mundo histórico no crea almacenamiento de perfil y su construcción vacía sigue siendo constexpr en C++20.

Validación estructural, conservación y dominio se completan en el candidato. El resultado se forma con escalares y se intercambia la versión sin asignaciones adicionales. El commit incrementa la revisión una vez por lote aceptado, incluso si algunos efectos son idempotentes. Fallos después de modificaciones intermedias preservan revisión, IDs, tablas, RNG, reloj, Timeline y bytes capturables. Los métodos de edición legacy de `WorldState`, ActionEngine, resolve_roll y Timeline rechazan el perfil tipado; Simulation delega sus acciones al mismo ActionEngine. La asignación C++ a un destino tipado conserva ese destino. Copiar o mover la propiedad de un mundo entero a un contexto independiente sigue siendo posible. El movimiento constructor prepara primero los vectores vacíos para propagar fallos del STL con iteradores comprobados.

Los deltas son una magnitud u64 y dirección explícita en unidades crudas del descriptor. La traslación de i64/punto fijo al intervalo ordenado u64 permite comprobar ambos extremos incluso para una diferencia de 2⁶⁴−1. Los límites de descriptor se validan después de cada efecto. La conservación de I2 compara suma exacta por regla y por entidad afectada, con un acumulador de 64 bits y acarreo de 32 bits. El sesgo de valores firmados se cancela entre los miembros idénticos de antes y después. Se permiten cambios compensados entre propiedades de una misma entidad. Una transferencia que requiera comparar participantes de entidades diferentes queda para I3.

| Recurso I2 | Límite |
| --- | ---: |
| Entidades con enrollment | 65.536 |
| Propiedades presentes | 262.144 |
| Elementos acumulados de listas | 262.144 |
| Efectos por lote | 64 |
| Sección tipada en un SAVE | 16 MiB |

Las tres primeras cotas controlan tablas y acumulación de colecciones independientemente del máximo ID emitido. Se comprueban conteos antes de reservas y topes de colecciones durante la decodificación. Se mantienen los máximos históricos de persistencia exterior, RNG, población y agenda. El banco tipado mide un lote exitoso y uno rechazado al final por el dominio, incluyendo copia y validación. El perfil histórico del banco UD-03.01 se ejecuta aparte.

## Wire SAVE v4 y CRPGTIME v2

SAVE v4 conserva magia `CRPGSAVE`, versión u32 4, política RNG u32 1 y todos los campos y registros de la versión 3 en su orden anterior. Inserta una longitud u64 de sección tipada después del último conteo, al final del encabezado de 104 bytes. Los registros legacy siguen en el orden de v3 y a continuación viene la sección tipada. Los cuatro bytes finales son CRC32C Castagnoli reflejado de todos los bytes precedentes. Los campos multi-byte son little-endian.

- Cabecera de la sección tipada de 48 bytes. CampaignId (16 bytes), ID de validador u64, versión de validador u32, huella I1 u64, longitud de descriptor u32, conteo de enrollment u32 y conteo de propiedades u32.
- Descriptor exacto de I1 con su prefijo de dominio, formato de huella, namespace y versión. La codificación para huella y para almacenamiento comparte el mismo emisor. El lector comprueba ID, versión de validador, FNV y luego todos los bytes contra el registro esperado. Un FNV declarado igual con descriptor distinto se rechaza.
- Enrollment. Por registro, EntityId u64, índice de tipo u16 en el registro canónico y ciclo vital u8 (1 activo, 2 inactivo, 3 fallecido).
- Registro de propiedad. EntityId u64, índice de propiedad u16 dentro de su tipo y valor. Tags u8. `1` booleano seguido de 0/1 u8. `2` i64 seguido de bits en complemento a dos u64. `3` u64 seguido de u64. `4` punto fijo seguido de importe crudo de 64 bits. `5` enum seguido de índice u16 en los símbolos canónicos. `6` referencia seguida de EntityId u64. `7` lista seguida de conteo u16 y los átomos etiquetados en el orden del valor. Unidad, escala y tipo del destino vienen del descriptor exacto. Los índices solo son canónicos con ese descriptor. Ausencia implica ausencia de registro.
- CRPGTIME v2 conserva el encabezado de 44 bytes, el tick u64, política de tick 1 y el CRC32C exterior. Su payload es SAVE v4 y exige cero registros de agenda. CRPGTIME v1 sigue leyendo exclusivamente SAVE v1–v3 y sus tags históricos. Un SAVE v4 puede decodificarse para inspección privilegiada sin el envelope. Solo la restauración de campaña publica un destino v4, junto con el reloj.

Validación de magic, versión, longitudes, límites y checksums precede a las asignaciones dependientes del contenido. El decode exige claves canónicas, referencias resueltas y requeridas presentes. En restore se prepara el mundo con un catálogo confiable si la sección legacy lo exige, sus streams y el reloj, y se valida el dominio antes de publicación. El destino tipado exige el mismo perfil confiable. Cargar legacy sobre destino tipado o bajar la versión de un snapshot que posee datos v4 se rechaza. Los checksums detectan corrupción. La decisión de aplicar un guardado y autorizar cambios es del host privilegiado.

## History v1 y compatibilidad de consumidores

History v1 rechaza mundos y snapshots v4 al migrar, publicar, consolidar o validar. Recover rechaza un destino tipado antes de tocar el archivo y un checkpoint v2 antes de deserializarlo. La lectura de segmentos rechaza hechos SAVE v4. Se conserva la reducción high16/low48. La activación se bloquea para proyecciones que pasan por History y para mundos restaurados por la API legacy. Esto cubre también el caso de extraer el checkpoint o exportar la proyección como bytes legacy y volver a cargarla. Esos bytes pueden ser indistinguibles de un guardado completo en v1–v3. La vía futura de migración requiere confirmar procedencia y residencia antes de permitir activación. El host conserva la responsabilidad de escoger el formato correcto de guardado legacy, tal como define History v1.

La marca del mundo se fija al entrar en la escritura de `CURRENT`, después de la última frontera comprobada de prepublicación. El reemplazo del archivo puede haberse aplicado antes de que un flush, un cierre o una operación de plataforma reporte un error. También puede interrumpirse el proceso antes de confirmar la nueva generación en memoria. En ambos casos la marca se conserva y niega activar o cargar un perfil tipado sobre ese mundo. La recuperación lee y valida la generación publicada. Incluso tras recuperarse, el mundo sigue siendo una proyección de History v1 y conserva el bloqueo de perfil tipado. La marca sigue al valor en copias, movimientos y swaps. Las restauraciones legacy se marcan independientemente de si el guardado se capturó antes o después de ese punto. Un fallo verificado antes de intentar publicar no cambia la elegibilidad de un mundo preparado en memoria. Véase [la revisión de auditoría](ud-03-02-i2-post-audit.md).

HOST/Star Trek `757f83c49018951a625502f2a60c9494a5385257` verifica su pin y F04 exige Timeline vacía. Nimroel `223f1e49adfbc73be6a80c6ce36e7aab506450c2` restaura el mundo y RNG mediante SAVE v3 en V001. Los puentes actuales deben permanecer en modo legacy. Las pruebas con el candidato reconstruyen las dependencias C++ en laboratorios aislados. Identidad declarada de pin y dependencia efectivamente enlazada se verifican como datos distintos.

## Reproducción y traspaso

Los fixtures de pruebas incluyen energía/equipo y reserva/reparación con políticas diferentes, oráculo binario generado independientemente, dos procesos, fallos de asignación y guardias de History. Los resultados, SHA exacto, CI, comparaciones y limitaciones de ejecución se conservan en la PR Draft y el paquete de evidencias de auditoría. Los oráculos de UD-03.01 se leen desde sus originales o copias aisladas. El runner de rendimiento tipado es independiente de `benchmarks/dynamic-universe`.

```powershell
cmake -S benchmarks/typed-state -B "$lab/typed-build" -G 'Visual Studio 18 2026' -A x64 "-DCORERPG_SOURCE=$candidate"
cmake --build "$lab/typed-build" --config Release --parallel 2
python -B benchmarks/typed-state/run.py --exe "$lab/typed-build/Release/typed_bench.exe" --out "$lab/typed-results"
```

El banco tipado ejecuta dos procesos por tamaño, con cinco muestras de calentamiento y 30 de lote, rechazo tardío, guardado y carga. Guardado incluye captura, serialización, escritura y flush. Carga incluye lectura con caché de Windows, decode, restore y validación. El p99 nearest rank de 30 observaciones es el máximo. La memoria proviene de Working Set del proceso antes del montaje, después del enrollment y en el pico. El vector de entrada se libera tras el enrollment, aunque el proceso puede conservar páginas. Son entidades tipadas de fixture y el banco no mide comportamiento autónomo.

I3 requiere crear/relacionar/contener por efectos, resolver referencias locales en el candidato, componer transferencias multi-entidad y demostrar conservación, precedencia y rollback al final de lotes mixtos. History tipada, agenda nueva, exposición tipada a observadores y actualización de pins conservan sus puertas de diseño y aprobación.
