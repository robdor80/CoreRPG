# UD-03.07 · I1.P01.4 — Preflight de autoridad vital y dependencia de formato

**BLOQUEADO para implementación productiva, no para el análisis.** Base `afc9d7c727723ed6d67a330c80747de0bbc6042b`, HEAD de partida `703ec48cc99ed882637c884f1fce5b49a8c21eb6`. Rigen [G0](https://github.com/robdor80/CoreRPG/pull/85#issuecomment-8167927819), D02–D04, D08, P01.2 §4 y [TIME19](ud-03-06-i7-time19.md). Autorización general del propietario a I1 no suprime la ratificación previa de matriz y de contrato dependiente de wire, ni la exigencia de fuente vital auténtica.

## Hallazgo reproducible

Fuente contrastada: 134 archivos de `src`/`include` recuperados y 160 archivos C++/headers ajenos a esos directorios (tests, benchmarks, ejemplos, evidencia y herramientas); búsqueda léxica de implementaciones `Authority`, `verifies(Lineage...)`, activaciones. 160/160 recuperados sin error en barrido externo. No equivale a análisis estático global de alias, pero permite contrastar las implementaciones concretas localizadas:

| Archivo en HEAD de partida | Observación |
|---|---|
| `src/bond_internal.hpp:22–43` | `bonds::Authority` abstracta; `available`, `member`, `permits`, `organization_allowed`, `verifies`. `Seal` retiene referencia confiable a autoridad; no existe productor en `src`/`include` que implemente la prueba de acontecimiento. |
| `src/bond_campaign.cpp` | `Root::activate` exige modo de vínculo, autonomía y organización; `Root::commit` recibe `Fact` ya construido y autoridad externa; la persistencia reproduce y vuelve a comprobar. No genera prueba de mortalidad desde fisiología, edad o causa acreditada. |
| `tests/fixtures/bonds.hpp:14–70` | `Source`, mapa de hechos inyectados para ensayo; `verifies` coteja serial, tick, actor y payload contra tabla. No productor auténtico. |
| `benchmarks/psychology/benchmark.cpp:81–104` | `StorageProbeAuthority` de banco: `verifies(...)` devuelve `false` incondicionalmente. No productor auténtico. |
| `src/bond_wire.hpp`, `src/bond_wire.cpp` | Tag 13 lleva discriminante 1–3, autoridad, evidencia, serial y sujetos; no representa por sí mismo prueba de dominio, nacimiento, anclas de edad, saldo, gestación o filiación. |
| `src/psychology_persistence.cpp`, `src/campaign_persistence.cpp` | Formatos existentes y comprobación de sello/manifiesto. `restore_bonds` necesita custodia confiable; no reconstruye una fuente nueva desde los propios bytes del hecho. |

Por tanto no es correcto promover `Source` de ensayo a producción, usar `StorageProbeAuthority` como fuente, aceptar un ID numérico como prueba, atribuir muerte a ausencia o permitir que `Fact` se autoacredite. H1 exige fuente real con prueba histórica y H02 exige reserva aun a capacidad libre cero. El perfil de ciclo vital sin vínculos merece una decisión técnica expresa: `Root::activate` actual acopla dominio vital a modos de relación no vacíos; eliminar el guardia por conveniencia no demuestra el perfil optativo de D02.

## Propuesta para ratificación técnica (no decisión adoptada)

1. Mantener el escritor y reloj únicos; encapsular emisión de hecho confirmado en operación autorizada del dominio Core. El pack aporta regla versionada, no verdad ni un comprobador libremente elegido por solicitante. HOST aporta solicitud y procedencia, no escribe el estado directamente.
2. Verificar si un registro causal **ya confirmado e independiente** existente acredita íntegramente regla, sujeto, linaje, frontera, causa y serial con custodia histórica. Reutilizarlo solo si la evidencia lo demuestra, no si se trata de una inferencia de snapshot o petición. Para causas nuevas, diseñar una prueba de dominio canónica mínima, ligada a la raíz-publicación y a la clave estable del origen; no introducir otro motor, RNG ni sidecar mutable. El mismo `Vital` confirmado no es su prueba independiente.
3. Coordinar clave control 0 antes de irreversibilidad, retener solicitud/prueba hasta ACK, rechazar conflicto y recuperar mismo recibo sin ejecutar de nuevo. Mantener servicio existente no miembro y no afectado, facultad versionada e identidad de linaje. H1 mínimo indivisible y H02 conservados para todos los miembros, incluso inactivos y no residentes. Ninguna ampliación automática de poderes de comunicación o visibilidad.
4. Fijar cómo se activará y restaurará el ciclo vital sin imponer vínculos/organización a packs que no los usen. No alterar perfiles antiguos ni el contrato de prueba TIME19. El diseño deberá decidir si la fuente y prueba pueden expresarse íntegramente con interfaces y wire existentes o si se necesita una versión optativa adicional; cualquier nuevo discriminante, estado persistente, prueba durable o cambio de formato exige matriz exhaustiva y ratificación **antes de código dependiente**. No adoptar ahora un layout, API o versión.
5. Añadir contrato técnico P02–P06 sobre esa frontera, con cada acreencia/débito, filiación, ancla y proceso en la raíz candidata; definir idempotencia, recuperación, prueba independiente y compatibilidad antes de su código. Evitar helpers de juguete o contabilidad en paralelo que no se integren transaccionalmente. Una vez ratificada la solución, reanudar por P01.4, terminar P01.5/P01.6 y secuencialmente P02–P06; único dictamen integral G1 al completar la entrega.

## Trabajo adelantado sin infringir puerta

[Pre-matriz](ud-03-07-i1-wire-preflight.md) e inventario de huellas [CSV](../evidence/ud-03-07-i1/p01-3/fixture-inventory.csv): clasificación de lectores y combinaciones observadas, 44 fixtures históricos y 33 frames H1 reproducidos. **No son una matriz exhaustiva ratificada.** Pendiente completar filas de fixtures nuevos y lector/productor de la solución propuesta, negativos y escenarios de recuperación, y aprobación de Control Maestro. La ejecución focal H1 preserva contratos, no acredita fuente productiva ni autoriza la escritura de un nuevo formato.

## Petición a Control Maestro

Ratificar la decisión de autoridad y la matriz exhaustiva previa al wire (o autorizar diseño técnico específico para completarla y someterla a ratificación). Mantener PR #85 abierta. I1.P01.3 entrega técnica parcial; P01.4 bloqueado; P01.5/P01.6 evidencia focal parcial; P02–P06 pendientes de frontera auténtica y contrato. No presentar el incremento como terminado ni solicitar auditoría final G1 de un incremento incompleto. No fusionar, ni iniciar I2, ni utilizar MSI para sustituir el bloqueo.
