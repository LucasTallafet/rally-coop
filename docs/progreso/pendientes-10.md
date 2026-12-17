# Fragmento: pendientes-10 (lote 11, carril plataforma)

## Fila del registro

| 2026-12-17 | 3 | | Lote 11, `pendientes-10`: cuatro pendientes del lote 10, solo tests. (1) `help_split`: fuerza 8 filas y comprueba que Conducir se parte con su título repetido (la rama que nadie ejecutaba). (2) «Zona» ya sale en amarillo (240,200,120, como los demás títulos) en `interior_ayuda.png`: no hay cambio de código ni de captura. (3) `test_notes_bot.cpp`: una carpeta temporal por proceso y por `Fixture` (`ctest -j 8` ya no choca). (4) `tilde_paths`: `.rrec` y `perfiles.csv` en `rally_prueba_ñandú_á`. Sin cambios en `src/`, simulación, huella, hashes ni `kSimVersion` | |

## Hallazgos

| Fecha | Qué | Resultado | Decisión |
| --- | --- | --- | --- |
| 2026-12-17 | «Zona» en blanco en la ayuda | Es el título del bloque `KeyBlock::Zone` (filas G, M, U, Y) y se dibuja en `kTitle` como los demás; medido en el golden, mismo color que «Cámara y asiento». En el golden se ve más pálido solo por ser un título corto | Ninguna; test que fija que es celda de título |
| 2026-12-17 | `tilde_paths` | Cubre `io::write_file`/`read_file` y `append_profile_row` con tildes en UTF-8. No cubre el fallo real (`GetApplicationDirectory` en ANSI leído como UTF-8) | Para el consultor, como ya está apuntado en `marca` |

## Ediciones propuestas

Ninguna.

Pide de lo compartido: nada. Aviso para el integrador: `lote-11/notas-tablet` también añade líneas a `tests/platform/CMakeLists.txt`.
