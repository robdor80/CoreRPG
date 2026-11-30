# INV-03 — Investigación técnica de RimWorld
Fecha: 2026-11-30. Estado: informe documental entregado a revisión; no certificación, implementación ni fusión autorizada.

## Inventario
- [01_Informe_tecnico_RimWorld.md](01_Informe_tecnico_RimWorld.md): informe íntegro de esta investigación, diez áreas, fuentes S01–S23, propuestas RW01–RW10, estructuras y algoritmos propios, contraste con INV-01/02 y CoreRPG, fases, riesgos, experimentos R01–R14 no ejecutados.
- Este README: inventario y comunicado de transferencia.

## Comunicado a dirección técnica de CoreRPG
INV-03 finaliza su alcance documental. Frente a INV-01/02, destaca la separación entre episodio y modificador temporal agrupado con caducidad/saturación (RW03, .05), deliberación normal vs preempción urgente y ejecución persistente por pasos (RW06, .04/.06), saciedad por categoría (.05/.06), y elegibilidad por subsistema para integración diferida de NPC fuera de escena (RW09, .04/.05/.07). Se recomienda elevar RW06+RW09 a estudio focalizado de equivalencia y coste coordinado con INV-11, antes de cerrar las puertas afectadas. No modificar I3 ni lanzar Codex. Las propuestas no son capacidades certificadas. No copiar descarte de personas ni dirección narrativa centrada en el jugador. El director, si se autoriza, solo propone hechos elegibles bajo autoridad de Core.

Las fuentes incluyen documentación oficial, modding, wiki y fragmentos históricos de descompilación; no hay revisión exacta del binario actual, ni pruebas ejecutadas. Dos clases de memoria/interacción no pudieron abrirse directamente; se declaran límites y referencias comunitarias. No se publica código de terceros.

Referencias: [control maestro](../../control/ud-id-control-maestro.md), [diseño INV-01/02](../../proposals/inv-01-02-dwarf-fortress-implementation-design.md), [INV-01](../INV-01_Dwarf_Fortress/README.md), [INV-02](../INV-02_Stanford_Google/README.md), [I3](../../phases/ud-03-02-typed-state-effects.md). No se modifica índice general compartido para no interferir en la actualización paralela de INV-02; coordinación debe añadir enlace a esta carpeta cuando corresponda. Sin cambio funcional, contratos, pins u oráculos.
