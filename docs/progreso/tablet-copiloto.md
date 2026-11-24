Fragmento de `tablet-copiloto` (lote 8, carril juego). Lo pasa el integrador a `progreso.md`.

## Fila del registro

| 2026-11-24 | 3 · lote 8 `tablet-copiloto` | pendiente | Guardar y sacar la tablet desde el copiloto (`src/game`, `src/net`; sin plataforma, sin sim). `game::tablet_toggle` (pura): cancela si el copiloto tiene activa una acción de la tablet, si no pide `sacar_tablet` (guardada) o `guardar_tablet` (fuera). Protocolo 5 sin subirlo: tipo 7 (orden, 2 B, copiloto → host) y tipo 8 (estado de la tablet, 20 B, host → copiloto, con contador de órdenes y resultado de la última). `net::Host::take_tablet_order` / `publish_tablet`, `net::Copilot::send_tablet_order` / `tablet()`, `LinkStats::tablet_orders_dropped`. Sin cambios en `.rrec`, huella, `kSimVersion` ni telemetría. | |  |

## Hallazgos

| Fecha | Dónde | Hallazgo | Consecuencia |
| --- | --- | --- | --- |
| 2026-11-24 | Lote 8, `tablet-copiloto`, host | Nadie aplica la orden en el host: hay que sacarla (`take_tablet_order`), pasarla por `game::tablet_toggle`, llamar a `ActionDriver::submit(recorder, Copilot, …)` y publicar el estado (`TabletState::observe` + `record` + `Host::publish_tablet`). Todo eso va en `DemoWorld::update_network` (plataforma) | Va a la revisión de `conexiones`: sin eso no hay forma de guardar la tablet (ya pasó con `notas` y `diales` en el lote 7). Cada orden se evalúa después de aplicar la anterior |
| 2026-11-24 | Lote 8, `tablet-copiloto`, `conexiones` | `TabletState::orders` sube durante toda la vida del `Host`: `conexiones` no debe reiniciar el `TabletState` en `start()` ni en cada `build()` (a ciegas la generación no sube y el contador bajaría). Una orden que no pudo ni pedirse (tabla sin la acción, sin máquina) se anota con `record(Request, Reject::UnknownAction)` | Dicho en los encabezados de `net/tablet_wire.h` |
| 2026-11-24 | Lote 8, `tablet-copiloto`, interfaz del copiloto | La ventana del copiloto no cambia con la tablet guardada y nadie se encarga (`01` §8 pide «sin mapa ni diales» y el anillo) | Lo decide la revisión de `conexiones` o un arreglo de plataforma |
| 2026-11-24 | Lote 8, `tablet-copiloto`, modo a ciegas | A ciegas el host no manda el mundo, la generación no sube y la orden se acepta; inicio y fin del estado cuentan desde el `build()` del host | Aceptable: la acción no depende de la superficie |

## Ediciones propuestas

**`docs/02-arquitectura.md`, sección de red (donde están los mensajes del protocolo 5).** Añadir:

> **Tablet (lote 8).** `net/tablet_wire`: dos mensajes más del protocolo 5, por el canal fiable. Tipo 7, copiloto → host, 2 B (tipo y generación): «guardar o sacar la tablet», un conmutador, no un evento de acción. El host decide la acción y el paso con `game::tablet_toggle` (cancela si hay una acción de la tablet activa; si no, saca o guarda según donde esté) y `ActionDriver::submit`, y lo que se graba en el `.rrec` es el `ActionEvent` resultante. Tipo 8, host → copiloto, 20 B: tablet guardada o fuera, acción activa con su fase y sus pasos de inicio y fin (el mismo origen que `CarState::step`), y el contador de órdenes aplicadas con el tipo y el resultado de la última; se manda al cambiar. Una orden de otro mundo, de un par que no es el copiloto aceptado, mal formada o con el buzón lleno (8) se descarta y se cuenta en `LinkStats::tablet_orders_dropped`.

## Pide de lo compartido

- Nada de `docs/05`. Para `conexiones` (plataforma): la parte del host de los hallazgos de arriba (aplicar la orden, publicar el estado, no reiniciar el `TabletState`) y la tecla en el copiloto.
