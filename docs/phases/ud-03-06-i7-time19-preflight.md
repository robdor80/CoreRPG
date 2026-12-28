# I7-B · Informe del desarrollador · Preflight TIME19 REV-01

[Acta](https://github.com/robdor80/CoreRPG/pull/84#issuecomment-7968454313) · [Especificación cerrada propuesta](ud-03-06-i7-time19.md) · [Ensayos](../../tests/time19/) · [Log original](../evidence/ud-03-06-i7/time19/run.log) · [101 prefijos y SHA-256](../evidence/ud-03-06-i7/time19/prefixes.csv) · [Manifiesto](../evidence/ud-03-06-i7/time19/SHA256SUMS)

**PASS local del preflight de protocolo. Pendiente de revisión de Control Maestro.** PGAD v1.0, CoreRPG #84, Codex Cloud, profundidad MUY ALTA. El dictamen Data PASS_CON_RESERVAS fue arquitectónico. Esta entrega no constituye dictamen independiente, ratificación de B ni cierre de G7. Se mantiene la identificación completa del punto de partida en la especificación. El SHA del delta de preflight y el estado de Actions constan en la conversación de la PR para evitar autorreferencia.

## Alcance comprobado

1. **Core real.** [core.cpp](../../tests/time19/core.cpp) enlaza la biblioteca sin modificar. El fixture de inventario y organización de B crea TIME17 y activa TIME18. Se comparan captura síncrona y retenida, reapertura y reexportación. Las imágenes cubren agenda vacía, pares ausentes, arista unilateral, dos pares vigentes, declaración sola, confirmación pendiente de inscripción, inscripción en cola, asiento activo y asiento sin aristas. Los tres límites reducidos de agenda se validan primero con el lector TIME18. El mismo binario comprueba los dos CRC32C y el rechazo de las candidatas TIME19 con estado del escritor anterior idéntico.
2. **Protocolo aislado.** [wire.py](../../tests/time19/wire.py) construye archivos completos sobre las imágenes de Core. [replay.py](../../tests/time19/replay.py) valida sólo el corpus controlado, con sus personas, institución, catálogo y prefijos confiables. Reproduce hechos explícitos en copia, comprueba los cargos, recaptura y exige igualdad completa. No se instala en la biblioteca, no produce decisiones ni se usa en las partidas. Los actos de [vectors.py](../../tests/time19/vectors.py) prueban primitivas. No son verticales autónomas. Se preserva la evidencia funcional anterior.
3. **Contraste independiente.** [audit.py](../../tests/time19/audit.py) no importa el modelo, su codificador, el decodificador ni los vectores. Contrasta ficheros crudos y CSV con otro plan literal de tamaños, clases y votos. Verifica recuentos, revisiones, reciprocidad, reservas, longitudes, localización de huella, catálogo y un registro completo dorado. El segundo proceso de lectura comparte el verificador con el escritor y se acredita por separado. La independencia de los oráculos no implica auditoría externa.

## Matriz de los cuatro hallazgos

| Data | Control, negativa y resultado acreditado localmente | Evidencia verificable |
|---|---|---|
| P1 identidad y pendiente | PASS. Dos historias de igual longitud, cabecera, SAVE12 y revisión final divergen en agenda y restauran identidades distintas. Dos aperturas concurrentes, ambas permutaciones y cuatro máscaras de retirada. Rechazo explícito, falta de voto, cruce de ofertas, voto vencido, duplicado o ajeno. Cese por cualquiera sin asiento. Reconciliación exige nuevo ID y votos. Un aviso tardío no afecta el intervalo nuevo | `A/B`, `left/right`, `race-a/b`, `withdraw`, `negative`, `cancel`, `late`, `document`. [Pruebas de semántica y restauración](../../tests/time19/preflight.py) |
| P1 migración y cercado | PASS de contrato. Origen desconocido, registro anterior activo o pendiente, orden en cola rechazada al ejecutar, confirmación histórica retirada, atestación actual y alta registral nueva. Rechazo de media pareja al activar. Comprobación por suboperación de los tipos protegidos, lotes mixtos y modificaciones transitorias, bajas y vía desconocida. Controles positivos de otro tipo, tercero y titular ya libre. Rechazo de divergencias con CRC válido | `half`, `absent`, `declared`, `queued`, `renew`, `old-vote`, `seat-only`. Funciones fencing, attacks, restore y tabla de vías de §2 |
| P2 formato, cuota y salidas | PASS. 505 comprobaciones de dimensión por prefijo, valores exactos y adyacentes donde existen, D05 sintético, contadores y ocho conversiones con capacidad agotada. Tres imágenes TIME18 reales a 913/914/915 B. Catálogo 0/1/32/33 y duplicado. Lector anterior rechaza 101/101, incluso sin hechos. Rechazo de TIME20, descenso de versión y SAVE discordante | `exact`, `exact-reverse`, `plus`, origen 913. Funciones quotas y attacks. [Oráculo independiente](../../tests/time19/audit.py) |
| P2 privacidad y publicación | PASS del modelo. Contrafactual A/B/A de expediente igual con diferente sentimiento e historia. Tercero, rumor, ámbito, delegación, revocación, expiración, total, páginas y cursor de otra sesión. Reanudación en proceso independiente de 101 prefijos, 77 reintentos idénticos y divergentes. 808 ejercicios C08, 268 inyecciones MemoryError y veto de CURRENT semánticamente inválido con digest reconocido | [Vistas y adaptador inyectado](../../tests/time19/boundaries.py). Funciones exposure, memory, cuts, reopen y attacks |

### Comprobaciones discriminantes

- El caso doble parte de dos pares en el mismo TIME18. Se interrumpe y restablece el primer par en A y el segundo en B. A tick 10 ambas imágenes miden 7408 B y la revisión es 32. Para el primer par se recupera el alta 8 en A y el origen desconocido 0 en B. SHA-256 finales `3e829b8a8b74ad6cc78d484f8c2f06b6796ecd700a26c1d88f4524b9216a3165` y `e2d4e930475216499fc8a43e6fad5462bb9a6cac20bb88b2db3c74b9bb872a72`.
- En document se abre a 10, comunica a 11, registra a 14 y termina a 15. Se abre otro intervalo a 19. El aviso a 23 y el cierre registral a 26 siguen vinculados al primero. La contraprueba intenta imputar al asiento antiguo el fin de la pareja nueva. En late se conserva además la incertidumbre del legado. El cierre administrativo aislado deja vivo el vínculo.
- El prefijo exact parte de 645 B por cinco registros I3 y 269 B de reserva (140 + 129). TIME18 válido con 913 B no admite activar. Con 914 se rechaza una comunicación adicional y se permiten cese y retirada en ambos órdenes. Tras el primer cese se mantienen los 914 B debitados de agenda, quedan 129 reservados y se liberan 48 B estructurales. Al final quedan cero reservados. El caso 915 añade un byte. Los controles aritméticos a techos grandes no asignan una campaña de ese tamaño.
- De la imagen document de 8788 B se rechazan todos los truncados propios, además de 140 cortes internos resellados. Se rechazan 44 alteraciones con CRC válido, entre ellas cambio simultáneo de referencia y asociación, actor, modo, fecha, aristas, revisión, recibo y datos confiables discordantes. La comparación de bytes incluye las secciones sin cambios.
- Cada uno de 101 prefijos se somete a ocho ramas de publicación. Seis cortes o fallos de preparación/sustitución con CURRENT anterior, uno con CURRENT nuevo y una publicación normal. En ambas incertidumbres se bloquea escritura y se intentan lecturas nulas, truncadas y ajenas antes de recuperar. Se prueba también que conocer el digest no basta. Las 268 inyecciones interrumpen retornos de nueve funciones Python en cinco casos. No se suman como asignaciones de Core ni como estados distintos.

## Reproducción desde la raíz

En Linux con el entorno dev existente, Python 3.12, GCC 14.2 y CMake 3.31.6, contenido externo en el pin vigente. El log conserva los hashes de Core como nombre, bytes, revisión, último ID y SHA-256. La fila actors enumera declarante, contraparte, autoridad, tercero y ámbito. Semilla 3505. Los ejecutables y las imágenes se regeneran en un directorio nuevo bajo build. El script falla si falla cualquier paso.

```bash
source /workspace/.corerpg/venv/bin/activate
cmake --preset dev -DCMAKE_CXX_COMPILER=g++ \
  -DCORERPG_NIMROEL_SOURCE_DIR=/workspace/.corerpg/nimroel \
  -DPython3_EXECUTABLE=/workspace/.corerpg/venv/bin/python
cmake --build build/dev --target CoreRPG --parallel 3
bash tests/time19/reproduce.sh build/time19
cmp build/time19/prefixes.csv docs/evidence/ud-03-06-i7/time19/prefixes.csv
sha256sum --check docs/evidence/ud-03-06-i7/time19/SHA256SUMS
```

El CSV de dos ejecuciones coincide byte a byte. El log incluye versiones del entorno. El manifiesto se comprueba desde la raíz del repositorio. La CI ordinaria de la PR sigue su configuración previa. Este script tiene ejecución focal explícita, separada de CTest.

## Declarado, incidencias y NOT_RUN

- **Declarado.** Se requiere un almacenamiento con escritor único serializado, identidad confiable externa y sustitución atómica. El modelo sólo cubre esta política, una modalidad activa y los vectores descritos. No valida toda combinación de campañas o catálogos arbitrarios. Los topes son requisitos vigentes. No se proyectan consumos reales a 10k.
- **Incidencias de diseño.** Reutilizar la confirmación previa habría permitido adjudicar una declaración a un intervalo ajeno. Se conserva sin atribución. El enlace tardío coteja el intervalo también al comunicar, antes de tramitar el cierre. La frontera de 913 B impide activar sin garantías de salida y conserva el original. No se detectó una necesidad de alterar ABI, pins o cuotas en este preflight.
- **NOT_RUN.** Producto TIME19, selector autónomo de P40 dependiente, integración de todas las vías de mutación, vistas y cursores reales del perfil nuevo, canal temporal, C08 integrado en ese perfil, fallos de asignación C++ de las nuevas rutas, P41 completo, compatibilidad binaria futura y mediciones C07 de TIME19. Sin nueva certificación de formatos anteriores a TIME17. Sin banco acumulado R1/R3, P42, I7-C, G7 ni G8 físico. R5 sigue diagnóstico. Reserva P35 intacta. No se solicita fusión.
