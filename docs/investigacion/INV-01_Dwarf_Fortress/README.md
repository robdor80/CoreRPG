# INV-01 — Dwarf Fortress y DFHack

Fecha de archivo: 2026-11-30. Estado: **originales recuperados y archivados íntegramente; transferencia documentada y pendiente de las autorizaciones de implementación de CoreRPG**. Procedencia: conversación I+D «INV-01 -- Investigación técnica de Dwarf Fortress», 30/11/2026. Biblioteca permanente, PR #22. No modifica contratos normativos ni autoriza desarrollo funcional.

## Inventario definitivo de originales publicados

| Documento | Contenido | Bytes | Git blob SHA-1 verificado |
| --- | --- | ---: | --- |
| [INV-01_Dwarf_Fortress_2026-11-30.md](INV-01_Dwarf_Fortress_2026-11-30.md) | Informe original completo: fuentes, diez áreas, contraste Core/HOST, propuestas, diseños y matriz futura | 21371 | `ef8ba00e7940f498c989bf631704d8e4263437c6` |
| [INV-01.01_DFHack_2026-11-30.md](INV-01.01_DFHack_2026-11-30.md) | Anexo original: estructuras, memoria, relaciones, historia, población, rendimiento, fuentes y 14 ensayos propuestos | 24958 | `65e24b0d13025300a82c936b6c516921c98e239f` |
| [INV-01_Dwarf_Fortress_Informe_Ampliado_2026-11-30.md](INV-01_Dwarf_Fortress_Informe_Ampliado_2026-11-30.md) | Versión ampliada original, conservada además de sus dos antecedentes por orden de archivo | 46336 | `3756934aeda996ccfc897cd8e093774b45a6ad23` |
| [social_reference.py](INV-01.02_laboratorio/social_reference.py) | Prototipo Python independiente, motor de experiencias y decisión | 5424 | `49c90bdc8b834e390db7ad6464cbaa352871f81a` |
| [test_social_reference.py](INV-01.02_laboratorio/test_social_reference.py) | Suite original de 12 pruebas | 2845 | `4ab40aaa9b5482159c34432f0116c5e96fd6227c` |
| [resultados.txt](INV-01.02_laboratorio/resultados.txt) | Registro original de ejecución: 12/12 PASS y demostración de cambio de decisión/continuidad | 1501 | `2a6a0ab423b5c1fcdd1a1c7adc7ab0eaf9a35311` |

Se han cotejado los seis Git blob SHA-1 devueltos por GitHub con los calculados a partir de los bytes originales recuperados, incluidos finales de línea. Total: 102435 bytes originales. No se sustituyó ningún informe por un resumen ni se reescribió el laboratorio. El registro de resultados es histórico; no constituye una nueva ejecución ni una certificación C++.

## Diseño de implementación y encargos Codex (referencias, no duplicar)

- [INV-01.02 — diseño completo de transferencia a UD, revisión fija PR #21](https://github.com/robdor80/CoreRPG/blob/d69456ebcd4c5d8b858674a5e8198fd39d83db20/docs/proposals/inv-01-02-dwarf-fortress-implementation-design.md), blob `d7932d5e99a54ed9a41b65c71f49496d5223e5f7`. Incluye algoritmos, estructuras, persistencia, determinismo, riesgos, pruebas, decisiones diferidas y encargos para I3, UD-03.03–.08 y HOST UD-04.
- [PR #21 — transferencia y coordinación](https://github.com/robdor80/CoreRPG/pull/21).
- [Control maestro y decisiones coordinadas](https://github.com/robdor80/CoreRPG/blob/d69456ebcd4c5d8b858674a5e8198fd39d83db20/docs/control/ud-id-control-maestro.md).

Ruta permanente prevista del diseño: `docs/proposals/inv-01-02-dwarf-fortress-implementation-design.md`. Se conserva en su ubicación; el archivo de biblioteca no lo copia ni lo traslada. PR #21 aún abierta al verificar esta referencia.

## Fuentes y trazabilidad

El registro íntegro de fuentes externas/internas, enlaces, fechas y distinción D/I/H se conserva en los informes originales. Puntos de entrada:

- [Bay 12 Games — desarrollo](https://www.bay12games.com/dwarves/dev.html).
- [DFHack — estructuras fijadas a 611369f12c5f214e0f8114900398ba74e8a2dd2f](https://github.com/DFHack/df-structures/tree/611369f12c5f214e0f8114900398ba74e8a2dd2f).
- [DFHack — documentación](https://docs.dfhack.org/en/stable/).
- [Tutorial comunitario](https://www.reddit.com/r/dwarffortress/comments/17yr2k6/dfhack_tutorial/).
- [Wiki — DFHack](https://dwarffortresswiki.org/index.php/Utility:DFHack).

## Fases, límites y carencias

Consultar el diseño y control maestro enlazados. I3 solo extensibilidad transaccional; UD-03.03 admisión procedural; .04 causalidad/agenda; .05 psicología/relaciones/memoria; .06 iniciativa; .07 población/escala; .08 integración; HOST UD-04. No se alteran contratos, pins, código de producción ni oráculos.

Los seis originales locales identificados están recuperados y verificados. No se dispone de código propietario íntegro de Dwarf Fortress; sus algoritmos internos no quedan demostrados por las estructuras DFHack. El laboratorio DFHack en ejecución y los ensayos futuros de CoreRPG no se realizaron en la investigación original; no hay resultados que archivar para ellos. El prototipo Python es una evidencia exploratoria, no una implementación de CoreRPG. Las fuentes externas se referencian mediante enlaces; no se reproducen documentos de terceros. No se han identificado otros originales independientes recuperables.

Para reproducir el laboratorio aislado, desde su carpeta ejecutar `python -m unittest -v` y `python social_reference.py` (biblioteca estándar); no se integra en CMake ni en las pruebas normativas del motor.
