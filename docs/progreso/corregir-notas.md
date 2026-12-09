# Fragmento `corregir-notas` (lote 10, carril juego)

## Registro

| Tarea | Fecha | Horas | Resultado |
|---|---|---|---|
| lote-10 `corregir-notas`: órdenes «corregir» y «borrar esta» con el ancla exacta (mm), resultado «ya pasada», protocolo 6, estado de las notas con el contenido de cada una, registro `format=4` | 2026-12-08 | | Lista (ver informe; Release 1054/1054, Debug 1027/1027) |

## Hallazgos

| Fecha | Hallazgo | Estado |
|---|---|---|
| 2026-12-08 | `src/platform/dials_draw.cpp:153` enseña «rechazada» para «ya pasada» (`NoteResult::Passed`) hasta que `corregir-tablet` ponga su texto. | Abierto (`corregir-tablet`) |
| 2026-12-08 | `03` no dice si los 5 KB/s por sentido son de media o en cualquier segundo. Con 8 B por nota el estado de 256 notas pesa 2074 B: un pico de 1 s con 3 órdenes y la cola llena da 7,9 KB/s; pasa de 5000 B/s a partir de 134 notas en la cola. La media (17,9 órdenes/min, cola llena) es 2,3 KB/s. Los registros de Lucas no pasan de 21 notas (2,3 KB/s de pico). | Para el consultor |
| 2026-12-08 | `docs/05` l. 66 («borrar última o vaciar cola») y `docs/01` §5.3 «Borrar» no recogen «corregir notas» del 2026-12-04; manda la fila de cambios. | Para el consultor |

## Ediciones propuestas

- `docs/02-arquitectura.md`, línea 44 (registro de notas): «formato 4: las columnas `old_note_id` y `old_note` (la nota que había, con su distancia) van entre `erased` y `origin`, que sigue siendo la última; las órdenes `corregir` y `borrar esta` y el resultado `ya pasada`».
- `docs/02-arquitectura.md`, línea 422 (protocolo): «protocolo 6: órdenes de notas 7 (corregir: ancla en mm, grado, lado) y 8 (borrar esta: ancla en mm), de 14 B; resultado 3 «ya pasada»; el estado de las notas lleva, por nota, ancla (i32 mm), grado y lado (un byte), marcas (u16) y distancia (u8): 26 + 8·n B, 2074 B con 256 notas».

Pide de lo compartido: nada. `corregir-tablet` usa `game::correct_order(s, grade, side)`, `game::erase_this_order(s)` y `NotesState::notes[i]` (con `anchors[i]` igual que antes).
