# P03.6 REV-01 · Reproducción desde la raíz de la entrega

Linux Debian 13, GCC 14.2.0, GNU ar, Python 3.12.16, C++20 O0 NDEBUG. Sin CMake local. Los contratos se ejecutan sin argumentos, y los selectores nuevos por separado. Sin semillas aleatorias añadidas. Entradas deterministas y clave de ensayo en el expediente.

~~~bash
set -euo pipefail
d=$(mktemp -d)
e=docs/evidence/ud-03-07-i1/p03-6-rev01
flags=(-std=c++20 -O0 -DNDEBUG -Iinclude -Isrc -Itests "-DCORERPG_SOURCE_DIR=\"$PWD\"")
for f in src/*.cpp; do
    g++ "${flags[@]}" -DCORERPG_VERSION_STRING='"0.1.0"' -c "$f" -o "$d/$(basename "$f" .cpp).o"
done
ar rcs "$d/lib.a" "$d"/*.o
g++ "${flags[@]}" -c tests/demography/contracts.cpp -o "$d/fixture.obj"
g++ "$d/fixture.obj" "$d/lib.a" -o "$d/check"
"$d/check" > "$d/contracts.log"
"$d/check" birth-scale > "$d/scale.log"
"$d/check" cohort-cuts > "$d/cuts.log"
"$d/check" count-pages > "$d/pages.log"
python3 -B tests/demography/cohort_cut_oracle.py --run "$d/check"
for opt in matrix vectors; do
    python3 -B tests/demography/cohort_cut_oracle.py "$d/cuts.log" --"$opt" > "$d/$opt.csv"
done
for f in catalog sizing page; do
    python3 -B tests/demography/${f}_oracle.py --check
done > "$d/oracles.log"
san=(-fsanitize=undefined,address -fno-omit-frame-pointer)
for f in view catalog; do
    g++ "${flags[@]}" "${san[@]}" -c src/demography_$f.cpp -o "$d/$f.san"
done
g++ "${san[@]}" "$d/fixture.obj" "$d/view.san" "$d/catalog.san" "$d/lib.a" -o "$d/san"
ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1 "$d/san" count-pages > "$d/pages-san.log"
for f in contracts.log scale.log cuts.log pages.log pages-san.log oracles.log matrix.csv vectors.csv; do
    cmp "$d/$f" "$e/$f"
done
sha256sum -c "$e/SHA256SUMS"
~~~

En la ejecución local se compiló primero el padre ddce884986b47985c2599dad6f8d6cd39ad4a763. El primer intento manual omitió la macro de versión y faltaban fixtures transitivas. Se corrigió el comando y se recuperaron las dependencias del mismo SHA. Se reutilizaron los 62 objetos del padre para la prueba incremental añadiendo demography_view.cpp y recompilando el banco. En la cabecera común sólo se añadió amistad de CountView. Los comandos superiores describen una reconstrucción limpia. Los logs contracts.log (187 líneas, no 187 pruebas independientes) y scale.log (10.000 + 2) son idénticos por cmp a los obtenidos del padre. El primer intento de sanitización local abortó al comprobar fugas por incompatibilidad de LeakSanitizer con el entorno. Repetición con detect_leaks=0, ASan/UBSan sólo en vista y catálogo, salida idéntica por cmp. Sin afirmación local sobre fugas, Release, Windows ni CI.

Los selectores de CI son Demography.CountPages, Demography.CohortCuts y Demography.PageOracle (este último con Python). La matriz y los vectores describen la propuesta. El PASS de secuencias corresponde al prefijo privado, sin ejecutar un lector de persistencia. Los informes humanos y los hashes del registro se refieren al árbol publicado, sin regeneración automática de goldens.
