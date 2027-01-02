# Evidencia documental reproducible H01/H02 — REV-02

Desde la raíz del repositorio (Python 3.10+ estándar, sin Core, red, dependencias ni claves privadas):

```sh
python3 -B docs/evidence/ud-03-07-i1/p03-6-rev02/oracle.py
sha256sum -c docs/evidence/ud-03-07-i1/p03-6-rev02/SHA256SUMS
```

La primera orden debe producir exactamente `results.log`. Las entradas son sintéticas y cerradas, no datos de campaña ni archivos SAVE. Se comprueba la longitud de los cuerpos a partir de sus campos, la inversa de CanonicalRequest (incluida la distinción de etapa externa e interna en muerte), el encadenamiento de pruebas en contexto fijo, alteraciones y fronteras aritméticas. Las firmas HMAC sintéticas de 64 B sólo sirven como testigo determinista de enlace del modelo; no acreditan el proveedor, la firma independiente, su operación ni su resistencia frente a un atacante. El verificador de contexto compara con una reconstrucción de la fixture; no es un lector de producción. Las mutaciones contadas son ejecuciones de rechazo, no casos DMP ni un informe de CI.

El CSV dentro del log usa K=Knew=78*(n+7), u=128 B y las tres longitudes máximas sintéticas de 64 B. Se muestran incrementos del presupuesto incluido H1, no consumo real. Q_ext, D_ext, crecimiento Oleg, otros streams y suplementos de proveedor se fijan en cero exclusivamente en esta fixture (no en el contrato de producción); se toma el crecimiento typed/membership mínimo descrito. El límite de crecimiento físico del ejemplo incluye reservas futuras y usa esas hipótesis, no una cota universal de SAVE12. Las fronteras de igualdad/-1 se comprueban con saldos iniciales sintéticos y demás dimensiones holgadas. El caso 10.000+2 reproduce separadamente la aritmética original REV-03 y no incluye tag15. El ejemplo n=2 usa u=4 y muestra separación contable algebraica; no prueba consumo de reservas en Core.

Fuente normativa: [adenda REV-02](../../../phases/ud-03-07-i1-p03-6-rev02.md), [gramática](grammar-tag15.txt), contrato B1–B4 / REV-03 y actas citadas en la adenda. La ratificación y el desarrollo funcional siguen pendientes. DMP01–22 NOT_RUN.
