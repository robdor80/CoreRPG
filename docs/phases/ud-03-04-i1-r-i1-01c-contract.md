# UD-03.04-I1 · Contrato del índice inverso R-I1-01C

## Perfil y proyección v1

El perfil compuesto puede declarar una proyección de dependencias con versión 1 y activar expresamente el índice. La misma proyección puede usar el recorrido completo para comparar ambas rutas. Sin proyección se mantiene el proveedor legado de R-I1-01B. Un perfil con proyección no puede declarar también un proveedor legado. Una versión desconocida o una declaración incompatible con el esquema se rechaza al configurar el perfil.

Cada regla selecciona un tipo y, opcionalmente, un estado de ciclo de vida del ancla. Emite un ID fijo, el ID de una referencia escalar o el valor de un entero sin signo cuyo significado de dominio sea un ID. Sólo lee una propiedad escalar del propio registro. Los valores ausentes y el cero numérico no emiten un ID. Las reglas se declaran agrupadas en orden de tipo. La proyección ordena los destinos y elimina duplicados. El máximo de reglas por tipo es el límite vigente de dependencias de lectura por ancla, 64. La existencia de los destinos, las autorreferencias y el ámbito se comprueban en el mismo punto que en el barrido completo. Las colecciones, las consultas a otros registros, la estructura, el RNG y los callbacks quedan fuera de esta proyección. Los validadores siguen usando las vistas y permisos existentes.

El dueño del perfil debe incluir los cambios semánticos de la proyección en el versionado vigente del validador. El modo de recorrido es una decisión de ejecución independiente. La restauración desde una captura compara la declaración semántica y la identidad de perfil. La restauración desde bytes usa la configuración suministrada y comprueba la identidad canónica de perfil. SAVE y CRPGTIME conservan su formato.

## Selección y orden

Un conjunto de validadores de ancla se considera relevante si el ancla participa en la transacción o si su proyección candidata contiene un participante. Esto incluye dependientes indirectos de los participantes según las lecturas que declara cada ancla. Si un validador lee varias entidades, todas deben estar en su proyección y en el ámbito aplicable. La relevancia no se propaga a través de anclas que sólo se leen.

En operaciones cubiertas sólo se escriben propiedades de participantes. Las anclas con nuevas dependencias pertenecen, por tanto, a la secuencia de participantes. Unir esa secuencia con los dependientes confirmados de los participantes cubre tanto las dependencias anteriores como las nuevas. El motor vuelve a proyectar cada ancla seleccionada sobre la vista candidata y aplica el criterio de relevancia anterior. Así puede descartar una arista anterior que haya desaparecido. Se mezclan secuencias ordenadas por ID con un cursor por participante. El tamaño de un conjunto inverso no limita el recorrido. Un fallo detiene la mezcla en el mismo primer rechazo que el barrido, incluso si miles de anclas comparten destino.

## Estado y publicación

El índice es derivado y se accede desde el mismo estado tipado que contiene los enrolamientos, el perfil y las propiedades. No se busca por campaña o revisión numérica. Las capturas conservan su estado tipado y el índice que le corresponde. Se puede compartir la estructura derivada al copiar un estado, mientras todas sus aristas sean idénticas. Los cambios en aristas preparan altas y bajas antes de publicar. Si alguien retiene el índice anterior, la preparación de una versión nueva queda sujeta a copia bajo demanda. La confirmación no asigna memoria al aplicar un delta que ya se ha preparado.

La activación y la restauración reconstruyen a partir del estado validado. La admisión procedural y los cambios estructurales validan por barrido y reconstruyen antes de publicar. El índice ausente o desactivado deja al barrido como autoridad. Si falla una asignación durante el mantenimiento derivado, se puede publicar con el índice ausente tras superar todos los validadores y las asignaciones obligatorias del estado. Una transacción posterior vuelve a usar el barrido y puede recuperar el índice. La falta de memoria en operaciones obligatorias y los errores de los validadores conservan su estado y orden habituales.

La ruta indexada cubre `CompositeTransaction` con transferencias y ediciones de propiedades de entidades existentes. La agenda conserva la ruta de transferencia y sus recibos. Los consumidores existentes conservan la configuración, proveedores y contratos anteriores. Los límites de lectura, efectos y participantes siguen siendo los límites de la transacción. Esta intervención no introduce niveles de simulación.
