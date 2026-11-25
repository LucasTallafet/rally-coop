Fragmento de `conexiones` (lote 8, carril plataforma). Lo pasa el integrador a `progreso.md`. Hecha solo la parte 1 (el bot); la parte 2 va al arreglo `conexiones-tablet`.

## Fila del registro

| Fecha | Fase | Horas | Qué se hizo | Siguiente paso |
| --- | --- | --- | --- | --- |
| 2026-11-25 | 3 · lote 8 `conexiones` (parte 1) | | El copiloto bot (`game::CopilotBot`) en el host del modo tramo. `NotesSession` lo construye por mundo (`attach_bot`, tras `start_stage`) y `DemoWorld::step` lo llama en cada paso con el paso, la `s` y la velocidad de la simulación (`bot_step`); corre siempre y solo su salida se condiciona. Sus órdenes pasan por un buzón de 2 plazas (`static_assert(kMaxStepsPerFrame < kBotOrderGapSteps)`) y `flush_bot` (una vez por fotograma; `pump` lo hace con host) las aplica a la cola y a un registro propio `-notas-bot.csv` (mismo `format=2`) con el paso y la `s` con que salieron. Tecla F (solo `kContextStage`, bloque Depuración) y `--bot-copiloto`. Encender el bot, o irse el copiloto con el bot encendido, vacía la cola con `clear_all_order()` (solo si no está vacía) y tira lo que queda de la nota a medias; al llegar un copiloto, se vacía la cola del bot y el bot calla. Mensaje fijo `Overlay::Message::Bot`: «notas: bot activo (F lo apaga)» / «notas: bot en espera, hay un copiloto conectado»; apagado no se dibuja nada. Sin host el bot funciona igual. 10 tests nuevos (`test_notes_bot.cpp`); los de teclas ya existentes cubren la fila nueva; `interior_ayuda.png` regenerada (la F entra en la ayuda). Release 963/963. Sin cambios en sim, game, net, io, huella, reservas, telemetría, `kSimVersion`, protocolo, `.rrec` ni registro `format=2`. | `conexiones-tablet`: parte 2 (tecla del copiloto, quitar 7/8/9, aplicar la orden de la tablet en el host, ventana con la tablet guardada). |

## Hallazgos

| Fecha | Dónde | Hallazgo | Consecuencia |
| --- | --- | --- | --- |
| 2026-11-25 | Lote 8, `conexiones` | `NotesLog::open` trunca el archivo: reabrir el registro de la persona tras cantar el bot lo borraría | El bot lleva su propio `NotesLog` (`-notas-bot.csv`); los dos pueden estar abiertos y ningún archivo mezcla fuentes |
| 2026-11-25 | Lote 8, `conexiones` | `CopilotBot` no expone si va a medias de una nota (`started()` es ambiguo) | `NotesSession` lleva un espejo de su cuenta (nota y orden), comprobado en un test contra `started()`; el bot de `src/game` no cambia |
| 2026-11-25 | Lote 8, `conexiones` | El indicador de arriba (velocidad, marcha, rpm, tramo, volante) ya está al límite del ancho en el peor caso | El estado del bot va en un mensaje fijo aparte, el último del enum de `Overlay::Message` (así no tapa errores ni avisos de red) |
| 2026-11-25 | Lote 8, `conexiones` | Coste (Release): construir el bot en `lazadas` 0,5 ms y en `sierra` 1,7 ms; `bot_step` ~40–100 ns por paso con la cola y el buzón | Despreciable frente al presupuesto del paso (0,5 ms); sin reservas en el paso |
| 2026-11-25 | Lote 8, `conexiones` | `--bench-*` y `--stage-shot` no construyen mundos de tramo con host, y `--golden` no lleva bot | El bot solo existe en el juego normal |

## Ediciones propuestas

**`docs/02-arquitectura.md` §10 (línea 442, notas del copiloto).** Añadir: «El copiloto bot de desarrollo (`game::CopilotBot`) lo llama el host en cada paso de la simulación (`DemoWorld::step`, justo tras `SimWorld::step`) con el paso, la `s` y la velocidad de ese paso, nunca con los del fotograma: así el registro del bot sale igual dos veces. Corre siempre en el modo tramo y solo su salida se condiciona (tecla encendida y sin copiloto conectado), para que al encenderlo a media pasada no cante lo que ya pasó. Sus órdenes pasan por un buzón de tamaño fijo y entran en la `NoteQueue` por el mismo camino que las del copiloto; el registro del bot es otro archivo (`-notas-bot.csv`).»

**`docs/07-entorno-y-portabilidad.md` §8.** (a) Tabla de opciones: fila nueva «`--bot-copiloto` | El copiloto bot canta las notas del tramo desde el arranque (solo en el modo tramo; la tecla F lo enciende y lo apaga). Con un copiloto conectado no canta y la pantalla lo dice. No se guarda en `ajustes.txt`.» (b) En la descripción de teclas: «F (solo en el modo tramo): enciende o apaga el copiloto bot de las notas; al encenderlo se vacía la cola; un mensaje fijo dice si está activo o en espera (copiloto conectado).»

**`docs/08-bitacora-de-desarrollo.md`, lote 8.** Añadir: «`conexiones` (parte 1): el bot se llama por paso y no por fotograma porque, con varios pasos por fotograma (hasta 24), el paso de cada nota dependería de cómo se agrupen los pasos; la salida del bot se condiciona, pero el bot corre siempre (su índice solo avanza al emitir). El registro del bot va en un archivo aparte porque `NotesLog::open` trunca.»

## Pide de lo compartido

- `docs/teclas.md` regenerado (una fila nueva, la F). Va en la rama.
- `interior_ayuda.png`: ver el informe (se comprueba con `golden.ps1`).
- Para `conexiones-tablet`: el cambio de `WorldAction`/`kWorldKeys` de esta tarea no toca `kActionsKeys`; las teclas 7, 8 y 9 siguen donde estaban. `NotesSession` ya tiene `apply_person_order`, que la parte 2 no necesita pero puede reutilizar.
