Fragmento de `notas-2` (lote 8, carril juego). Lo pasa el integrador a `progreso.md`.

## Fila del registro

| 2026-11-17 | 3 · lote 8 `notas-2` | pendiente | Cola, peligros propios y distancia solo en metros (`src/game`, `src/net`, `src/io`; sin plataforma, sin sim). `NoteMark` pasa a 11 valores (los 7 de hoy con su número + baches, piedras, se estrecha y contraperalte); `marks` en u16; ocho peligros (`is_hazard`, «no cortes» incluido) y tres modificadores (se cierra, se abre, larga). Distancia: ninguna o metros de 0 a 990 de 10 en 10 (`valid` rechaza 5, 995, 1000…), 0 = «y»; salen la clase «300+» y la «y» como clase. Cola llena: la orden 257 (curva o peligro) echa la que llegó primero (por llegada, no por ancla), con `erased = 1` y resultado «ok»; `NoteResult::Full` desaparece. `ClearPending` pasa a `ClearAll`: quita todas, también las pasadas por el coche; sin notas da «sin nota». Protocolo 4 → 5 (nota 16 B, estado 26 + 4·n B, máx. 1050 B; la orden sigue en 14 B). Registro de notas `format=2`. Compatibilidad para `diales-2` marcada `// compat lote 8` (`wheel_distance`, `DistanceSource::Wheel`, alias `Link`/`Over300`, `clear_pending_order`). | |  |

## Hallazgos

| Fecha | Dónde | Hallazgo | Consecuencia |
| --- | --- | --- | --- |
| 2026-11-17 | Lote 8, `notas-2`, cola llena | Con la cola llena cada orden que añade una nota desaloja a la primera, y el estado de notas pasa a 1050 B por orden (10 órdenes/s = unos 10 500 B/s, frente a unos 551 B/s sin llenar); el panel suena el tono de anulado por cada orden (`note_panel.cpp:42`, un tono por fotograma con borradas nuevas) | Cifras exactas en el informe. Es de plataforma: lo ve `diales-2` o un arreglo |
| 2026-11-17 | Lote 8, `notas-2`, `diales-2` | `is_hazard(DontCut)` ahora es verdadero: el secundario de plataforma crea un peligro solo en el cursor en vez de marcar la última nota (`copilot_dials.cpp:132-137`), `main_hazard` (`panel_geometry.cpp:150-158`) no dibuja «no cortes» solo ni los 4 peligros nuevos, y la etiqueta «300+» de la rueda (`dials_draw.cpp:28`) manda 300 m | Lo arregla `diales-2`. Hasta entonces se nota en la prueba parcial |
| 2026-11-17 | Lote 8, `notas-2`, compatibilidad | `diales-2` no puede borrar el bloque `// compat lote 8` de `src/game/notes.h` (`wheel_distance`, `DistanceSource::Wheel` y el byte de forma en el cable, alias `Link`/`Over300`, `clear_pending_order`), porque es de `src/game` | Hace falta la línea `- Arreglo notas-2-compat: carril-juego` en `mensajes/lote-8.md` después de fusionar `diales-2` (o que `tablet-copiloto` lo haga si sale después) |
| 2026-11-17 | Lote 8, `notas-2`, interfaz con `bot-copiloto` | `counter_distance` acota a 0..990 pero no redondea a 10: el juego no elige por el copiloto (`01` §5.4) y una distancia que no sea múltiplo de 10 la cola la rechaza | El bot redondea él a múltiplos de 10 |

## Ediciones propuestas

**`docs/02-arquitectura.md`, párrafo «Notas (lote 7)» (línea 44).** Sustituir el párrafo entero por:

> **Notas (lotes 7 y 8).** `game/notes`: modelo de nota, órdenes y cola del host (puro, sin red). Peligros (8: cresta, salto, cuidado, no cortes, baches, piedras, se estrecha, contraperalte) y modificadores (se cierra, se abre, larga) como bits de un u16; distancia ninguna o metros de 0 a 990 de 10 en 10, con 0 = «y». La cola es de 256 y de tamaño fijo: llena, una curva o un peligro echa la nota que llegó primero (por llegada, no por ancla); «vaciar» quita todas, también las pasadas por el coche. `net/notes_wire`: protocolo 5 (orden de 14 B; estado de notas 26 + 4·n B). `io/notes_log`: registro de notas por pasada (`format=2`; CSV UTF-8 con BOM; columnas `step,order,result,note_id,anchor_s,note,distance,distance_source,real_distance_m,car_s,erased`). Las notas no entran en el .rrec, en `state_hash()` ni en la telemetría.

## Pide de lo compartido

- La línea `- Arreglo notas-2-compat: carril-juego` al final de `mensajes/lote-8.md`, tras fusionar `diales-2`.
- Nada más: no he tocado `src/platform` ni `tests/platform`.
