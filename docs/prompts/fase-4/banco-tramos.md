# banco-tramos (lote 12, carril herramientas)

Del consultor, 2026-12-17. Base: `docs/02-arquitectura.md` §6.2, `docs/04` (fase 4) y `tools/stages/` (lote 7: analizador, descarga y el informe de Medina Azahara).

## Para qué

El generador de la fase 4 traza tramos por muestreo de las distribuciones de tramos reales (`02` §6.3). Hoy solo hay uno, de 3,1 km. Esta tarea construye el **banco**: 25–30 tramos cronometrados reales de **montaña**, de asfalto y de tierra, y sus distribuciones en un **perfil de ritmo** que el generador leerá en el lote 13.

## Rutas

`tools/**` (salvo `tools/ci/**` y `tools/telemetry/columns.md`) y `tests/tools/**`. El perfil y los datos van en `tools/stages/datos/`. Nada en `data/`, `src/` ni `docs/` (salvo tu fragmento de progreso).

## Parte 1: la lista (y parada)

Propón 25–30 tramos en `mensajes/lote-12/banco-tramos-lista.md`:
- **Cronometrados de verdad**, de rallies reales, con su fuente: el mapa o el libro de ruta del organizador, o una base de datos de resultados de rally que dé el nombre del tramo y su longitud.
- **Montaña:** al menos 12 de asfalto y 8 de tierra. Preferencia por España y Portugal (lo que conocen Lucas y su compañero), y algunos de Francia o Italia si hacen falta. Variedad: rápidos, revirados, con horquillas, de una sola carretera y de varias.
- Por cada tramo: rally y año, nombre, superficie, longitud oficial, salida y meta (latitud,longitud) y, si se sabe, el `ref` de OSM de la carretera. **Cada dato con la URL de donde sale.** Nada de memoria: una salida o una meta sin fuente que la sitúe se marca «estimada» y se dice cómo se estimó (por ejemplo, el cruce que nombra el libro de ruta, leído en OSM).
- **Excluye** los tramos por pistas que no están en OSM como `highway` conducible.

Después, **para**: Lucas aprueba la lista con el consultor. Mientras tanto puedes hacer la parte 2 con Medina Azahara y con 2–3 tramos de la lista que veas seguros, para probar el proceso.

## Parte 2: descarga y análisis

- `download.py` para cada tramo aprobado. La longitud descargada tiene que coincidir con la oficial con un margen de ±5 %. `download.py` sigue el camino más corto entre salida y meta, y un tramo de rally a menudo no lo hace: añade `--via lat,lon` (uno o varios puntos de paso, con su fuente) y úsalo antes de descartar. Si aun así no coincide, se descarta el tramo con su motivo.
- **Alturas.** `02` §6.2 pide el MDT02/MDT05 del PNOA-LiDAR (2 y 5 m); hoy se usa Open-Meteo (~90 m), que según `08` solo vale como orden de magnitud para la pendiente. Orden de preferencia, **sin dependencias nuevas**:
  1. Para los tramos de España, el MDT05 o MDT02 del IGN/CNIG, si algún servicio suyo responde con la biblioteca estándar en un formato que se lea sin dependencias (ASCII Grid, o GeoTIFF sin comprimir leído con `struct`).
  2. OpenTopoData `eudem25m` (25 m), dentro de sus límites de uso.
  3. Open-Meteo.

  Cada tramo apunta su fuente de alturas y su resolución.

  **Premisas** (parte A, antes de calcular distribuciones verticales):

  | Premisa | Cómo se comprueba | Si es falsa |
  | --- | --- | --- |
  | La resolución de la fuente recupera los radios verticales | El perfil de `lazadas.stage` (curvas verticales de 40–60 m, radios conocidos de su `[profile]`) muestreado como lo haría cada fuente (paso de la celda e interpolación bilineal): error del radio medido frente al real, por fuente | Los radios verticales de esa fuente son diagnóstico: van al informe, no al perfil |
  | La altura del modelo es la de la carretera, no la de la ladera | Donde haya dos fuentes para el mismo tramo, diferencia de cota y de pendiente a lo largo de `s` (media, p95 y dónde) | Se informa; las pendientes de las fuentes gruesas se dan aparte |

  No son paradas: se mide, se informa y se sigue. Las distribuciones verticales (pendientes y radios) van por fuente en el informe, y en el perfil las de la mejor fuente que pase su premisa, con el número de tramos que la usan.
- Amplía `analyze.py` con lo que pide `02` §6.2 paso 4 y todavía no da:
  - giros de curva (con su radio mínimo);
  - separación entre curvas;
  - pares y tríos de curvas (qué sigue a qué: misma dirección o contraria, distancia);
  - radios verticales (crestas y badenes);
  - curvas por kilómetro por tramo.

  Cada una, como distribución: histograma con los límites de sus clases.
- Tests en `tools/stages/test_stages.py` para lo nuevo, con casos sintéticos de resultado conocido, como los que ya hay.

## Parte 3: el perfil de ritmo v1

`tools/stages/datos/montana.pace`, en texto, con el estilo de los formatos del proyecto (`clave = valor`, secciones `[nombre]`, `#` para comentarios, unidades SI, claves en inglés):

```
format = 1
environment = mountain
stages = <n>                 # tramos usados
km = <total>
[histogram turn_angle_deg]   # una sección por distribución
edges = 12 20 30 45 60 90 120 150 180 270   # por debajo de 12°, ruido (README)
p = ...                      # probabilidad de cada clase; suman 1 ± 1e-6
```

Una sección por distribución de la parte 2, con superficie (`asphalt`, `gravel` o `all`) cuando la diferencia entre asfalto y tierra sea clara. Las clases se eligen para que ninguna con datos tenga menos de 5 casos; si no se puede, se juntan.

## Criterios

1. Lista aprobada por Lucas, con cada tramo descargado o descartado con su motivo.
2. Al menos 20 tramos analizados y 150 km en total.
3. `informe.md` regenerado: una fila por tramo, más las distribuciones del banco entero (asfalto, tierra y todos), y la atribución de OSM y de las alturas.
4. `montana.pace` cumple el formato: un test lo lee y comprueba que cada histograma suma 1.
5. `python -m unittest` de `tools/stages` en verde.
6. Fragmento en `docs/progreso/banco-tramos.md`, con la edición propuesta de `docs/02` §6.2 (las fuentes de altura que se usen de verdad).
