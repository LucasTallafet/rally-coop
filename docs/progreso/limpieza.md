Fragmento de `limpieza` (lote 8, carril plataforma). Lo pasa el integrador a `progreso.md`.

## Fila del registro

| Fecha | Fase | Horas | Qué se hizo | Siguiente paso |
| --- | --- | --- | --- | --- |
| 2026-11-25 | 3 · lote 8 `limpieza` | | Quitados los 7 tests de la rejilla cercana vieja del tramo (6 de `test_stage_draw.cpp` y 1 de `test_stage_edges.cpp`, más la parte del anillo de `choosing chunks`), `StageNearSampler` (`stage_near.{h,cpp}`) y `near_drawn_height`/`near_fade`. `NearRing` se queda (la usa `NearGrid`/`ZoneDraw`) y gana su propio `test_near_ring.cpp` sobre `sim::TestZone` (misma muestra tras primer llenado, movimientos en 4 sentidos y diagonal, coordenadas negativas, saltos de `cells()-1` y `cells()`, 0 reservas). `--tramo` se resuelve desde la carpeta del exe: `data_path.{h,cpp}` en `rally_loop` (`find_upwards`, `resolve_data_path`, `utf8_path` movido), `find_data_file` la usa y `main.cpp` resuelve `--tramo` del banco y del juego; con `test_data_path.cpp`. Comentarios falsos corregidos. Sin cambios en sim, huella, telemetría, `kSimVersion`, `.rrec`, protocolo ni capturas. | `marcha-atras` fusionada: texto de «Bajar marcha» (`drive_keys.cpp:60-62` y `teclas.md:17`). `irregularidad-b-dibujo`: su `--stage-shot --tramo` debe pasar por `resolve_data_arg`. |

## Hallazgos

| Fecha | Dónde | Hallazgo | Consecuencia |
| --- | --- | --- | --- |
| 2026-11-25 | Lote 8, `limpieza` | La verificación del lote 7 decía que `NearRing` solo la usaban los tests; la usa `NearGrid`, y con ella `ZoneDraw` (zona y carretera de la 2.6b) | Se queda y gana tests propios |
| 2026-11-25 | Lote 8, `limpieza` | `NearGridConfig::extra_colors` es código muerto (solo lo pasaba el tramo), pero está en el shader de la carretera de la 2.6b | No se toca; candidato a quitar más adelante |
| 2026-11-25 | Lote 8, `limpieza` | `--car` (`main.cpp`) tiene el mismo fallo que tenía `--tramo`: la ruta relativa solo vale desde el directorio actual | Fuera de la tarea; se puede resolver con `resolve_data_arg` |
| 2026-11-25 | Lote 8, `limpieza` | La revisión de `irregularidad-b-dibujo` (líneas 13, 19 y 127) da por existentes `stage_near.cpp`, `near_fade` y números de línea de `test_stage_edges.cpp` | Se recuperan con `git show <commit de limpieza>^:src/platform/stage_near.cpp` si hacen falta |

## Ediciones propuestas

**`docs/07-entorno-y-portabilidad.md`, fila de `--tramo` (línea 231).** Añadir al final de la descripción: «La ruta se busca en el directorio actual y, si no está, desde la carpeta del exe hacia arriba (hasta 8 niveles); vale también para `--bench-stage`.»

**`docs/02-arquitectura.md`, módulos de plataforma.** Añadir: «`data_path` (en `rally_loop`, sin raylib): `find_upwards` y `resolve_data_path` resuelven los archivos de datos y los de `--tramo` desde el directorio actual o desde la carpeta del exe hacia arriba. `find_data_file` es su envoltorio con `GetApplicationDirectory()`.»

**`docs/08-bitacora-de-desarrollo.md`, lote 8.** Añadir: «`limpieza`: se quitó la rejilla cercana del tramo en los tests (`StageNearSampler`, 7 tests); `NearRing` se quedó porque la usa la zona, y tiene sus propios tests. `--tramo` ya no depende del directorio actual.»

## Pide de lo compartido

- `docs/teclas.md` no cambia. El texto de «Bajar marcha» queda para después de `marcha-atras`.
