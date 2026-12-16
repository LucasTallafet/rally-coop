# Fragmento: notas-tablet (lote 11, carril plataforma)

## Fila del registro

| 2026-12-16 | 3 | | Lote 11, `notas-tablet` (N1 y N2): el texto del botón de borrar decía «vaciando...» desde la primera pulsación, así que una pulsación corta lo enseñaba y borraba una sola nota, y quien mantenía lo leía antes de que se hubiera vaciado (patrón del registro `112916`). Ahora el botón dice «borrar» mientras se llena y «vaciado» solo cuando la orden de vaciar ya salió (`EraseButton::cleared()`, `DialsView::erase_cleared`, `erase_button_label`). Los tests de N2 (el panel no enseña una nota viva con el ancla por detrás, y la nota 5 sale en el primer hueco) ya pasaban antes del cambio: quedan como protección con la secuencia real de `113201` (20 filas, en el propio test). Tests de N1 del mando crudo (`PadReading` → `PadTracker` → `copilot_pad` → `PadDialMapper` → `CopilotDials`) con `dt` variable, y del registro (`vaciar,ok` una vez, ningún `borrar` antes). Protocolo 6, `format=4`, teclas, huella, hashes y `kSimVersion` sin cambios | |

## Hallazgos

| Fecha | Qué | Resultado | Decisión |
| --- | --- | --- | --- |
| 2026-12-16 | N2 con el registro `113201`: los tests pasan antes y después | No reproducen el síntoma: `NoteQueue::view` ya descarta las notas con `s < car_s` | Protección |
| 2026-12-16 | Candidata a la «fila» de N2: la línea «última» de la tablet (`dials_draw.cpp:~160`) | Tras el borrar de 21975, el modificador de 22979 va a la última nota (la 3, ancla 995, coche en 1186): con el registro antiguo la tablet enseñaba «última: 2 izquierda se abre larga» sobre una nota pasada. Con `notas-juego` sale «ya pasada». Mirado por lectura del código con la secuencia; no se ha probado con la tablet | Preguntar a Lucas en la prueba qué fila era |
| 2026-12-16 | `copilot_app.cpp:343` pega el peligro a la última nota sin mirar si está pasada (hallazgo de `notas-juego`) | No se toca: fuera de la revisión de esta tarea | Para el consultor |
| 2026-12-16 | Borrado a mano de una nota pasada: no suena ni se tacha (`note_panel.cpp:35-53`), y `01` §5.3 dice «no desaparece en silencio» | Fuera de esta tarea | Pregunta para Lucas: ¿debe sonar? Sí: separar expulsión por cola llena de borrado a mano en `note_panel`; no: aclarar `01` §5.3 |
| 2026-12-16 | Rebote del bit del botón (cada caída da un `EraseLast` y reinicia la cuenta) | No se puede comprobar sin el mando; no se añade filtro | Solo nombrado |

## Ediciones propuestas

Ninguna en `docs/02`, `07` ni `08`. `docs/teclas.md` no cambia (sin teclas nuevas).

Utilidad nueva: `erase_button_label` (el texto del botón estaba escrito a mano en `dials_draw.cpp`); la usan el dibujo y el test de medidas.

Pide de lo compartido: nada.
