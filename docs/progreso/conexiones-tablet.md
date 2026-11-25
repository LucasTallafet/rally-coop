Fragmento de `conexiones-tablet` (lote 8, carril plataforma; parte 2 de `conexiones`). Lo pasa el integrador a `progreso.md`.

## Fila del registro

| 2026-11-25 | 3 · lote 8 `conexiones-tablet` | pendiente | La tablet del copiloto en la plataforma. Host: `platform/tablet_host` aplica cada orden de `net::Copilot` con `game::tablet_toggle` (evaluada tras la anterior) y `ActionDriver::submit(recorder, Copilot, …)`, la anota en `TabletState` y publica el estado; se llama desde `DemoWorld::update_network` tras `notes_.pump`. Copiloto: tecla T o Norte (`CopilotAction::TabletToggle`, delante de `DialLeft`); con la tablet guardada o en movimiento no hay mapa, perfil, cinta ni diales (diales, cursor y puntero bloqueados) y sale el anillo de la acción (`platform/tablet_ring`); una orden rechazada por el host se dice en el copiloto. Se quitan las teclas 7, 8 y 9 y `demo_actions_keys`. Sin cambios en `src/sim`, `src/game`, `src/net`, `src/io`: huella, reservas, telemetría, `kSimVersion` 7, protocolo 5, `.rrec` 8 y `format=2` iguales. | |  |

## Hallazgos

| Fecha | Dónde | Hallazgo | Consecuencia |
| --- | --- | --- | --- |
| 2026-11-25 | Lote 8, `conexiones-tablet`, anillo del copiloto | A ciegas el host no manda el mundo ni estados: el paso estimado del búfer sale de un mundo anterior y `start`/`end` cuentan desde el build del mundo ciego, así que el anillo no es fiable | Limitación conocida; el anillo queda acotado a [0, 1] y no lleva la superficie. Alternativa descartada: quitar el arco si el retardo pasa de 0,5 s |
| 2026-11-25 | Lote 8, `conexiones-tablet`, pausa | Con el host en pausa no llegan estados y `host_step` del búfer sigue con el reloj | El paso del anillo se acota a 24 pasos (0,1 s) por delante del estado más nuevo (`tablet_ring_step`) |
| 2026-11-25 | Lote 8, `conexiones-tablet`, ayuda abierta en el copiloto | La ayuda ocupa la capa Tablet, donde sale el anillo | El anillo no se dibuja con la ayuda abierta (decisión del carril) |
| 2026-11-25 | Lote 8, `conexiones-tablet`, sin host | Con el puerto ocupado ya no hay forma de guardar la tablet (sin teclas 7, 8 y 9) | Aceptable: sin host no hay copiloto |
| 2026-11-25 | Lote 8, carril juego | `src/game/actions.h:201` y `tests/game/test_tablet_toggle.cpp:2,162` aún dicen que la lógica «hoy tienen las teclas 7, 8 y 9» | Comentarios del carril juego; no se tocan aquí |
| 2026-11-25 | Lote 8, `conexiones-tablet`, bloqueo con la tablet guardada | El test mide la decisión (`tablet_hidden`: guardada o en movimiento) pero no que `copilot_app.cpp` la aplique a los diales, al cursor y al puntero: eso (código con raylib) solo se prueba a mano | Va en la lista de prueba de Lucas |


## Ediciones propuestas

**`docs/02-arquitectura.md`, sección de la tablet / red (junto a lo del protocolo 5).** Añadir:

> **La tablet en el host (lote 8, `conexiones-tablet`).** `platform/tablet_host` (en `rally_loop`, sin raylib): por cada `take_tablet_order()` aplica `game::tablet_toggle` sobre el estado de la máquina después de aplicar la orden anterior y, si es válida, `ActionDriver::submit(recorder, Copilot, …)`; anota el resultado en `TabletState::record` (una orden que no puede pedirse, como `Request` con `UnknownAction`), observa la máquina y publica el estado. Se llama desde `DemoWorld::update_network`, después de `notes_.pump`; el `TabletState` es un miembro de `DemoWorld` que no se reinicia con el mundo. En la ventana del copiloto, con la tablet guardada o en movimiento no hay mapa, perfil, cinta ni diales: solo el anillo de la acción, con el paso estimado del host acotado a 24 pasos por delante del último estado.

**`docs/07-entorno-y-portabilidad.md`, §8 (línea 212).** Sustituir «Las teclas 7, 8 y 9 hacen de copiloto (guardar la tablet, sacarla, cancelar la acción) hasta que haya tablet (fase 3); el anillo de progreso sale centrado, algo por debajo del centro, también con la ayuda abierta, encima de ella.» por:

> En la ventana del copiloto, T (o el botón Norte del mando) guarda la tablet o la saca, y otra pulsación durante la acción la cancela; el anillo de progreso del conductor sale centrado, algo por debajo del centro, también con la ayuda abierta, encima de ella; el del copiloto sale en el sitio de la tablet, que mientras está guardada no dibuja mapa ni diales.

**`docs/08-bitacora-de-desarrollo.md`.** Añadir: «Lote 8, `conexiones-tablet`: las teclas de depuración 7, 8 y 9 (2.9) se retiran: la tablet se guarda y se saca desde la ventana del copiloto. El anillo del copiloto usa `ring_state` con los pasos que manda el host; con el host en pausa se acota a 0,1 s del último estado y a ciegas no es fiable.»

## Pide de lo compartido

- Nada de `docs/05`. Avisar al carril juego de los dos comentarios que nombran 7, 8 y 9 (`src/game/actions.h`, `tests/game/test_tablet_toggle.cpp`).
