# Fragmento `corregir-tablet` (lote 10, carril plataforma)

## Registro

| Tarea | Fecha | Horas | Resultado |
|---|---|---|---|
| lote-10 `corregir-tablet`: el cursor de la tablet corrige la nota sobre la que está (ancla exacta), «borrar esta», botón de borrar al doble, texto de la nota del cursor en la columna de los diales, el panel no pita al corregir | 2026-12-09 | | Lista (ver informe; Release 1064/1064, Debug 1037/1037) |

## Hallazgos

| Fecha | Hallazgo | Estado |
|---|---|---|
| 2026-12-09 | Con el cursor sobre una curva con nota (siempre puesto a mano), un peligro entra como nota aparte en ese cambio y pasa a ser «la nota del cursor»; si luego se canta, se corrige el peligro y se convierte en curva, en lugar de corregir la curva. `docs/01` §5.3 dice que el peligro «se añade a la nota del cambio de dirección», y el contrato no tiene la orden «marca a la nota X». | Para el consultor (junto al hallazgo de `docs/progreso.md:260`) |
| 2026-12-09 | Tras cantar «curva», el estado tarda unos 33 ms más la ida y vuelta en llegar. Si en ese tiempo se vuelve con ↓ a ese cambio, la tablet lo ve sin nota y cantar añade una segunda. Hoy pasa igual. | Documentado, sin cambio |
| 2026-12-09 | El panel del conductor ya no pita al corregir la nota del hueco izquierdo (el prompt manda sobre la revisión de `corregir-notas`, cambio 4). | Cerrado |
| 2026-12-09 | `NoteResult::NoNote` sale también con un modificador, una distancia o «borrar/vaciar» con la cola vacía; el texto «sin nota previa» era falso tras «corregir» o «borrar esta». Decisión de gusto del carril: «sin esa nota». | Cerrado |

## Ediciones propuestas

- `docs/02-arquitectura.md`, sección de la tablet / diales del copiloto: «El cursor de la tablet recorre también las curvas con nota. "La nota del cursor" es la última llegada con el ancla en [s_start − 20 m, s_end] del cambio del cursor y no pasada (`ancla >= s` del coche) (`cursor_note_index`). Cantar con el cursor sobre ella manda "corregir" con `notes.anchors[i]` tal como llega; la pulsación corta de borrar manda "borrar esta" con ese ancla; sin nota del cursor, "curva" y "borrar la última". Tras corregir el cursor vuelve al valor por defecto (`use_default`, no `note_sent`). Su texto va en la columna de los diales; el mapa solo cambia la forma del cursor (anillo doble).»

Pide de lo compartido: nada.
