Registro:

| 2026-11-19 | 3 | | Lote 8, `controles`. El mando del copiloto se lee de su tabla (`platform/pad_controls`, en `rally_loop`): `gamepad.cpp` lee los 26 botones y los 6 ejes en crudo y el reparto sale de `pad_for` (`copilot_pad`), así que cambiar el acelerador, el freno o el eje de girar del conductor ya no mueve los diales (incluido el stick de elegir). Recolocar mantenido 0,4 s = 96 pasos (`platform/reset_hold`), un pulso, con anillo; 1, 2, 3, F2, F5, F6, F8, G, U, Y, K, Retroceso, M y O solo con el coche parado (< 2 km/h) o en pausa (un guardián, `KeyBinding::needs_stop` y `KeyGate`); Monitor / 30 fps pasa a F10; Start = pausa, Back = cámara; en el copiloto Este = orientación, L3 e Inicio = cursor por defecto, R3 = cámara; la ayuda también en `<>` (tecla ISO, leída con SDL en `platform/iso_key`). Sin cambios de simulación, huella, reservas, telemetría, `kSimVersion`, formato ni protocolo. | |

Hallazgos:

| 2026-11-19 | controles | El stick de elegir del copiloto salía del eje de girar del conductor (`left_x`): el mismo fallo de P6 que los gatillos. | Constantes del lado del copiloto (stick izquierdo; cruceta izquierda/derecha del contador) en `copilot_dial_input.h`; un test comprueba que ninguna fila del copiloto las usa. Decisión provisional del carril (alternativa descartada: dos filas sin teclas). |
| 2026-11-19 | controles | M (modo a ciegas) y O (recinto lejos del origen) también reconstruyen el mundo y no estaban en la lista del prompt. | Entran en el guardián (16 filas marcadas). Decisión provisional del carril. |
| 2026-11-19 | controles | Con el bit de recolocar alto hasta soltar, un mundo reconstruido con R aún mantenida vería otro flanco (la simulación lo compara con los botones del paso anterior, que valen 0 en un mundo nuevo). | `ResetHold` da un solo pulso en el fotograma que cruza 96 pasos y 0 hasta soltar. |
| 2026-11-19 | controles | Pausa y cámara con el mando actúan un fotograma tarde (`handle_keys` va antes de leer el mando). | Aceptado (16,7 ms a 60 fps). |
| 2026-11-19 | controles | El anillo de recolocar y el de la acción del copiloto comparten capa. | Gana recolocar mientras se cuenta; se oculta al disparar. Decisión provisional del carril. |

Ediciones propuestas:

- `docs/07` §8: `docs/teclas.md` es la tabla. Añadir: «Recolocar se mantiene 0,4 s (anillo). 1, 2, 3, F2, F5, F6, F8, G, U, Y, K, M, O y Retroceso solo con el coche parado (< 2 km/h) o en pausa; si no, el mensaje "Para cambiarlo, para el coche o pausa (P)". Monitor / 30 fps está en F10. Mando del conductor: Start = pausa, Back = cámara. Mando del copiloto: Este = orientación del mapa, L3 = cursor por defecto, R3 = cámara; Inicio también lleva el cursor al valor por defecto. La ayuda se abre con H o con `<>` (la tecla ISO de al lado de la Z; no existe en teclados ANSI).»
- `docs/02` (entrada de plataforma): «El mando se lee crudo (`gamepad.cpp`: todos los botones y ejes) y se reparte por la tabla de teclas en código puro (`platform/pad_controls`, `copilot_pad`). `ResetHold` cuenta recolocar en pasos (96).»
- `docs/08`: «controles: la cámara se parte en dos filas (Tab · Back del conductor, Tab · R3 del copiloto) porque Back ya es la forma de la distancia en el copiloto. `<>` no la tiene raylib 6.0: se lee con `SDL_AddEventWatch` sobre `SDL_SCANCODE_NONUSBACKSLASH`.»

Pide de lo compartido: nada. (`docs/teclas.md` actualizado en esta rama.)
