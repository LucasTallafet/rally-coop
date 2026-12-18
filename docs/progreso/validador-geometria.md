## Registro de sesiones (fila)

| 2026-12-18 | 4 · lote 12 `validador-geometria` | | Lote 12, `validador-geometria` (sim): capa 1 del validador en `src/gen` (biblioteca nueva `rally_gen`, con `rally_sim` y sus flags de coma flotante, sin raylib ni SDL; no la enlaza el exe). `gen::validate_geometry(const sim::StageAxis&, const GeometryLimits&)`, pura y sin abortos: autointersección, lazo (racha de un signo que gira ≥ 2π), pliegue, separación, pendiente, radios verticales (un PIV sin curva da R 0) y ritmo del peralte en las juntas (13,2/t_F = 1,47 %/m), sobre el esqueleto y con las prolongaciones de entrada y frenada; fallos agrupados en rachas y ordenados por s. Por la respuesta del consultor (opción C) y la revisión del plan (B1), la planta rechaza lo que `StageTrack::build` no carga: hueco entre arcenes ≥ `min_gap` = 2·(1,5 + 0,05) = 3,1 m y el muro de la banda ≤ 80° (3 + desnivel/tan 80° en huecos ≤ 20 m); pliegue con R − núcleo ≥ 1,55 m más el muro a lo largo de las cabezas y del abanico. Premisas comprobadas contra `build()`: horquillas con hueco 3,2 / 3,0 m (carga / no carga), desnivel 5 / 7 m con hueco 4 m, esquinas de R − núcleo 1,6 / 1,5 m, R 5,6 al 6 / 12 %, y una horquilla con clotoides de 10 m que carga; en las que no cargan, la s del error de `build()` cae en el fallo de la capa 1. `lazadas` pasa: hueco mínimo 5,832 m (s 659,0 / 830,0; eje a eje mínimo 13,355 m) y holgura mínima 0,50 m frente al muro (exigido 5,346 m con 13,31 m de desnivel; muro equivalente 77,92°, el que midió formato-2). `sierra` falla solo el salto: R_v convexo 70 m en 2971,5–2978,5 (mínimo provisional 150). 30 km sintéticos: solo 24 juntas de peralte, la peor 2,50 %/m. Coste en los 30 km (Release): mediana 32,3 ms, máximo 37,6 ms en 20 llamadas (`rally_gen_measure`, nuevo, fuera de ctest). 18 tests nuevos en `rally_tests_sim`; Release 1169 → 1187. Huella `0x2a201e3ead15195e`, reservas 1980, telemetría `0x4d2a66ced660c5ad` y `kSimVersion` 9 sin cambios. Sin validar a ojo (no hay nada que ver) | Lote 13: los límites del banco de tramos; lo de los saltos frente al mínimo convexo |

## Hallazgos (filas)

| 2026-12-18 | Lote 12, `validador-geometria` | **En `build()` mandan las reglas de la banda, no las validaciones 1 y 2.** La banda pide 3,1 m entre núcleos y 1,55 m del núcleo interior al centro de curvatura; las validaciones 1 (0,5 m) y 2 (1,5 m) de `stage_track.cpp` nunca son las que rechazan. Además, el muro de 80° de la banda hace que el hueco exigido crezca con el desnivel: en `lazadas`, entre el brazo 1 y la horquilla 2 (13,3 m de desnivel), pide 5,35 m y hay 5,85 (77,92°). Es la regla que más aprieta las lazadas apiladas | La capa 1 copia las reglas de la banda; si la banda cambia, cambian `GeometryLimits` y sus tests de premisas |
| 2026-12-18 | Lote 12, `validador-geometria` | **Un radio convexo mínimo fijo prohíbe los saltos.** El salto de `sierra` (PIV 2975, de −2 a −12 % en 7 m) es R_v 70 m, frente al mínimo provisional de 150 m; es el único fallo del tramo. Los saltos están en el diseño (dial de peligros con «salto», `05` del 2026-11-17) y el formato no los marca (`02` §6.7) | Lote 13: decidir si el formato marca los saltos o si el mínimo convexo sale del banco con los saltos aparte |
| 2026-12-18 | Lote 12, `validador-geometria` | **La capa 1 mira el esqueleto; la calzada real se aparta.** Con la irregularidad, los bordes se mueven hasta σ_max·(A_axis + A_width + A_edge) por lado: en el asfalto de `sierra`, (0,45 + 0,25 + 0,12) × 1,5 = 1,23 m, y la ondulación suma un 1–1,6 % de pendiente | Lote 13: o la capa 1 suma esas cotas al núcleo, o el generador apaga la irregularidad donde el hueco es justo (como `lazadas_irregular` entre brazos) |
| 2026-12-18 | Lote 12, `validador-geometria` | **Huecos conocidos de la capa 1 frente a `build()`.** No ve: dos partes con \|Δs\| ≤ 50 m que se acercan (la banda mira desde \|Δs\| > 1 m; en una esquina de R − núcleo = 1,5 m, `build()` falla ya 2 m antes del arco), los triángulos invertidos de las rampas, los lados que siguen enfrentados entre dos tramos enfrentados aunque el eje medio pase de 10 m, ni la irregularidad. El pliegue con clotoides de 20 m no se pudo probar en R 5,6 (la clotoide sola gira más que la curva); con 10 m carga como el arco | El generador del lote 13 sigue llamando a `build()` después de la capa 1 |

## Ediciones propuestas

### docs/02-arquitectura.md

§6.4, tabla «Validador en 4 capas», fila «1 · Geometría», columna «Comprueba» (texto del consultor con lo que añadió la revisión del plan, B1):

> Sin autointersecciones ni pliegues; hueco entre los arcenes de dos partes con |Δs| > 50 m de al menos `min_gap` (por defecto, el mínimo que carga `StageTrack::build`, 3,1 m; el lote 13 lo sube si el banco de tramos reales lo pide) y de lo que pide el muro de 80° de la banda con el desnivel entre las cabezas de las cunetas (hueco ≤ 20 m); en el interior de las curvas, la cuneta, el talud mínimo y el muro de 80° caben antes del centro de curvatura; pendientes, radios verticales y ritmo del peralte en las juntas dentro de sus límites. Mira el esqueleto con las prolongaciones de entrada y frenada (`gen::validate_geometry`, `src/gen/geometry_validator.h`).

§6.4, columna «Coste» de la misma fila: «Milisegundos (32 ms en 30 km, Release)».

### docs/05-decisiones.md (fila del consultor; la aplica el integrador en el cierre del lote 12)

| 2026-12-18 | Separación entre partes (capa 1 del validador) | «Dos anchos de calzada con arcenes más un margen» (`02` §6.4) | Hueco entre arcenes ≥ `min_gap`, que por defecto es el mínimo que acepta `StageTrack::build`; provisional hasta medir en el banco (lote 13) | Con «dos anchos» no caben las lazadas apiladas, aceptadas el 2026-11-08 (horquillas de R ≲ 9 m), y no había ningún dato real detrás de la regla |

Nota para el consultor: con la decisión B1 del revisor de diseño, la capa 1 exige además el muro de 80° de la banda (3 + desnivel/tan 80° en huecos ≤ 20 m), que también es «lo que acepta `build()`». Si quiere que la fila lo diga, en «Ahora»: «… el mínimo que acepta `StageTrack::build` (3,1 m, y el muro de 80° con el desnivel) …».

### docs/07-entorno-y-portabilidad.md

Ninguna.

### docs/08-bitacora-de-desarrollo.md

Al final, sección nueva:

> **Lote 12, `validador-geometria`: la capa 1 copia a `build()`, no al papel.** `02` §6.4 pedía «dos anchos de calzada más un margen» entre partes, y con eso no cabían las lazadas apiladas que ya estaban aceptadas. El consultor cambió el criterio: la capa 1 rechaza lo que `StageTrack::build` no carga, y nada más. Al leer `build()` resultó que lo que manda no son sus validaciones (1,5 m entre núcleos, 0,5 m de margen en las curvas) sino la banda de entorno: la cuneta y el talud piden 3,1 m entre núcleos y 1,55 m hasta el centro de curvatura, y el muro de 80° hace crecer el hueco con el desnivel. En `lazadas` eso deja 0,50 m de holgura, con el mismo muro de 77,92° que se midió en formato-2. Cada regla tiene un test que construye el tramo con `build()` a los dos lados del umbral.

## Pide de lo compartido

- `cmake/CheckBuildRules.cmake` (del integrador): añadir `rally_gen` al `foreach` condicional de la línea 19 (`foreach(_t rally_game rally_tests_game rally_net rally_tests_net)`, para que entre en `_our_targets` y `_sim_targets`) y a la lista de la comprobación 4 (línea 146, `_nolib_targets`, con un `if(TARGET rally_gen)` como los de `rally_game` y `rally_net`). Hoy lo cubren el cierre de enlaces de `rally_tests_sim` y `fp_guard.h` (que entra con `sim/rmath.h`).
