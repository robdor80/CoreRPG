# Evidencia I4

El candidato funcional es `9296b878c9fdb6418c2f9490755d614d1e786159`. El directorio [cloud](cloud/) contiene los CSV originales comprimidos, los logs de prueba y de ejecución, el entorno de compilación y los resultados de ambos oráculos. Los archivos [cloud-297dc23](cloud-297dc23/), [cloud-808866d](cloud-808866d/) y [superseded](superseded/) conservan los resultados de los candidatos anteriores para el análisis del pico de memoria. El [expediente G4](../../phases/ud-03-06-i4-g4.md) describe sus diferencias.

Desde este directorio se pueden verificar los archivos con `sha256sum -c SHA256SUMS`. Para ejecutar de nuevo los oráculos sobre las series publicadas, se extrae cada CSV y log con `gzip -dc` y se pasan sus rutas a `benchmarks/psychology/activity_report.py` y `benchmarks/psychology/production_report.py`, respectivamente.

[CI del candidato](https://github.com/robdor80/CoreRPG/actions/runs/49520134950) · [Artefacto R1/R3 de Actions](https://github.com/robdor80/CoreRPG/actions/runs/49520134862/artifacts/16869151253)
