## Fila del registro

| Fecha | Fase | Horas | Qué se hizo | Siguiente paso |
| --- | --- | --- | --- | --- |
| 2026-11-17 | 3 | | **Lote 8, `tramo-largo`.** `data/stages/sierra.stage` («Sierra (prueba)»): tramo de montaña de 3836 m escrito a mano en el formato 2 con la capa de irregularidad, con el ritmo de Medina Azahara. 119 primitivas: secuencia rápida (6, 6, 6, 5), cresta en recta (R_v 286 m: «6 sobre cresta»), curvas que se cierran (R 70 → 32 y R −90 → −45) y que se abren (R 30 → 80), lazadas subiendo al 8 % (horquillas de R 16 y 17), dos crestas con curva tapada detrás (R_v 171 y 214), una secuencia lenta «2 y 3 y 2», una horquilla de R 18 bajando, un salto (R_v 70 m en s 2975: el coche de referencia despega desde 94 km/h) y la bajada; grava el 67 %, tierra en lo alto (1580–2160, semiancho 2,7 m) y asfalto en mal estado desde 3150 (capa ×1,5); desnivel +160 / −110 m. Medido con la definición del juego: 28 cambios (7,30 por km), radio mínimo mediano 55,0 m y p10 22,2 m, 3 horquillas, pendiente p90 10,0 % (Medina: 7,74, 47,2, 19,6, 3, 10,6). Capa encendida también en las lazadas (los brazos quedan a 32,4 m: ningún lado de la banda acaba en el eje medio con otra pasada; apagarla ahorraría 96 de 4687 secciones). El conductor de test lo completa con y sin la capa (282,7 s, sin salirse ni recolocar, 3 parciales). Coste: carga del mundo 1,43 s (`lazadas_irregular` 0,68 s), 4687 secciones (×3,0), 805 992 triángulos, 14,6 MB de Jolt; paso 0,050 / 0,071 ms (media / p99; `lazadas_irregular` 0,046 / 0,096); dibujo a 120 km/h, CPU 0,16 / 0,22 ms (`lazadas_irregular` 0,13 / 0,16), 2,53 M triángulos y 67 MB de búferes, proceso del juego 466 MB privados (281–289 con `lazadas_irregular`). Tests 832 → 838 en Release; Debug 808 → 813 (sin los 20 excluidos; la conducción por sierra y la costura de sierra, solo en Release); los hashes de sierra, los mismos en Debug y en Release. Huella `0x66c9e3a86632750e`, reservas 1990, telemetría `0xfe3c612ddcaa6805`, `kSimVersion` 5 y los hashes de `lazadas` y `lazadas_irregular` sin cambios; hashes de sierra nuevos (texto `0x766a15b51a9cd150`, suelo `0xb3431ec6a5f33a8f` y sin la capa `0x251d463898c17c6a`, estado `0x501dd176784c8549`). Sin validar a ojo | `irregularidad-b` (actualiza los hashes de sierra) |

## Hallazgos

| Fecha | Prueba | Resultado | Decisión afectada |
| --- | --- | --- | --- |
| 2026-11-17 | `tramo-largo`: el analizador con el perfil `map` sobre sierra (puntos cada 15 m) | 27 cambios (7,05 por km), radio mínimo mediano 59,7 m y p10 29,0 m, 3 horquillas, pendiente p90 8,8 %; con el perfil `clean`, 28, 7,30, 56,0, 22,8 y 10,0 %. El perfil `map` infla los radios cerrados (p10 ×1,27) y suaviza la pendiente: Medina, medido con `map`, sería algo más cerrado de lo que dicen sus cifras | Ninguna |
| 2026-11-17 | `tramo-largo`: la irregularidad en lazadas que no se apilan | Con horquillas de R 15–20 (la nota H con μ 0,72) los brazos quedan a 2·(R + L²/24R) ≈ 33 m: la banda no llega al eje medio (10 m del borde) y no hay talud ni muro (muro más empinado del tramo, 4,0°). La capa encendida solo añade 96 secciones de 4687 | Ninguna (el motivo de apagarla en `lazadas_irregular` no se da) |
| 2026-11-18 | `tramo-largo`: memoria del juego con un tramo de 3,8 km (`--bench-stage`, 120 km/h) | 466 MB privados del proceso (281–289 con `lazadas_irregular`): búferes del dibujo 67 MB (2,53 M triángulos) y suelo de Jolt 14,6 MB. Con la misma densidad, un tramo de 5 km rondaría los 500 MB | Ninguna hoy; los trozos con origen propio y el dibujo por ventana (fase 4) |

## Ediciones de `docs/02`, `07` y `08`

### `docs/02-arquitectura.md` §6.6, en «**Cifras (i3-8100, Release):**», al final del párrafo (tras «… medidos.»), añadir:

> `sierra.stage` (3836 m, el tramo de montaña del lote 8, con la capa también en sus lazadas, que no se apilan): 4687 secciones, 805 992 triángulos, 325 baldosas, carga del mundo de 1,43 s (`StageTrack::build` 0,19 s, `StageGround::build` 0,32 s) y 14,6 MB de Jolt; sin la capa, 2559 secciones y 0,85 s. Costura: 9364 lados, 10 en casos aviso (b), escalón máximo 28,9 mm fuera de ellos. Validación: \|d''\| = 0,0050, \|z''\| = 0,0031 m⁻¹ (en el ×1,5 del asfalto) y \|β'\| = 0,19 %/m.

### `docs/07-entorno-y-portabilidad.md`, tabla de opciones, fila de `--tramo`, añadir al final de la descripción:

> . Tramos del repositorio: `data/stages/lazadas_irregular.stage` (el de siempre), `data/stages/lazadas.stage` y `data/stages/sierra.stage` (3,8 km de montaña, lote 8)

### `docs/08-bitacora-de-desarrollo.md` §4, añadir:

> **Tramo largo a mano (lote 8).** Con horquillas de R 15–20 m (las que dan una H con la grava de referencia y un p10 de radios como el de Medina Azahara), una lazada no puede apilar los brazos como `lazadas` (R 6, 13 m): quedan a ~33 m y la banda no llega al eje medio, así que la capa de irregularidad se queda encendida. El tramo se escribió con un script fuera del repositorio (lista de curvas clotoide–arco–clotoide y alzado por pendientes) y se midió con el modo `sierra` de `rally_stage_measure`; el formato 2 bastó para todo.

## Pide de lo compartido

- Nada.
