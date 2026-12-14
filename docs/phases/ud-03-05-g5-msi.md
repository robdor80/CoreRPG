# UD-03.05 G5 · Banco nativo Windows/MSI

**C07 físico PENDIENTE.** Ejecutar este procedimiento cuando el propietario autorice la prueba en el Raider GE78 HX, i9-14900HX, 32 GiB, SSD NVMe y Windows 11. El smoke de GitHub ejecuta la carga B4 de 1.000 residentes con persistencia y contraste de oráculos. Su entorno es una VM.

## Preparación

- Git, Visual Studio 2026 o Build Tools con **Desarrollo para el escritorio con C++**, MSVC x64, Windows SDK, CMake compatible con el generador `Visual Studio 18 2026` y Python 3.10+ disponible mediante `py -3`. Si está instalado Visual Studio 2022, usar `--generator 'Visual Studio 17 2022'` con CMake 3.25+. Usar PowerShell nativo. La compilación Core-only de este ejecutor utiliza el árbol de CoreRPG y la STL del compilador.
- Usar un checkout limpio de la rama del borrador y un directorio de resultados nuevo, fuera del repositorio y en el SSD NVMe local. Conectar corriente, comprobar espacio disponible y dejar terminar compilaciones y otros bancos. Mantener la protección del sistema. Registrar la RAM disponible, plan de energía, estado térmico si se conoce, volumen del banco y carga residente relevante. El ejecutor recoge versión de Windows, CPU, RAM, discos, procesos principales, plan de energía, estado de alimentación, versiones CMake/Python y metadatos de MSVC y SDK.
- Ejecutar primero el perfil headless. La coexistencia con UE5 corresponde a una prueba posterior y separada.

Desde la raíz del checkout, en PowerShell:

```powershell
$sha = '160ea8b7e5d5bf0e92de6f964baf790f8aeeea6b'
git fetch origin codex/ud-03-05-g5-certification
if ($LASTEXITCODE) { throw 'Falló git fetch' }
git switch --detach $sha
if ($LASTEXITCODE) { throw 'Falló la selección del ejecutor' }
$out = Join-Path $env:LOCALAPPDATA ("CoreRPG-G5-" + (Get-Date -Format 'yyyyMMdd-HHmmss'))
$notes = Read-Host "Volumen de $out, corriente, RAM libre, condiciones térmicas y carga relevante"
py -3 benchmarks/psychology/run_g5.py --sha $sha --out $out --notes $notes
$result = $LASTEXITCODE
Write-Host "Código $result. Resultados en $out"
```

Si `LOCALAPPDATA` está en otro volumen, asignar a `$out` una ruta nueva del NVMe antes de ejecutar. Si se interrumpe el proceso, conservar el directorio, revisar `summary.json` y los logs disponibles, resolver el primer error y repetir con otra ruta. Un cierre forzado puede dejar el subdirectorio `work-*`. Contiene la compilación y el archivo efímero de esta ejecución. Los resultados se conservan fuera de ese subdirectorio. El runner verifica el SHA y el estado del checkout antes y después, registra órdenes y errores y usa un temporal privado fuera del checkout. Empaqueta la evidencia existente aun si falla una fase. El estado `complete` indica que se recogieron datos y pasaron los oráculos, con el resultado de cada presupuesto en `budget_observations`.

## Equivalencia y alcance

- Misma fuente de carga C++20, semilla 3505 y fixture I4. 1k profundo y 10k integrado, control social contemporáneo a 10k, períodos de inactividad, actividad al 1/10 %, 4 + 40 lotes profundos y de cruces, 1 + 30 repeticiones de persistencia, reconstrucción y presión hasta rechazo limpio. El escaneo de validación se etiqueta `scan` y sus tiempos se informan aparte de `cross64`. Se cotejan fila a fila identidad del caso, uso, archivo, cargos y reserva contra las dos series G4 de cada tamaño. La presión conserva el estado acumulado.
- `ns` usa reloj monotónico y `cpu_ns` usa CPU de proceso. La resolución efectiva en Windows puede producir ceros para intervalos cortos. `rss_kib`, `peak_kib` e `initial_kib` son working set actual, máximo acumulado y base en Windows, con nombres conservados para los verificadores. Linux utiliza RSS. `private_kib` e `initial_private_kib` registran compromiso privado al muestrear y el máximo de su incremento es muestral. `retained=-1` indica N/D para el contador glibc. `allocations` y `requested` cuentan las llamadas al `operator new` sustituido del banco y bytes solicitados, sujetos a implementación de la STL, sin atribuirles cobertura de todo el heap.
- `write` incluye escritura y `fflush`. La fase `fsync` incluye `FlushFileBuffers` nativo sobre el handle del mismo archivo. Se comprueban resultados de abrir, escribir, posicionar, leer y cerrar, y la igualdad de bytes leídos y de la campaña restaurada. La carga sigue a la escritura y se considera cacheada. La recuperación ante pérdida eléctrica y el intercambio directo de archivos entre SO requieren pruebas propias.
- Los límites de comparación para 10k se mantienen en p95/p99 de avance hasta 10/25 ms, incremento máximo de working set hasta 256 MiB, p95 de guardado y carga hasta 3 s cada uno y archivo hasta 128 MiB por UD-02 con techo de formato de 64 MiB. Los percentiles combinados suman fases por muestra antes de ordenar. Con 40 o 30 muestras, p99 es el máximo observado.

## Recogida y auditoría independiente

La orden termina indicando ruta, tamaño y SHA-256 de `CoreRPG-UD-03.05-G5-MSI.zip`. Entregar el ZIP y el hash publicado con esa ruta y tamaño. Incluye CSV originales y derivados, `summary.json`, comandos, logs, versiones, huella del binario y del ejecutor, SHA, árbol y `SHA256SUMS`.

En una ruta nueva, Dirección Técnica puede verificar el hash y todos los ficheros así:

```powershell
$zip = Join-Path $out 'CoreRPG-UD-03.05-G5-MSI.zip'
Get-Item $zip | Select-Object FullName, Length
Get-FileHash $zip -Algorithm SHA256
$review = "$out-review"
if (Test-Path $review) { throw 'El directorio de extracción ya existe' }
Expand-Archive -LiteralPath $zip -DestinationPath $review
$expected = Get-Content (Join-Path $review 'SHA256SUMS') | ForEach-Object {
    $parts = $_ -split '  ', 2
    $path = Join-Path $review $parts[1]
    if ((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ine $parts[0]) {
        throw "SHA-256 distinto para $($parts[1])"
    }
    $parts[1]
}
$actual = Get-ChildItem -LiteralPath $review -Recurse -File | ForEach-Object {
    $_.FullName.Substring($review.Length + 1).Replace('\', '/')
}
$diff = Compare-Object @($expected + 'SHA256SUMS' | Sort-Object) @($actual | Sort-Object)
if ($diff) { throw 'Cobertura distinta de SHA256SUMS' }
py -3 benchmarks/psychology/check_body.py $review --reference
if ($LASTEXITCODE) { throw 'Falló el recálculo de invariantes' }
```

Confirmar en `summary.json` la configuración de Release x64, el origen físico y las condiciones declaradas. Revisar tiempos crudos y CPU del máximo de pared, cargos, reservas, rechazo, contadores y huellas de estado normal y bajo presión. Contrastar las huellas con Cloud si se busca paridad de bytes generados por ambos ejecutores. Una prueba de intercambio requiere identificar y conservar el mismo archivo con su productor y consumidor. El dictamen final corresponde a Dirección Técnica.
