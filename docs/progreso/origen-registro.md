# `origen-registro` (lote 9, arreglo, carril plataforma)

Estado: lista (ver el informe `mensajes/origen-registro-informe.md` de la copia de la rama). **Pendiente después:** un pequeño commit de juego que quite el valor por defecto de `NotesLog::append` (abajo), antes de `promover.ps1`.

## Fila del registro

| Fecha | Fase | Horas | Qué se hizo | Siguiente paso |
| --- | --- | --- | --- | --- |
| 2026-12-02 | 3 | | `origen-registro` (lote 9, arreglo de `limpieza-2`, carril plataforma). Un solo `NotesLog` por pasada (`pasada-notas.csv`): fuera `bot_log_`, `-notas-bot.csv` y `bot_log_open()`. `apply_person_order` registra con origen `copiloto` y `apply_bot_order` con `bot` (también los vaciados del bot). El paso del registro no decrece al alternar orígenes: en `pump` el buzón del bot se aplica antes de las órdenes de la persona (dentro del `if (stage_)`, tras `resolve_bot_state(..., true)`, solo si el bot está activo); los vaciados del bot y las órdenes de la persona llevan el paso del fotograma, y las cantadas del bot el de su buzón. Apagar con F y pasar a activo ya dejaban el buzón a 0 en `resolve_bot_state`, así que el cambio no altera esos casos. Texto de F y `docs/teclas.md` sin segundo archivo. Tests: origen mixto en un archivo (bot, copiloto por red, bot) y el caso de un copiloto que viene y va entre dos `pump` (falla con el orden antiguo, comprobado). Huella `0x66c9e3a86632750e`, `kSimVersion` 8, telemetría `0xfe3c612ddcaa6805`, reservas 1990, `.rrec` 8 y red 5 sin cambios. Sin validar a ojo | Commit de juego que quita el valor por defecto de `NotesLog::append`; Lucas abre `…-notas.csv` tras una pasada con el bot y cantando encima |

## Hallazgos

| Fecha | Prueba | Resultado | Decisión afectada |
| --- | --- | --- | --- |
| 2026-12-02 | `origen-registro`: el registro del bot ya no necesita otro archivo | `NotesLog::open` trunca, pero `open_log` solo se llama con el registro cerrado y este solo se cierra en `close()` (que llaman `start_stage`, `start_without_stage` y el destructor): una apertura por tramo | Sustituye la fila del 2026-11-25 de `docs/progreso.md` (lote 8, `conexiones`: «el bot lleva su propio `NotesLog`»): ya no mezcla fuentes por archivo sino por la columna `origin` |
| 2026-12-02 | `origen-registro`: orden del paso entre filas | El único descenso posible del paso estaba en `pump` (persona con el paso N y después el buzón del bot con k < N, hasta 23 pasos) si un copiloto se conectaba, mandaba y se iba entre dos `pump`; reproducido en un test y corregido | Ninguna |

## Ediciones propuestas (las aplica el integrador)

- **`docs/02-arquitectura.md`, línea 44 (Notas):** `format=2` pasa a `format=3`; añadir al final de la lista de columnas `,origin` («`copiloto` o `bot`; un solo archivo por pasada con las dos clases»).
- **`docs/02-arquitectura.md`, línea 465 (copiloto bot):** cambiar «el registro del bot es otro archivo (`-notas-bot.csv`)…» por: «el registro de la pasada es uno solo; cada fila lleva en `origin` si la orden fue de una persona (`copiloto`) o del bot (`bot`)»; «así el registro del bot sale igual dos veces» pasa a «así las filas del bot del registro salen iguales dos veces»; añadir que el vaciado del bot (al encenderlo, al llegar o al irse un copiloto) lleva origen `bot` y el paso del fotograma, y que en `pump` el buzón del bot va antes que las órdenes de la persona para que el paso no decrezca.
- **`docs/08-bitacora-de-desarrollo.md`, línea 164:** no borrar la última frase (es historia); añadir una entrada «Origen-registro (lote 9)»: el registro del bot dejó de ser otro archivo; el formato 3 añade `origin` y el 2 sigue siendo válido (un archivo del 2 es todo de personas); con un solo archivo se abre una vez por tramo y solo se cierra en `close()`, así que ya no hay que evitar que una reapertura lo trunque; y la razón del orden del buzón en `pump`.
- **`docs/progreso.md`, línea 158:** marcar la fila del 2026-11-25 como sustituida por el hallazgo de arriba.
- Sin ediciones de `docs/07`.

## Pide de lo compartido: commit posterior de juego (`carril-juego`)

Quitar el valor por defecto de `NotesLog::append` (origen obligatorio). Son cuatro sitios, ninguno de plataforma:
- `src/io/notes_log.h:65`: quitar `= NoteOrigin::Copilot`.
- `src/io/notes_log.h:62`: quitar el comentario de transición.
- `tests/io/test_notes_log.cpp:120` y `:193`: pasar el origen (en la 193, quitar además el comentario «por defecto: una persona»).

Plataforma ya pasa el origen en sus dos llamadas, así que el commit compila sin más cambios.
