## Registro de sesiones (filas)

| 2026-12-18 | 3 · lote 12 `banco-tramos` |  | **Lista con avisos** tras la respuesta 3. Referencias regionales automáticas, sin cronometrados ni parada por lista. 56 de montaña (420,935 km, 3.357 cambios, 35 de asfalto, 7 de grava, 6 de tierra y 8 sin firme confirmado). Aparte, 6 de grava en Finlandia (46,962 km). 170 histogramas y límites medidos en `tools/stages/datos/montana.pace`. 47 pruebas Python, tres grupos CTest nuevos. Release 1.168/1.172 en la pasada completa. Las cuatro fallidas pasaron en repeticiones aisladas. Huella 0x2a201e3ead15195e, 1.980 reservas Jolt, telemetría 0x4d2a66ced660c5ad y kSimVersion 9. Cierre Git pendiente del director. Sin validar a ojo. Siguiente paso, verificación del lote y lectura del perfil en el lote 13. |

### Sesión previa a la respuesta 3

| 2026-12-18 | 3 · lote 12 `banco-tramos` | — | Lote 12, `banco-tramos` (herramientas): **parada por la regla del consultor** (sin código nuevo todavía). Con fuente pública accesible solo se sitúa un tramo de asfalto y ninguno de tierra; no se llega a 20 tramos, 150 km, 12 de asfalto y 8 de tierra. Cuenta y fuentes probadas en `mensajes/banco-tramos-informe.md` de la copia. |

## Hallazgos (filas)

| 2026-12-18 | Lote 12, `banco-tramos` | **Incidencia del entorno de pruebas.** Propagué `GIT_DIR` al arrancar la pasada completa desde Git. Los repositorios de prueba alcanzaron metadatos de Rally. El último commit del banco que pasa la propiedad es `bee5dc8` (83 rutas). La punta `a85bc3f` incluye el README de la prueba. El README físico conserva el original. Evidencia y decisión pendiente en `mensajes/diagnostico-git-c3/` de la copia. | Director |
| 2026-12-18 | Lote 12, `banco-tramos` | **Solo MDT05 pasa A1.** Con el perfil en pendiente, el mínimo de 5° de `find_changes` deja 3 de 6 acuerdos en lazadas y 6 de 23 en sierra. Por eso se toma un pico de segunda derivada por lóbulo. En la malla de 5 m los cuatro radios de hasta 300 m dan ×0,994 a ×1,541. La de 25 m da ×8,006 en el salto de 70 m. | Ninguna |
| 2026-12-18 | Lote 12, `banco-tramos` | **A2 no demuestra que la cota sea la del firme.** En 19 comparaciones, mediana del p95 de diferencia de 17,28 m y 23,32 puntos de pendiente. El p99 absoluto de montaña llega al 32,45 %. Los p1 de MDT05 dan 27,01 m en crestas y 27,08 m en badenes. No trasladar sin contraste los extremos del terreno al validador. | Ninguna |
| 2026-12-18 | Lote 12, `banco-tramos` | **Calidad en planta.** En 57 de 62 trazas el p90 de separación de nodos en curva supera 20 m. Los ensayos de 40 semillas dejan solo como diagnóstico los radios de 27 de montaña y 4 finlandesas. Mínimo entre ejes 6,842 m y p5 de mínimos 7,672 m con ruido OSM ±2 m. | Ninguna |

### Fuentes investigadas en la sesión previa

| 2026-12-18 | Lote 12, `banco-tramos` | **El Google My Maps del Rally Islas Canarias 2025 ya no existe.** Los cuatro `mid` de la nota de RTVC (24 a 27 de abril) dan 404 en `maps/d/kml`, en `maps/d/u/0/kml` y en el propio `viewer`. | Ninguna |
| 2026-12-18 | Lote 12, `banco-tramos` | **La web del organizador del Islas Canarias sí da salida y meta con coordenadas** (https://rallyislascanarias.com/es/2025/03/17/itinerario-del-49o-rally-islas-canarias-rally-de-espana/): 8 tramos de asfalto con 9 decimales. Sin vías intermedias: el camino más corto de OSM de Valsequillo a Telde da 14,36 km para 26,32 oficiales, así que cada tramo necesita `--via` (de la prensa local o de Lucas). | Ninguna |
| 2026-12-18 | Lote 12, `banco-tramos` | **Las fuentes de los rallies de tierra no dan coordenadas accesibles.** rally-maps.com devuelve 468 (barrera antirrobots, no se esquiva); la guía de espectadores de la Lousã enlaza un mapa de Google Drive sin acceso público; los de Sardegna (`2024.rallyitaliasardegna.com/guida_alle_ps/...`) ofrecen un PDF que no se pudo leer y las notas del organizador no nombran salida ni meta; el libro 1 de Portugal 2024 es administrativo. | Ninguna |

## Ediciones propuestas

### docs/02-arquitectura.md

En §6.2, completar la tabla de fuentes y sustituir el paso 2 por el procedimiento probado en el lote 12.

> El banco regional usa OSM con atribución y ODbL. La altura en España se toma del MDT05 del IGN/CNIG por WCS, Elevacion4258_5 en EPSG:4258, CC BY 4.0 scne.es. En el resto de Europa se usa EU-DEM de Copernicus y AEMA vía OpenTopoData, a 25 m. La consulta de alturas se hace sobre el eje cada media celda (2,5 o 12,5 m). Se descartan huecos y se interpola sobre puentes y túneles. La gaussiana vertical usa σ = 3 o 15 m, respectivamente. El perfil publica los radios de la mejor fuente que recupere los acuerdos críticos de lazadas y sierra (hoy solo MDT05). Las pendientes y los radios del terreno requieren contraste antes de aplicarlos como límites del firme. No se infiere irregularidad, peralte ni ancho. Las mediciones por carretera y fuente se conservan en `tools/stages/datos/`.

En el paso 4, añadir que los pares y tríos se forman dentro de cada carretera. Los límites de detección de 12° y 40 m son del analizador. Las curvas de radios poco fiables por espaciado de nodos mantienen sus giros, con radios fuera del perfil. Las referencias de Finlandia quedan separadas.

### docs/07-entorno-y-portabilidad.md

Añadir la comprobación sin red `python -B tools/stages/bank.py --check` y el enlace a `tools/stages/README.md` para actualizar desde la caché con Python 3.12. La selección y las mediciones son opcionales para compilar.

### docs/08-bitacora-de-desarrollo.md

Anotar el cambio de alcance a referencias regionales, la comparación de modelos de 5 y 25 m sobre 19 trazas, el sesgo hacia trazados densos y el riesgo de confundir el terreno con el firme. El banco se reproduce desde los JSON versionados.

Pide de lo compartido: ninguna.
