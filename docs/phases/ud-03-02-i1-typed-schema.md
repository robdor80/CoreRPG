# UD-03.02 I1 — Registro de esquemas y valores tipados

Base autorizada `59c6a9f6cdcd0dcf929d1d4ed386c5f0d07ce150`. El registro es una biblioteca de validación privilegiada para descriptores de campaña y valores individuales. [UD-03.02](ud-03-02-typed-state-effects.md) define la división I1–I3. [UD-02, C01/C03/C08](https://github.com/robdor80/Videojuego_StarTrek/blob/757f83c49018951a625502f2a60c9494a5385257/proyecto/docs/architecture/host/UD_02_CONTRATOS_UNIVERSO_DINAMICO_v1_2026-11-29.md) fija la frontera de confianza.

## Interfaz pública

| Interfaz en `corerpg::typed` | Contrato |
| --- | --- |
| `NamespaceId`, `TypeId`, `PropertyId`, `PropertyKey`, `EnumId`, `UnitId`, `ConservationId` | Identidad por bytes. El namespace delimita el registro, el tipo delimita la propiedad y el descriptor del enum delimita el símbolo. Un cambio de versión no cambia el nombre. |
| `SchemaSpec`, `TypeSpec`, `PropertySpec`, `ScalarSpec`, `CollectionSpec`, `ConservationSpec` | Entrada declarativa prestada. El constructor valida un namespace por registro y una versión de esquema `uint32_t` positiva. Un tipo sin campos puede servir de destino de referencia. |
| `SchemaRegistry::build` | Prevalida forma y presupuestos, copia las declaraciones, ordena, rechaza duplicados, resuelve vínculos y calcula la huella antes de devolver un registro. Devuelve `SchemaStatus` y un registro únicamente si finalizan todas las etapas. `std::bad_alloc` se traduce a `allocation_failure`. |
| `schema`, `fingerprint`, `find_type`, `find_property` | Accesos de solo lectura. Las copias del registro comparten el almacenamiento inmutable. El llamador retiene una copia mientras use las vistas y punteros. |
| `ScalarValue`, `ValueView`, `EntityTypeBinding`, `SchemaRegistry::validate` | Comprobación de una propiedad por valor con tipos cerrados y resultado `ValueStatus`. Las vistas de entrada se usan durante la llamada. La validación y las consultas tienen cero asignaciones. |

Identificadores ASCII de 1–64 bytes, con patrón `[a-z][a-z0-9_]*` por segmento. Namespace y unidad admiten segmentos separados por punto. La unidad vacía significa adimensional. La construcción copia todos los bytes de las claves y las listas, incluidas las referencias dentro de los descriptores. Toda vista de C++ de entrada presupone un rango de memoria válido e inalterado durante la llamada.

- Las alternativas escalares son booleano, entero firmado de 64 bits, entero no firmado de 64 bits, punto fijo firmado de 64 bits, símbolo de enumeración cerrada y referencia a `EntityId` con tipo. La construcción de importes enteros exige la misma signedness y una anchura representable. El booleano exige `bool`.
- Los rangos numéricos son inclusivos. El punto fijo representa `raw × 10⁻ˢᶜᵃˡᵉ`, con escala decimal explícita de 0 a 18. La validación exige igualdad exacta de unidad y escala y compara importes crudos. No calcula potencias, reescala, redondea ni suma. Los extremos completos de `int64_t` y `uint64_t` caben en su alternativa.
- La presencia vale opcional o requerida. `std::nullopt` representa ausencia. Cero, falso y una lista vacía son valores presentes. Las listas homogéneas retienen el orden y admiten repeticiones, con cardinalidad inclusiva y elementos escalares. Los dos fixtures usan símbolos y valores estructurados, por lo que este registro no incorpora texto libre.
- Una referencia exige ID distinto de cero y la coincidencia exacta entre tipo declarado, tipo del valor y tipo del destino. La llamada recibe evidencia de resolución de confianza, local a una campaña y a una vista coherente, ordenada por `EntityId` creciente y sin duplicados. El slice debe cubrir los destinos usados. El registro comprueba el slice y distingue un destino sin evidencia de un tipo incompatible. La resolución de entidad y sus permisos corresponde a la capa que produce esa evidencia.
- Mutabilidad `read_only` o `effect_mutable`, visibilidad `privileged_only` o `authorized_observation`. Los valores predeterminados son solo lectura y solo acceso privilegiado. La última opción expresa elegibilidad para una proyección futura con autorización y la validación actual sigue siendo privilegiada.
- Cada regla de conservación declara igualdad de la suma antes y después de una operación autorizada. Sus miembros son claves de propiedades escalares, requeridas, mutables y compatibles en clase numérica, unidad y escala. Una clave puede representar una transferencia de esa propiedad entre instancias. I1 valida la declaración y no evalúa la suma ni selecciona participantes.

## Huella canónica v1

FNV-1a de 64 bits sobre un flujo de bytes con base `14695981039346656037` y multiplicador `1099511628211` módulo 2⁶⁴. La entrada comienza con la clave `corerpg.typed.schema` y un `u32` de formato igual a 1. Cada clave se escribe como longitud `u32` y ASCII literal. Todos los enteros de más de un byte son little-endian. Los extremos firmados se codifican módulo 2⁶⁴.

1. Namespace, versión del esquema `u32`, cantidad de tipos `u32`.
2. Por tipo, ID y cantidad de propiedades `u32`. Por propiedad, ID, un byte para cada uno de presencia, mutabilidad y visibilidad (`0/1` en el orden declarado en la cabecera), y un byte de forma (`0` escalar, `1` colección). En colección siguen mínimo y máximo `u32`.
3. Cada escalar se describe por un tag de un byte. `1` booleano sin payload. `2` firmado y `3` no firmado con mínimo y máximo de 64 bits, seguidos de la clave de unidad. `4` punto fijo con el mismo payload numérico y escala de un byte. `5` enum con cantidad `u32` y claves de símbolos. `6` referencia con la clave del tipo destino.
4. Cantidad de reglas `u32`. Por regla, ID, cantidad de miembros `u32` y pares de claves tipo/propiedad.

Tipos, propiedades dentro de su tipo, símbolos dentro de su enum, reglas y miembros se ordenan por ID alfabético ASCII. El registro no reordena las colecciones de valores. El hash es una huella de compatibilidad y admite colisiones. Una frontera de confianza debe comprobar el descriptor exacto contra una fuente confiable. El flujo de la huella es independiente de los formatos de guardado.

## Presupuestos

| Recurso | Máximo | Motivo |
| --- | ---: | --- |
| Clave individual / bytes de claves por esquema | 64 B / 256 KiB | Acota cada comparación y el almacenamiento de cadenas, contando cada aparición. |
| Tipos / propiedades por tipo / propiedades totales | 256 / 128 / 2048 | Permite vocabularios de campaña variados con coste global independiente de la cantidad de entidades. |
| Símbolos por enum / símbolos totales | 128 / 8192 | Acota la ordenación de vocabularios y el espacio agregado. |
| Reglas / miembros por regla | 128 / 32 | Acota las declaraciones de conservación sin limitar las instancias a las que se apliquen en el futuro. |
| Elementos de lista / bindings por llamada | 256 / 256 | Acota una validación y permite un destino distinto por elemento en la lista máxima. |
| Decimales de punto fijo | 18 | El factor de escala decimal máximo cabe en 64 bits firmados. |

Los límites agregados se comprueban antes de reservar. La validación de claves acota su longitud antes de recorrerlas. Los errores de duplicación y de vínculos se detectan en el candidato local ya ordenado. Cuando una entrada tiene varios defectos se devuelve el primero de la etapa recorrida. La construcción usa seis buffers de tamaño fijado por el preflight y un objeto de almacenamiento compartido. La búsqueda usa índices ordenados, y la validación recorre el slice acotado de bindings y los elementos del valor con búsquedas binarias en el registro o el slice.

## Compatibilidad y preparación de I2

La revisión estática de HOST/Star Trek en `757f83c49018951a625502f2a60c9494a5385257` confirmó el pin estricto `76a7b7b485616d8c4994f384a90f123bf333591d` y la frontera de procedencia en restore. F04 exige Timeline vacía. B11 sigue siendo una PR de ensayo en borrador. [Contrato HOST](https://github.com/robdor80/Videojuego_StarTrek/blob/757f83c49018951a625502f2a60c9494a5385257/proyecto/docs/architecture/host/UD_02_CONTRATOS_UNIVERSO_DINAMICO_v1_2026-11-29.md) y [B11](https://github.com/robdor80/Videojuego_StarTrek/pull/236).

Nimroel en `223f1e49adfbc73be6a80c6ce36e7aab506450c2` fija `4f282863737bcd8f5add401202a9e1064c133672`. El puente nativo restaura V001 con `Persistence` de mundo y RNG y carece de un origen de tiempo apto para migración implícita. La revisión de consumidores se limitó a localizar estos riesgos de integración. [Dependencias Nimroel](https://github.com/robdor80/Videojuego_Nimroel/blob/223f1e49adfbc73be6a80c6ce36e7aab506450c2/Game/BridgeCoreRPG/cmake/dependencies.cmake) y [puente nativo](https://github.com/robdor80/Videojuego_Nimroel/blob/223f1e49adfbc73be6a80c6ce36e7aab506450c2/Game/BridgeCoreRPG/native/README.md).

I2 necesitará activación explícita contra un esquema confiable, evidencia de referencias del mismo candidato y asociación tipo-entidad, almacenamiento disperso y resolución diferenciada de ausencia. La admisión de efectos deberá comprobar aritmética y conservación en el lote, con autorización y rollback. Quedan por fijar el codec opt-in, la comparación exacta de descriptores, las guardias de History y la frontera de lectura privilegiada. Véanse [UD-03.02 I2](ud-03-02-typed-state-effects.md#incrementos-y-gates), [ADR 0004](../adr/0004-observer-knowledge-projections.md), [ADR 0005](../adr/0005-actions-explicit-simulation.md) y [ADR 0007](../adr/0007-authorized-context-builder-ai.md).

## Archivos y evidencia

- `include/corerpg/typed_schema.hpp` y `src/typed_schema.cpp` contienen la API y su implementación, incorporadas al target estático por `CMakeLists.txt`.
- `tests/typed_schema_test.cpp` contiene los dos fixtures sintéticos y casos positivos, negativos y golden. `tests/typed_schema_allocation_test.cpp` inyecta fallos en un ejecutable aislado. `tests/CMakeLists.txt` los descubre en las matrices existentes.
- El acta de ejecución vive en la PR Draft, con SHA exacto, resultados de CTest, GitHub Actions y la pareja MSI del [banco permanente UD-03.01](../../benchmarks/dynamic-universe/README.md). Los oráculos históricos y las fuentes del banco se toman de la base autorizada.
