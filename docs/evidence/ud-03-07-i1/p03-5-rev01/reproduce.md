# Reproducción del contraste local

Entrega privada en memoria. Linux GCC 14.2.0, std=C++20, O0, NDEBUG, sin sanitizadores ni medición física. Directorio raíz del checkout. No usar la consola de pruebas como API de producto.

Construcción local equivalente (la campaña reutilizó los 56 objetos Core del HEAD ratificado, ningún header Core compartido fue modificado; los seis cpp demográficos y contracts.cpp se recompilaron). Los hashes de fuente de la entrega se consignan en source-blobs.txt.

```bash
set -eu
d=$(mktemp -d)
mkdir -p "$d/core" "$d/work"
for f in src/*.cpp; do
  case "$f" in src/demography_*) continue;; esac
  g++ -std=c++20 -O0 -g0 -DNDEBUG -Iinclude -Isrc -DCORERPG_VERSION_STRING='"0.1.0"' -c "$f" -o "$d/core/$(basename "$f" .cpp).o"
done
ar rcs "$d/core.a" "$d/core/"*.o
for f in src/demography*.cpp tests/demography/contracts.cpp; do
  g++ -std=c++20 -O0 -g0 -DNDEBUG -Iinclude -Isrc -Itests -DCORERPG_SOURCE_DIR=\"$PWD\" -Wall -Wextra -Wpedantic -Wno-missing-field-initializers -Wno-range-loop-construct -c "$f" -o "$d/work/$(basename "$f" .cpp).o"
done
g++ "$d/work/"*.o "$d/core.a" -pthread -o "$d/check"
"$d/check"
"$d/check" cohort
"$d/check" birth-scale
python3 -B tests/demography/catalog_oracle.py --check
python3 -B tests/demography/sizing_oracle.py
```

Mutantes independientes, **no publicados como código funcional**. En cada caso reemplazar únicamente la primera aparición en una copia del cpp indicado, compilar esa copia con las mismas opciones, relinkar sustituyendo el objeto original (no ambas versiones) y ejecutar `check cohort`. Debe terminar 1 y dejar el punto de fallo reproducible. Los resultados observados se conservan en negative-mutations.log.

| Mutante | Archivo | Sustitución |
|---|---|---|
| missing_birth | demography_process.cpp | `!pop.balance.cohort_birth(row,r->id)\|\|` por `false\|\|` |
| legacy_without_link | demography_birth.cpp | `world.population_memberships_.push_back({EntityId{first+i},group});` por `(void)i;` |
| duplicate_receipt | demography_birth.cpp | `return i->second.second;` por `return {};` |
| overlap_allowed | demography_process.cpp | `if(held>row->quantity\|\|role.quantity>row->quantity-held)return false;` por `if(false)return false;` |

El banco completo produce 154 líneas que contienen PASS, no 154 gates ni 154 oráculos D08. 138 corresponden al banco histórico y 16 a los nuevos escenarios de esta entrega; las líneas pueden agrupar múltiples aserciones. La campaña focal se repitió separadamente. La prueba 10000+2 y los dos oráculos Python son regresiones; no acreditan R3/G3 ni RAM. No se ejecutó MSI ni compilación MSVC local.
