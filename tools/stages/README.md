# Banco de carreteras y analizador de tramos

Desde la raíz del proyecto con Python 3.12 o posterior. Solo se usa la biblioteca estándar. La simulación y el ejecutable no leen este banco. El [informe](datos/informe.md) recoge los filtros, el alcance de las mediciones, las tablas y las licencias. El [perfil](datos/montana.pace) contiene estadísticas para el generador.

## Reproducir sin red

```powershell
python -B tools/stages/bank.py --check
python -B tools/stages/bank.py
Push-Location tools/stages
python -B -W error -m unittest
Pop-Location
```

La primera orden compara bytes sin escribir. La segunda rehace `datos/montana.pace`, `datos/informe.md` y `datos/bank.json`. Ambas leen `datos/survey.json` y solo las fichas de `datos/bank/` que figuran en su inventario. No hacen falta GPX, respuestas de los servicios ni una caché previa. Los tres productos se escriben en UTF-8 con LF. No se retocan a mano.

`survey.json` contiene la medición de las mallas (A1), las decisiones de selección y la lista ordenada de ids. Cada ficha conserva el origen, los extremos, los nodos y vías de OSM cuando existen, la longitud, los cambios con radio, las estructuras, el paso entre nodos, la prueba sintética, la separación entre ejes y el contraste de cotas (A2) cuando hay dos modelos. La pendiente firmada de cada intervalo se guarda como entero en millonésimas de m/m. Las listas `convex` y `concave` contienen pares [s, radio] en metros. Las marcas de inicio y fin de las estructuras se guardan en la s del eje.

`bank.json` describe las muestras y los histogramas. En el perfil, `all`, `stages`, `km` y `limits` se refieren a montaña. Las distribuciones de Finlandia llevan el prefijo `finland_`. Las personalidades, cuando se separan, llevan `technical_`, `mixed_` o `fast_`. La combinación del nombre y `surface` es única. Los intervalos son cerrados por la izquierda y abiertos por la derecha. Los datos bajo los suelos del analizador se excluyen y las clases con menos de cinco casos se juntan. Las medidas verticales del perfil necesitan superar A1. En `limits`, el p99 absoluto de la pendiente considera todas las fuentes de montaña ponderadas por longitud.

## Aportar una carretera

Guardar el eje ordenado en `tools/stages/datos/`. Usar un GPX de una sola traza continua o un texto UTF-8 con un punto `latitud,longitud` en grados decimales por línea. Los puntos deben describir el recorrido completo. Si solo se conocen la salida, la meta y algunos controles, obtener primero una ruta con `download.py` como se indica más abajo. Para conservar vías y etiquetas de puentes o túneles se puede aportar directamente el JSON de `--details`.

```powershell
python -B tools/stages/bank.py --add tools/stages/datos/mi_traza.gpx --box cordoba --surface dirt --origin "GPX propio y firme verificado en campo"
python -B tools/stages/bank.py --add tools/stages/datos/mi_eje.txt --box sevilla
python -B tools/stages/bank.py --add tools/stages/datos/mi_ruta.route.json --box alps
```

Son ejemplos independientes. Cada orden incorpora una ficha y regenera el banco. La opción `--box` asigna la región y determina el modelo de alturas. Los valores disponibles en `roads.BOXES` son `peloponnese`, `wales`, `corsica`, `alps`, `canary`, `cordoba`, `sevilla` y `finland`. Las cajas limitan la selección automática. Al aportar una carretera, comprobar personalmente su región y que no repite parte de otra. La herramienta detecta la misma secuencia de coordenadas también en orden inverso y los solapes de aristas con nodos de OSM. Un GPX sin ids no permite certificar el solape parcial con otras geometrías ni reconocer las estructuras sin sus etiquetas.

El firme se declara con `--surface asphalt`, `gravel` o `dirt` y su fuente `--origin`. Si se omite, se usan las etiquetas homogéneas del JSON de descarga o queda sin dato. Para un cronometrado añadir `--official-m` en metros y usar como origen la URL de la edición que documenta el trazado y la longitud. Se rechazan desviaciones superiores al 5 %. En una referencia no se declara longitud oficial. Se comprueba la longitud de 3 a 25 km y el rango vertical de al menos 150 m salvo en Finlandia.

Las cotas se vuelven a tomar del modelo correspondiente a paso fijo, aunque el GPX traiga otras. Hay acceso a la red durante `--add` y `--measure` si faltan respuestas. Añadir `--offline` para fallar ante una ausencia en la caché. Los GPX de más de 200 KB o con restricciones de uso no se añaden a Git. Revisar la licencia de las aportaciones antes de compartirlas.

## Rehacer la selección desde las fuentes

Solo para actualizar el muestreo. OSM puede haber cambiado desde la captura. Ejecutar una descarga a la vez para que los contadores de la caché sean efectivos.

```powershell
python -B tools/stages/roads.py wales peloponnese corsica alps finland canary cordoba sevilla
python -B tools/stages/bank.py --measure
python -B tools/stages/bank.py --check
```

La primera orden admite una o varias cajas. Consulta Overpass, construye cadenas continuas sin aristas compartidas y comprueba el desnivel y las estructuras siguiendo los cupos de `roads.QUOTAS`. Con `--offline` se repite desde las respuestas ya descargadas. Para una captura nueva hay que usar una caché separada de la anterior, incluidos los resultados intermedios por caja. Conservar los contadores diarios si se cambia de caché.

La segunda orden requiere las ocho selecciones. Ensaya A1 con los dos perfiles del juego, busca una segunda fuente para A2 en España y mide las trazas. Conserva las aportaciones locales del inventario. Solo las fichas del inventario intervienen en el agregado.

La caché ignorada de `tools/stages/datos/cache/` identifica cada respuesta por servidor y SHA-256 de la consulta. Se pausa entre peticiones y se reintentan fallos transitorios de servidor. Overpass usa POST y divide las cajas si el servidor agota el tiempo. En España se usa Elevacion4258_5 del WCS del IGN (ASCII Grid, paso 2,5 m). En el resto, EU-DEM de OpenTopoData (paso 12,5 m). [Límites de OpenTopoData](https://www.opentopodata.org/) de 100 puntos por petición, una petición por segundo y 1.000 diarias. El tope local es 980 en 24 h. Si se alcanza, conservar la caché y reanudar cuando haya cuota. La API gratuita de [Open-Meteo](https://open-meteo.com/en/terms) se limita a usos no comerciales. No interviene en la selección regional.

## Analizar o descargar un recorrido fuera del banco

```powershell
python -B tools/stages/analyze.py tramo1.gpx tramo2.geojson --out salida/
python -B tools/stages/measure.py 2 40 10 20
```

`analyze.py` escribe un JSON y un CSV de cambios por trazado y un informe de comparación. Usar un directorio de salida distinto de `tools/stages/datos/`. El perfil `clean` sirve para puntos sintéticos. El predeterminado `map` es para OSM y GPX. La lista de cambios da s, ángulo, sentido y radio. Los pares y tríos se forman dentro de una sola traza. La opción `--height-source` añade el perfil vertical específico a una traza ya muestreada a media celda. El resumen de pendiente del analizador clásico con σ de 100 m se mantiene por compatibilidad y no se usa en el banco.

Ejemplo histórico de la CO-3314 para ejecutar desde la raíz sin reemplazar el GPX de Medina Azahara del lote 7.

```powershell
python -B tools/stages/download.py --name medina --start 37.89028,-4.86194 --end 37.90139,-4.87056 --ref CO-3314 --elevation mdt05 --out tools/stages/datos/cache/medina.gpx --details tools/stages/datos/cache/medina.route.json
python -B tools/stages/analyze.py tools/stages/datos/cache/medina.gpx --height-source mdt05 --out tools/stages/datos/cache/medina
```

`--via lat,lon` es repetible en orden de marcha. Usar `--via-source URL` por cada control para dejar constancia de su fuente. Se pueden repetir `--ref` para admitir varias carreteras u omitirlas todas. Se sigue el camino más corto entre cada par de controles en un grafo sin sentidos únicos. Si una arista se recorre dos veces se imprime un aviso. El grafo sirve para reconstruir trazas de estudio y no para navegar. `--elevation` admite `mdt05`, `eudem25m` y `openmeteo` (90 m). Con la opción sin valor se usa EU-DEM. Sin la opción se escribe un GPX de los nodos originales.

## Alcance

Con ±2 m de ruido y un punto cada 10–20 m, el caso sintético del lote 7 dio conteo exacto, ángulos a unos ±6° y radios entre 0,5 y 1,7 veces el real. El intervalo empeora con nodos escasos. Los giros de menos de 12° y las separaciones de hasta 40 m entre curvas del mismo lado están condicionados por el analizador. La altimetría del terreno no mide directamente la calzada. Los datos no proporcionan irregularidad, ancho ni peralte.

© colaboradores de [OpenStreetMap](https://www.openstreetmap.org/copyright), ODbL. Obra derivada de MDT05, servicio WCS del IGN/CNIG consultado el 18-12-2026, CC BY 4.0 scne.es. Datos de EU-DEM modificados, Copernicus y AEMA vía OpenTopoData. [Licencias y condiciones de uso](datos/informe.md#atribuciones-y-uso-comercial).
