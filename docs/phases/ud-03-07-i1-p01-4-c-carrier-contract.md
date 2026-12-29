# I1.P01.4-C — Contrato de portador vital independiente (29/12/2026)

Base de trabajo 1b26072487959363de606501b55f63de1b08c97e. Scope exclusivamente P01.4, sin MSCV, P01.5/P01.6, G1 ni MSI. PGAD y D02/D03/D08 aplicables. La especificación histórica y la [pre-matriz](ud-03-07-i1-wire-preflight.md) se incorporan por referencia íntegra (incluyendo la [huella de cada fixture](../evidence/ud-03-07-i1/p01-3/fixture-inventory.csv)); no se modifica ninguna fila histórica. La ejecución de la matriz integral D08 y la certificación G1 siguen reservadas al gate correspondiente. No se declaran como ejecutadas combinaciones sin fixture.

## Nueva ruta de formato

| Productor y lector autorizado | TIME/SAVE | Perfil y catálogo | Aceptación y rechazo |
|---|---|---|---|
| Activación vital independiente, restauración con sello | 20/12 | typed autonomía (es el presupuesto de almacenamiento histórico), cuerpo existente, sin organización, producción, logística, iniciativa, adaptación ni catálogo autónomo; autoridad y perfil vital V1/V2 auténticos, manifiesto exacto, modo de vínculos vacío; catálogo de admisión si el perfil lo exige | TIME12/SAVE10 fuente explícita; TIME20/SAVE12 resultado. Misma trama, flags 1/3 y política orden/tick existente. Solo tag13 terminal, no tags12, 10, 11 ni operaciones de módulos ausentes. |
| Restauración integrada histórica | 19/12 | TIME18 + iniciativa/adaptación y sello histórico, con o sin vital según manifiesto | No cambia wire ni rutas válidas; rechazo cruzado TIME20. |
| Lectores públicos y lectores personales no sellados | 1–18 y SAVE históricos por pre-matriz | Condiciones preexistentes | TIME20 rechazado incluso con CRC válido; TIME20/SAVE4,5,10,11 o sello TIME19 rechazado. |
| TIME20 con sello y manifiesto incompatibles, duplicados, incompletos, anclas o fuente alteradas, flags, CRC, catálogo o presupuesto inválidos | 20/12 | Cualquiera | Rechazo atómico; no publicación ni cambio de sello. |

TIME20 reutiliza framing SAVE12; schema personal 5 identifica el cuerpo histórico de TIME12; descriptor añade bloque de manifiesto canónico de adaptación (version/longitud/corte/bytes según función existente) exclusivamente como **binding vital**, no activa adaptación. Después el annex de sello sin cambios. No se exporta una ruta estructural pública nueva; se comprueba la presencia del sello antes de la carga. El único cambio de tag permitido es tag13 terminal en este portador, con el mismo lector, oráculo y reserva H02. No se presupone organización para replay vital. El sufijo reservado CRPGVIT se exige exactamente una vez cuando hay perfil vital y cero veces cuando no lo hay. Debe ser final y corresponder exactamente al perfil; el sello, descriptor y selección de portador deben coincidir. No se abre un downgrade ni una migración implícita de TIME19.

## Evidencias previas y criterios nuevos

Fixtures históricos y SHA-256: inventario anterior inmutable (44 registros). Nuevos casos a generar de forma trazable en pruebas: fuente TIME12 sin módulos, TIME20 V1 y V2, restauración de bytes idénticos, rechazo de lectores anteriores, sello y manifiesto sin perfil o duplicado, fuente/cortes alterados, control reversible/terminal, alta dinámica y presupuesto H02. Los bytes esperados de cabecera son magic TIME intacto, u32 20 en offset 8, flags 1/3 en offset 12, u32 SAVE12 en offset 232 (cabecera temporal + magic SAVE). Ubicación contrastada por el oráculo independiente de bytes; el offset 236 anotado inicialmente era un error documental de cuatro bytes, no del formato. No se afirma que exista fixture nuevo antes del productor; los hashes de las nuevas tramas se fijarán al terminar las comprobaciones y se someterán a Data. La fecha exacta de alta inmediata histórica no se inventa; su registro de alta/nacimiento pertenece al contrato P03/P05. No se rebajan oráculos, reservas ni presupuestos.

Decisión técnica de portador: opt-in explícito nuevo, conservando el portador integrado histórico sin imponer una organización ficticia. La ejecución no equivale a ratificar G1 ni a acreditar toda la matriz.

