# Fragmento: marca (lote 11, carril plataforma)

## Fila del registro

| 2026-12-16 | 3 | | Lote 11, `marca`: Intro o el botón Este del mando (B Xbox, Círculo PlayStation, A Switch Pro) apunta el momento en `grabaciones/<grabación>-marcas.csv`, junto al `.rrec`. Columnas `paso,s,t,kmh,perfil,numero`, con `# format=1` una sola vez; `paso` = `telemetry().step` del último paso (la columna `step` de `rally_replay run --telemetry`), `s` y `t` vacíos fuera del tramo, `perfil` el nombre del perfil de prueba o vacío. Vale en marcha, en pausa, en la zona, en el tramo, a ciegas y con perfiles; no en la ventana del copiloto ni con `--golden`. Sin marcas no hay archivo, y sin pasos simulados no hay marca. Aviso «marca N» de 1 s (hueco `Overlay::Message::Mark`, el segundo de la lista para que se vea en pausa con el bot) y un pitido con el tono del peligro que suena también en pausa (contador `mark_beeps`). `MarkLog` y el nombre base (`recording_sibling_name`, que usan ahora también las notas, con el mismo nombre) viven en `rally_loop`; `csv_field` sale de `profile.cpp`. Sin volcado a disco en el fotograma de la pulsación. `.rrec` 8, `SaveState`, simulación, huella, hashes y `kSimVersion` sin cambios. Captura `interior_ayuda.png` cambia (fila nueva en Grabación); `docs/teclas.md` regenerado | |

## Hallazgos

| Fecha | Qué | Resultado | Decisión |
| --- | --- | --- | --- |
| 2026-12-16 | Los mensajes visibles son dos (`kMessageLines = 2`) y «PAUSA» y el del bot son fijos | Con `Mark` entre `Bot` y `Profile` el aviso no se vería en pausa con F encendido; por eso va justo después de `Overflow` (1 s, solo tapa a los demás ese tiempo) | Ninguna |
| 2026-12-16 | `GetApplicationDirectory` llega en ANSI y las escrituras lo leen como UTF-8 (con tildes en la ruta del exe, el `.rrec`, las notas, `perfiles.csv` y ahora las marcas van a otra carpeta que la que se ve) | La marca no lo arregla, para que sus archivos queden junto al `.rrec`. El `ofstream` abre con `utf8_path`, como las demás escrituras | Para el consultor: arreglarlo cambia dónde van las grabaciones |
| 2026-12-16 | `rally_replay` no tiene un salto a un paso | Para abrir la grabación en una marca: `rally_replay run <grabación>.rrec --telemetry <csv>` y buscar la fila con `step` = `paso` | Ver la edición de `docs/07` |
| 2026-12-16 | `lote-11/notas-tablet` también añade una línea a `tests/platform/CMakeLists.txt` (`test_notas_tablet.cpp`) | Choque trivial en esa lista al fusionar | Para el integrador |

## Ediciones propuestas

**`docs/07-entorno-y-portabilidad.md`, §8 (referencia rápida de la demo), junto a las capturas y el registro por fotograma (C y L), un párrafo nuevo «Marcas del conductor»:**

> **Marcas del conductor.** Con el coche en marcha (o en pausa), Intro en el teclado o el botón Este del mando (B Xbox, Círculo PlayStation, A Switch Pro) apunta «aquí pasó algo raro» y sigues conduciendo. Cada pulsación añade una fila a `grabaciones/<grabación>-marcas.csv`, junto al `.rrec` con el mismo nombre base, y se ve «marca N» un segundo con un pitido corto. El archivo es un CSV con `# format=1` en la primera línea y las columnas `paso,s,t,kmh,perfil,numero`: `paso` es el último paso de simulación completo (el mismo número que la columna `step` de `rally_replay run --telemetry`: 1 tras el primero), `s` y `t` son la posición en el tramo (vacías en la zona y en el recinto), `kmh` la velocidad, `perfil` el nombre del perfil de prueba activo (vacío sin `--perfiles`) y `numero` la cuenta de la grabación (1, 2, 3...). Una grabación nueva (reiniciar, cambiar de perfil o de ajuste que reconstruye el mundo) empieza otro archivo con el contador en 1; sin marcas no se crea archivo, y justo tras reconstruir (sin pasos) no se puede marcar. Para ir a una marca: `rally_replay run <grabación>.rrec --telemetry <csv>` y buscar la fila con `step` = `paso`. Con el mando, la marca llega un fotograma tarde (unos 4 pasos a 60 fps): es lo que ya pasa con la pausa. No entra en la grabación ni en la simulación, y no vale en la ventana del copiloto ni con `--golden`.

Pide de lo compartido: nada.
