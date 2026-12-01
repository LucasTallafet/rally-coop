# `limpieza-2` (lote 9, carril juego)

Estado: lista en juego; **pendiente del arreglo de plataforma** (abajo), que tiene que entrar en el mismo lote antes de jugarlo y de `promover.ps1`. Informe: `mensajes/limpieza-2-informe.md` de la copia de la rama. **Aviso:** mientras plataforma no pase el origen (más abajo), `-notas-bot.csv` sale con `copiloto` en todas sus filas.

## Fila del registro

| Fecha | Fase | Horas | Qué se hizo | Siguiente paso |
| --- | --- | --- | --- | --- |
| 2026-12-01 | 3 | | `limpieza-2` (lote 9, carril juego). Registro de notas a `format=3`: columna `origin` (`copiloto` o `bot`) al final, detrás de `erased`; el 3 es el 2 con una columna más (no había lector del registro en C++ ni en `tools/`, así que no se escribe uno). `append_notes_log_row` pide el origen; `NotesLog::append` lo lleva con valor por defecto `Copilot` hasta que plataforma lo pase. Comentarios de las teclas 7, 8 y 9 (`actions.h`, `test_tablet_toggle.cpp`) reescritos con la orden de la tablet (T o Norte). Test nuevo del hueco del bot, medido en segundos: ningún par de órdenes a menos de 0,4 s en `sierra` y al menos un par justo a `kBotOrderGapSteps` (el limitador actúa). Huella `0x66c9e3a86632750e`, reservas 1990, telemetría `0xfe3c612ddcaa6805`, `kSimVersion` 8, `.rrec` 8 y red 5: sin cambios. Sin validar a ojo | Arreglo de plataforma (abajo): un solo archivo por pasada |

## Hallazgos

| Fecha | Prueba | Resultado | Decisión afectada |
| --- | --- | --- | --- |
| 2026-12-01 | `limpieza-2`: quién lee el registro de notas | Nadie en C++ ni en `tools/`; solo tests que comparan texto o buscan subcadenas, y ninguno mira la columna | Ninguna |

## Ediciones propuestas

Se aplican cuando entre el arreglo de plataforma (con un solo archivo por pasada).

**`docs/02-arquitectura.md`, línea 465 (copiloto bot):** cambiar «el registro del bot es otro archivo (`-notas-bot.csv`)…» por: «el registro de la pasada es uno solo; cada fila lleva en `origin` si la orden fue de una persona (`copiloto`) o del bot (`bot`)».

**`docs/08-bitacora-de-desarrollo.md`, sección del registro de notas (el texto de la truncación del registro, línea 164):** el registro del bot dejó de ser otro archivo; el formato 3 añade `origin` y el 2 sigue siendo válido (un archivo del 2 es todo de personas). Con un solo archivo se abre una vez por tramo y solo se cierra en `close()`, así que ya no hay que evitar que una reapertura lo trunque.

Sin ediciones de `docs/07`.

## Pide de lo compartido: arreglo de plataforma (`carril-plataforma`, en serie)

- `src/platform/notes_host.{h,cpp}`: un solo `NotesLog`. Quitar `bot_log_`, `bot_log_path_`, `bot_log_name` y `bot_log_open()`. `apply_person_order` escribe con `NoteOrigin::Copilot` y `apply_bot_order` con `NoteOrigin::Bot`; quitar el cierre del registro del bot en `close()`. Después, quitar el valor por defecto de `NotesLog::append` (carril juego, una línea).
- El paso no debe decrecer entre filas al cambiar de origen: la persona se aplica con el paso del fotograma y el bot con el de su buzón.
- `tests/platform/test_notes_bot.cpp`: el registro del bot pasa a `pasada-notas.csv`. Test nuevo: el bot canta, llega un copiloto (fila `vaciar` con origen `bot`), la persona manda órdenes, se cierra: un solo archivo con las dos clases (criterio «el registro de una pasada con el bot y con una persona tiene las dos clases de origen»).
- `src/platform/demo_world_keys.cpp:145` (texto de F, «-notas-bot.csv») y `docs/teclas.md`.
