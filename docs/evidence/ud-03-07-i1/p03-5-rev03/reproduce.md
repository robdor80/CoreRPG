# Reproducción privada H02-R1 (P03.5 REV-03)

GCC 14.2.0 C++20 O0 NDEBUG, Linux. Se reutilizó el archivo estático de los 56 objetos Core no demográficos de REV-02, cuyas fuentes no varían en REV-03; se recompilaron los seis productores demográficos y el banco de contratos tras el último cambio de cabecera. Para reconstruir desde cero, usar el procedimiento de [REV-02](../p03-5-rev02/reproduce.md) (mismo CMake, objetivos, opciones y oráculos), cambiando únicamente los comandos del ejecutable por:

```bash
"$d/check" p03-5-rev03
"$d/check"
"$d/check" birth-scale
python3 -B tests/demography/catalog_oracle.py --check
python3 -B tests/demography/sizing_oracle.py
```

El selector focal ejecuta ciclos históricos 7 (cuidado cumplido), 8 (nulo por plazo), 9 (cuidado rechazado), y probes 15 fan, 20 fan_continue, 35 survivor, 37 dead_carer, 46 care_expiry. Los ocho escenarios están incluidos en el banco completo; las tres líneas focales extra dan un total de 187, manteniendo las otras 184 idénticas a REV-02. El selector imprime once líneas porque los tres ciclos también conservan su línea histórica. No son once escenarios independientes. El banco focal se ejecutó por separado, sin sustituir el completo.

## Contraejemplo sobre el padre real (no mutante)

Checkout del HEAD exacto REV-02 `2ec27edba0dce82c3ad32cd0a4dac82595decc30`; no cambiar fuentes de producto. En tests/demography/contracts.cpp, rama del ciclo 8/9 inmediatamente después de la llamada de cuidado denegada de ciclo 9, sustituir únicamente la línea:
```cpp
check(stage->advance_process(7)&&stage->process_row(id)->phase==ProcessPhase::resolved_none);
```
por:
```cpp
check(stage->advance_process(5));
const Budget before_deadline=stage->budget();
check(stage->advance_process(6)&&stage->process_row(id)->phase==ProcessPhase::resolved_none);
p=stage->process_row(id);
const auto& cut=stage->processes().aggregate_nonbirths.at(p->terminal);
check(cut.held_before==before_deadline.held()&&cut.used_before==before_deadline.used());
check(cut.held_after==stage->budget().held()&&cut.used_after==stage->budget().used());
check(stage->advance_process(7));
```
Recompilar solo contracts.cpp, relinkar con los objetos del padre y ejecutar `check 8`. Exit 1 en la aserción AFTER (línea 1646 de la copia que incluye la inserción). La aserción BEFORE anterior pasa. El estado terminal ya había sido publicado, por lo que la discrepancia no es un fallo de resolución de la gestación.

## Contrapruebas sobre candidato final

Ambas son copias temporales de demography_process.cpp, nunca se publican como implementación. Recompilar esa única fuente sustituyendo su objeto al relinkar con el banco del candidato.

- late-care: dentro de settle_cut_owners, sustituir exclusivamente `return refresh_care_peak(s,budget);` por `return true;`. Ejecutar modo 8. Exit 1 esperado en aggregate_after.
- late-h1: en process_loss sustituir `const U retire=life==3&&id==*targets.rbegin()?person:0;` por `const U retire=0;`; restaurar el retiro diferido cambiando `if(targets.empty()&&life==3&&s.affected.erase(person)` por `if(life==3&&s.affected.erase(person)`. Ejecutar modo rev02. Exit 1 esperado en aggregate_after tras el caso split, en fan_continue.

## Layout (solo diagnóstico de tipos GCC, no prueba de RAM ni wire)
Compilar un programa mínimo que incluya demography_process.hpp e imprima sizeof(Vector) y sizeof(ProcessState::CohortBirth), con cabecera REV-02 y REV-03 por separado. Ambos conservan la misma dimensión de Vector; el incremento fijo del testigo es 80 bytes en este ABI. CarePeak almacena las cuatro dimensiones exactas de Owner{8,1,0}; una expansión con cualquier dimensión inesperada rechaza el candidato. No afirmar tamaño portable, medida física de memoria ni framing DMP2.
