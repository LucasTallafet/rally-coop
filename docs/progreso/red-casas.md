# Fragmento `red-casas` (lote 10, carril juego)

## Registro

| Tarea | Fecha | Horas | Resultado |
|---|---|---|---|
| lote-10 `red-casas`: el host escucha en todas las interfaces solo si se pide, el copiloto se ata por la dirección del host y resuelve nombres, copiloto local o remoto, medida de la llegada de los estados (σ, retraso, pérdida) y búfer de interpolación automático de 60 a 150 ms con limitador de 5 ms/s, MTU de ENet a 1200 B, contadores de ancho de banda | 2026-12-09 | | Lista (ver informe) |

## Hallazgos

| Fecha | Hallazgo | Estado |
|---|---|---|
| 2026-12-09 | El prompt pedía 2σ + 1 intervalo; la revisión lo cambió a 4σ + 1 intervalo porque la referencia del reloj del búfer es el paquete más rápido. Con la red simulada de ±20 ms (σ = 11,55 ms) 2σ daba 60 ms (≈ 15 % de fotogramas extrapolando); 4σ da 83 ms. Medido con el copiloto simulado a 60 fps: 100/20/1 % extrapola el 0,1 % de los fotogramas desde los 10 s y 100/30/5 % el 0,6 %. | Cerrado |
| 2026-12-09 | Con el escenario típico de notas (21 órdenes en 10 s) el host manda 3,28 KB/s con IPv4/UDP (34,5 datagramas/s). Por Tailscale (+60 B por datagrama, cifra calculada) serían 5,35 KB/s en el cable, por encima de los 5 KB/s de `03` (que cuentan IPv4/UDP, no WireGuard). | Para el consultor: decidir si el presupuesto de `03` cuenta el túnel |
| 2026-12-09 | La pérdida de ENet no sirve (cuenta solo reenvíos fiables); la pérdida que se muestra es la de los pasos de cadencia que faltan en el copiloto. Un fotograma largo del host cuenta como pérdida. | Documentado |
| 2026-12-09 | El host no conoce la pérdida ni el búfer del copiloto (no viajan; haría falta el protocolo 7). F3 del host: RTT, su variación y «copiloto local/remoto». | Para `red-casas-plataforma` (y Lucas, si quiere más) |
| 2026-12-09 | Abrir el modo `open` (0.0.0.0) en un test saca el aviso del cortafuegos para cada `rally_tests_net.exe`: ese camino se prueba como función pura y queda para la prueba de Lucas con `--abierto`. | Documentado |

## Ediciones propuestas

- `docs/02-arquitectura.md`, §7, párrafo «Implementación (`src/net`, lote 3)»: sustituir «El copiloto interpola por número de paso con 100 ms de retardo» por «El copiloto interpola por número de paso con un retardo de 60 a 150 ms (100 ms si el host es local y no hay red simulada; `net/buffer_policy`: 4σ + 33,3 ms, con σ la desviación típica de la llegada de los estados en 5 s, y un limitador de 5 ms por segundo en todo cambio; un valor fijo del jugador lo sustituye)» y añadir al final del párrafo: «Lote 10 (`red-casas`): `Host::start(puerto, error, abierto)` escucha en 127.0.0.1 o, con `abierto`, en todas las interfaces; `Copilot::connect` acepta una IPv4, `localhost` o un nombre (resuelto una sola vez) y se ata a 127.0.0.1 solo si el host es de bucle local (`net/address`: 127.0.0.0/8; cualquier otra dirección, también una del propio PC, es remota). `Host::copilot_local()` lo dice. MTU de ENet de 1200 B (Tailscale lleva 1280). `StateBuffer::quality` mide sobre el mismo anillo (256 estados) la σ, el retraso medio sobre el paquete más rápido (no es latencia: sin reloj compartido no se mide la de ida) y la pérdida de los últimos 5 s. El RTT y su variación son los de ENet tal cual (la variación es una desviación media suavizada, no σ). Protocolo sin cambios (6).»
- `docs/02-arquitectura.md`, §7, tras el estado de las notas: «Medido por 127.0.0.1 con 30 Hz y 21 órdenes de notas en 10 s: host → copiloto 3,3 KB/s y copiloto → host 0,2 KB/s con IPv4/UDP (los contadores de ENet más 28 B por datagrama).»

Pide de lo compartido: nada (para `red-casas-plataforma`, el informe lista la interfaz).
