Registro:

| 2026-11-25 | 3 | | Lote 8, `bajar-marcha-texto`. Texto de la acción «Bajar marcha» (`src/platform/drive_keys.cpp`) y línea de `docs/teclas.md` puestos al día con `marcha-atras`: de 1 a N en automático por debajo de 6 km/h y de N a R por debajo de 6 km/h, hacia delante o hacia atrás. Solo texto: sin cambios de simulación, huella, kSimVersion ni formatos. | |

Hallazgos:

| 2026-11-25 | bajar-marcha-texto | `keys.cpp:334` y `keys.h:220` hablan de «parado = menos de 2 km/h» para otras acciones (no tocadas); no son de «Bajar marcha». | Se dejan como están. |

Ediciones propuestas: ninguna.

Pide de lo compartido: nada.
