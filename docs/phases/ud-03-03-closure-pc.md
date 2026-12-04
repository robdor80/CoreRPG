# UD-03.03 — Acta de certificación PC y cierre de integración

Fecha: 2026-12-04. Dirección técnica por delegación del propietario.

**UD-03.03 CERTIFICADA PC/headless Y CERRADA (2026-12-04).** P01–P20 PASS; PR #51 fusionada. CI posfusión CoreRPG 6/6 PASS, HOST 5/5 PASS y CI documental CoreRPG 6/6 PASS. Sin nueva certificación de MSI ni integración productiva.

## Identidad e integración

- Candidato funcional exacto `ecd1ca80f8ed75919b2a9f83b50dd8938170b243`. [CI previa PR](https://github.com/robdor80/CoreRPG/actions/runs/47089830849) y [push](https://github.com/robdor80/CoreRPG/actions/runs/47089823221): 12/12. 616 PASS + 1 SKIP histórico Windows, sin fallos.
- [CoreRPG #51](https://github.com/robdor80/CoreRPG/pull/51), merge `7da8e719a628f982c264464d3132dfd3a90ee4b3`. Diff candidato→merge: sólo `docs/control/ud-roadmap-id-transfer.md` (#50). [CI posfusión](https://github.com/robdor80/CoreRPG/actions/runs/47295633942).
- [HOST #247](https://github.com/robdor80/Videojuego_StarTrek/pull/247), merge `9300809d4598d4d90adf3a87d4143dcaf099342f`; árbol idéntico al HEAD auditado. [CI posfusión HOST](https://github.com/robdor80/Videojuego_StarTrek/actions/runs/47295544602).
- [Nimroel #97](https://github.com/robdor80/Videojuego_Nimroel/pull/97), merge `410c7388fc73ec4145a207f23110d7df2c768b6e`; árbol idéntico al HEAD auditado; workflow focal PR-only, sin ejecución posfusión automática específica.
- [Matriz P01–P18 y auditoría de segmentación](ud-03-03-i4-certification-report.md). [Dictamen P19](https://github.com/robdor80/CoreRPG/pull/51#issuecomment-7382861498) y [dictamen P20](https://github.com/robdor80/CoreRPG/pull/51#issuecomment-7405579148).

## P19 — Rendimiento MSI

La prueba original falló el p95 de admisión y rechazo tardío (10k, máximo 12,712 ms), conservada íntegramente en [evidencia original](evidence/ud-03-03-i4/msi-p19/RESULTADOS.md). P19-01 optimiza exclusivamente la mezcla del registro ordenado de orígenes y la validación del sufijo de nuevas inscripciones; no debilita restauración, validación de datos no confiables, atomicidad, formato, presupuesto ni identidad. [Informe final y crudos](evidence/ud-03-03-i4/p19-01/RESULTADOS.md). Dos rondas inversas, 200 muestras por revisión/caso a 10k; checkpoints idénticos al original.

| Métrica (perfiles tipados 10k) | Peor corregida | Límite |
|---|---:|---:|
| p95 alta/rechazo | 5,867 ms | 10 ms |
| p99 alta/rechazo | 9,908 ms | 25 ms |
| Working set incremental | 64,88 MiB | 256 MiB |
| Archivo | 5.382.625 bytes | 128 MiB, guardabilidad por defecto 64 MiB |
| Guardado con flush | 167,19 ms | 3 s |
| Lectura + restore | 238,42 ms | 3 s |

Se conservaron las señales secundarias de retry reserva, edición tipada, serialización, flush, consulta legacy y memoria latente: no se afirma ausencia absoluta de regresión; observar en .04/.07. Los objetivos de admisión no certifican el futuro avance autónomo C07 ni 30k/100k.

## P20 — Compatibilidad histórica I4-002

HOST: `HOST-COMPAT-UD-03.03-I4-002`, 6/6 campañas oficiales Windows CI, 370 bloques, 1.948.872 hechos, seis continuaciones, 22+22 tests de referencia/compatibilidad, 26/26 jobs. Comparados los ZIP I4-001 e I4-002, futuros, auditorías y continuaciones coinciden. [Acta auditada](https://github.com/robdor80/Videojuego_StarTrek/pull/247#issuecomment-7405577771), [CI](https://github.com/robdor80/Videojuego_StarTrek/actions/runs/47136780111), [artefacto 15743585556](https://github.com/robdor80/Videojuego_StarTrek/actions/runs/47136780111/artifacts/15743585556), SHA-256 `400bf7987ee2844a400cc27482536c565ec3589da39b2bc27c5b363bc9e97ca7`.

Nimroel: `NIMROEL-COMPAT-UD-03.03-I4-002`, Windows CI Release x64, 129/129 bridge, 97/97 lectura histórica V001 en nuevo proceso, cinco casos de sonda aprobados (catálogo 21, corrupción 5, futuro 2, truncado 5, lock CONTENT_UNTRUSTED_RELEASE). Slot/backup `177aaaae55e4ae5e52a11fb20ee5e9ed0f43a61da22b2f909580746f41a51c60`, payload `274861c8d67d1da117f1a1b58f416b7d5b323d80dc981a9601c2405309090e8d`. [Acta auditada](https://github.com/robdor80/Videojuego_Nimroel/pull/97#issuecomment-7405578394), [CI](https://github.com/robdor80/Videojuego_Nimroel/actions/runs/47269594369), [artefacto 15811205167](https://github.com/robdor80/Videojuego_Nimroel/actions/runs/47269594369/artifacts/15811205167), SHA-256 `2e64157d2ffdba36c2f36074115977b72aafff08c0f984633306bd082521c527`. Expediente original recuperado, hashes 160/160, fixture mínimo versionado en #97.

P20 original MSI para 3d5c6766 se conserva; final exacto revalidado focalmente en Windows CI, no en MSI. No se repiten DLL control y controles estrictos intactos. Se revisó evidencia, no se reejecutó físicamente el MSI desde ChatGPT.

## Dictamen final de CI y equivalencia funcional

- [CoreRPG posfusión 47295633942](https://github.com/robdor80/CoreRPG/actions/runs/47295633942): **6/6 SUCCESS** (Windows/MSVC, Linux/GCC, ASan+UBSan, Core-only Release Windows/Linux y ContentJson externo).
- [HOST posfusión 47295544602](https://github.com/robdor80/Videojuego_StarTrek/actions/runs/47295544602): **5/5 SUCCESS** (producto Windows/Linux y nativo Windows/Linux/sanitizers).
- [CoreRPG documental 47296088358](https://github.com/robdor80/CoreRPG/actions/runs/47296088358): **6/6 SUCCESS**; no reabrir por CI documental del presente registro.
- Nimroel: workflow focal PR-only ya acreditado; árbol del merge idéntico al candidato 1/1. No se afirma ni se exige CI posfusión inexistente.
- Comparación del candidato `ecd1ca80f8ed75919b2a9f83b50dd8938170b243` con `main` a 2026-12-04 (`48b5cdc91b2b142a38f5da74e0a4cf7af8e972fb`): 10 commits posteriores; diferencias exclusivamente bajo `docs/`, **sin cambios funcionales, pins ni código**. Se preserva el candidato funcional certificado.
- **G2/G3/UDA03 satisfechos exclusivamente en el alcance PC/headless acreditado**. UD-03.04 es la siguiente puerta de diseño; I0 documental ya fusionada en [#52](https://github.com/robdor80/CoreRPG/pull/52), sin autorizar implementación por este cierre.

## Límites y relevo

G2/G3 y UDA03 quedan satisfechos en alcance funcional PC/headless tras CI posfusión verde; no se autoriza integración productiva, cambios de pins, Android/ARM64 físico, exportación, aceptación visual, History tipado, agenda nueva o almacenamiento segmentado. UDA10 y C07 autónomo conservan sus propias puertas. Próximo trabajo: diseño UD-03.04 (agenda y causalidad), contrastar [hoja de ruta I+D](../control/ud-roadmap-id-transfer.md) e INV-11.01 antes de autorizar implementación.
