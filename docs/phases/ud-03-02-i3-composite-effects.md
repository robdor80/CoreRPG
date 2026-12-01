# UD-03.02-I3 · Efectos compuestos

Base documental `c892065fada00be61e78c68c6b9f60ca1061ae53`. Base funcional I2
`4d0b4aedfabf20cd10199d3bd10aadef72280715`. Entre ambas revisiones solo cambian
`docs/`, incluidos los laboratorios de I+D fuera del build. Aplica el contrato
[UD-02](https://github.com/robdor80/Videojuego_StarTrek/blob/757f83c49018951a625502f2a60c9494a5385257/proyecto/docs/architecture/host/UD_02_CONTRATOS_UNIVERSO_DINAMICO_v1_2026-11-29.md) y el [diseño de UD-03.02](ud-03-02-typed-state-effects.md).

## Frontera de escritura

`TypedState::apply(WorldState&, CompositeTransaction)` recibe una intención
privilegiada. El propietario de la sesión autentica principal, autoridad y actor y
serializa las escrituras. Core comprueba identidad de campaña, versión, metadatos,
revisión vigente y actor previamente registrado y activo. Un perfil elige un
validador I2 o un validador compuesto. La elección cierra el acceso por la otra
variante de transacción. Las entradas de edición legacy conservan sus guardias.

El lote admite 64 efectos. Los participantes son explícitos, hasta 193 incluyendo
actor y tres extremos por traslado. Las dependencias, hasta 64 IDs existentes,
son de solo lectura. Ambas listas deben ser únicas y disjuntas. El traslado
requiere declarar el contenedor anterior si existe. Las ediciones de relaciones,
contención y transferencia exigen extremos registrados y no fallecidos. Quitar
la contención admite declarar un contenedor anterior de cualquier perfil. Para
observaciones se exige un observador activo y participantes o dependencias
explícitas para los hechos consultados. Se reutilizan learn/revoke y sus reglas de
existencia, ausencia conocida y revocación dependiente. La vista de dominio
consulta por separado hechos recordados y estructura objetiva.

Core reserva los IDs locales en orden de creación y registra sus tipos en el
candidato antes de resolver valores. Se permiten referencias tipadas hacia
delante, también en listas. Los efectos estructurales y las ediciones requieren
que la creación correspondiente haya ocurrido en el orden del lote. Un ID
persistente escrito en la solicitud se resuelve contra la base anterior. Cada
creación inicializa sus propiedades en orden canónico y verifica las requeridas.
Las referencias existentes deben encontrarse dentro del ámbito autorizado.

La transferencia exige dos entidades distintas, magnitud positiva y propiedades
numéricas escalares presentes y mutables de la misma clase, unidad y escala.
Débito y crédito deben pertenecer al mismo conjunto de reglas declaradas. Ambos
extremos validan aritmética y rangos tras su ajuste. El saldo de cada regla por
entidad, descontados los débitos y créditos registrados, conserva la semántica de
I2. Se compara con una suma exacta de dos palabras. En una entidad nueva, el valor
inicial explícito sirve de base para esa igualdad. La política de dominio puede
restringir la dotación inicial. Una transferencia también conserva la magnitud
entre propiedades compatibles que carezcan de regla de esquema.

## Validación, publicación y persistencia

El validador de transición recibe la solicitud, participantes, dependencias,
resolución de IDs y vistas constantes de antes y después. Las consultas por ID
fuera del ámbito devuelven ausencia. Las consultas estructurales comprueban todos
los extremos y carecen de iteradores globales.

Las invariantes del estado se expresan como predicados por entidad registrada. Un
selector de confianza obtiene desde una vista de la entidad ancla hasta 64
dependencias explícitas. Puede derivarlas de sus propiedades o de reglas
estables. Core verifica su existencia y unicidad y llama al validador con la
vista conjunta. Activación y restauración recorren todas las anclas. Aplicación
revalida las anclas participantes y las que declaren algún participante como
dependencia. La revisión del candidato exige que cada ancla afectada y sus
dependencias estén dentro del ámbito declarado por la transacción. El coste del
barrido con selector es lineal en el número de anclas, más las consultas de cada
selector. Una política debe declarar todas las dependencias de sus invariantes y
rechazar en la validación de transición cualquier lectura adicional que falte.
Las reglas con un ámbito superior a estas cotas requieren otro diseño aprobado.

Se preparan el estado tipado y las estructuras en staging. Core reutiliza las
primitivas estructurales sobre una copia privada y aplica los cambios en orden.
Las tablas del candidato se comprueban antes de publicar. El commit intercambia
el candidato y devuelve un recibo fijo, sin asignaciones posteriores. La revisión
aumenta por cada alta de ID y mutación estructural efectiva, con un mínimo de uno
por lote exitoso. Así conserva la cota histórica de IDs y registros respecto a
la revisión. El lote no toca RNG, reloj ni agenda.

Se conservan CRPGSAVE v1–v4, CRPGTIME v1–v2 y las guardias de History v1. En I3
se reutiliza el codec v4/v2 de I2 para los mismos registros. Los punteros, el ámbito
de validación y los identificadores locales son transitorios. El propietario
debe asignar una identidad y versión de validador distinta para un contrato de
validación nuevo, pues el archivo conserva esos identificadores y el esquema,
sin punteros. Activar el perfil compuesto requiere un enrollment inicial que
permita registrar al actor. Restaurar usa la configuración confiable y valida el
candidato completo antes de cambiar mundo, RNG y reloj. Las invariantes de
transición, como las sumas comparadas con el estado anterior, se comprueban al
aplicar efectos. Restaurar comprueba las invariantes absolutas del estado.

## Reproducción

```powershell
cmake -S . -B build/i3-core -G "Visual Studio 18 2026" -A x64 -DBUILD_TESTING=ON -DCORERPG_BUILD_CONTENT_JSON=OFF
cmake --build build/i3-core --config Release --parallel 3
ctest --test-dir build/i3-core -C Release --output-on-failure --output-junit i3-core.xml
cmake --preset dev "-DCORERPG_NIMROEL_SOURCE_DIR=<checkout pack 0fdf16925ef6171acc6f4f65c13d134ffd043df3>"
cmake --build --preset dev
ctest --preset dev
cmake -S benchmarks/composite-effects -B build/i3-bench -G "Visual Studio 18 2026" -A x64 "-DCORERPG_SOURCE=<checkout limpio>"
cmake --build build/i3-bench --config Release --parallel 3
python -B benchmarks/composite-effects/run.py --exe build/i3-bench/Release/composite_bench.exe --out build/i3-msi --sha <SHA>
```

Los bancos permanentes conservan sus fuentes y protocolos. Los resultados MSI,
la matriz por SHA y los gates de consumidor se registran en las evidencias del
candidato. La aceptación oficial de seis campañas HOST requiere una autorización
específica para su SHA y el manifiesto histórico. Android/ARM64 físico conserva
su certificación independiente.


## Incidencia #27 — presupuesto de guardabilidad tipado

Corrección candidata (no certificada): el propietario de campaña proporciona
`Profile::save_budget`, con `PersistenceLimits` (por defecto 64 MiB exteriores)
y `reserved_streams` (por defecto cero). No es un límite universal de gameplay
ni un campo del formato de guardado, sino configuración de recursos del HOST.
El propietario usa los mismos límites para guardar/restaurar y reserva al
menos los streams RNG previstos. El RNG es un objeto independiente: Core no
puede garantizar el espacio de nuevos streams creados fuera de TypedState si
el propietario excede esa reserva. Al restaurar se contabiliza como mínimo el
número real de streams del snapshot. La agenda tipada permanece vacía en .02.

Activación, restauración y todos los caminos de efectos tipados comprueban
el presupuesto antes de publicar, incluyendo creación sin cambios estructurales.
La contabilidad incorpora encabezados SAVE v4 y CRPGTIME v2, tablas estructurales,
textos de definiciones/conocimiento y reserva de RNG. El coste base derivado se
recalcula al activar/restaurar o modificar estructuras; se reutiliza en ediciones
y altas puramente tipadas. Los datos de perfil/contabilidad de recursos no alteran
los bytes ni la identidad del perfil persistido. Se aplica además la cota fija
de 16 MiB de la sección tipada. Los fallos devuelven limit_exceeded sin publicar.
La restauración revalida el presupuesto elegido por el propietario; los límites
pasados a serialize/deserialize siguen siendo política de la operación y pueden
ser distintos de la configuración de campaña. No se modifican formatos ni
políticas de mundos legacy. No se anticipa la segmentación de .07.

Validar con TypedSaveBudget y banco MSI #27, incluidos tamaños exactos,
rechazos atómicos y presupuesto alternativo; repetir matriz de compatibilidad
y rendimiento para el nuevo SHA antes de fusionar. Esta corrección no cubre
creación externa ilimitada de RNG ni futuras agendas tipadas; integrar su
contabilidad bajo escritor único en .04.

### Revisión de rendimiento de #27

El banco MSI A/B (80 procesos, 10 cargas, snapshots idénticos) del primer
parche mostró una señal de RSS máximo I2/10k de +22,7/+23,7 % y una señal de
restore p95 I3/1k late-reject de +27,1/+10,2 %. La ruta de restauración hacía
una copia completa adicional del State aunque su configuración ya coincidiera.
Preparar la contabilidad en el candidato privado del decoder; en restore
recalcular desde el snapshot real (incluidos cambios de tablas o streams),
reutilizar State inmutable sólo si coinciden callbacks, presupuesto y costes.
Conservar copia para rebind efectivo y rechazo atómico ante límite. No cambiar
bytes ni política explícita de deserialize. Test de snapshot editado y
aislamiento de la configuración de origen. Repetir banco y regresión antes
de aceptar; mejora todavía no medida.
