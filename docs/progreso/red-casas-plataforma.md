# Fragmento `red-casas-plataforma` (lote 10, carril plataforma)

## Registro

| Tarea | Fecha | Horas | Resultado |
|---|---|---|---|
| lote-10 `red-casas-plataforma`: `--abierto`, `--copiloto` con nombre, `bufer_red_ms` en `ajustes.txt` (el copiloto lo lee), F3 con las cifras de la red, aviso de red en la ventana del copiloto, papeles de los mandos por «local», anillo de la tablet con el búfer en uso | 2026-12-10 | | Lista (ver informe) |

## Hallazgos

| Fecha | Hallazgo | Estado |
|---|---|---|
| 2026-12-10 | Al encender o apagar la red simulada (Z) en marcha, la referencia del reloj del búfer (`src/net/state_buffer.cpp`, mínimo de 2 s) salta: medido a 20 m/s, hasta 1,4 m con la «media» y 3,4 m con la «mala» en los 5 s siguientes (`tests/platform/test_network_smoothness.cpp`). Es de `red-casas`, no del búfer en uso. | Para el director |
| 2026-12-10 | Incluso con el copiloto local y sin red simulada, la referencia del reloj cambia al salir de la ventana el paquete más rápido y el objetivo salta hasta 3,5 pasos (29 cm a 20 m/s) en el 0,1 % de los fotogramas; con 100 ± 20 ms y 1 % llega a 3,0 pasos en el 1,5 % de los fotogramas con salto de más de 1 cm. Es la cuantización al fotograma (240·Δt = 4 pasos a 59,94 fps). | Informado; arreglo posible en `red-casas` |
| 2026-12-10 | Con mucho jitter (250 ± 80 ms) y sin pérdida real, `LinkQuality::loss` sale distinta de 0: los estados que llegan tarde caen fuera de la ventana de 5 s y cuentan como perdidos. | Para `red-casas` |
| 2026-12-10 | `LinkNotice`: dos pausas de 0,3 s separadas 3 s hacen que σ pase de 30 ms unos 8 s y el aviso salga unos 5 s (medido). Una sola pausa no lo activa. | Informado |

## Ediciones propuestas

- `docs/07-entorno-y-portabilidad.md`, fila de opciones, tras `--copiloto`: sustituir el principio de la fila por «`--copiloto [dirección[:puerto]] [--ventana <ancho>x<alto>]`», con la dirección «una IPv4 (`100.101.102.103`) o un nombre (`pc-lucas`, `pc-lucas.tail1234.ts.net`) y el puerto opcional tras `:`»; texto nuevo: «Si no conecta en 5 s sale una pista (con el host en este PC, «¿está abierto el juego que conduce?»; con otro, la dirección, el puerto, el cortafuegos y `--abierto`).»
- `docs/07-entorno-y-portabilidad.md`, línea 234, «No escribe `ajustes.txt`.»: «Lee `ajustes.txt` al arrancar (solo `bufer_red_ms`, de 60 a 150 o `auto`) y no lo escribe; el host reescribe el archivo con lo que cargó, así que `bufer_red_ms` se cambia con el juego cerrado.»
- `docs/07-entorno-y-portabilidad.md`, línea 234, «las 2 líneas de red de F3 solo salen con un copiloto conectado»: «las líneas de red de F3 del juego (copiloto local o remoto, RTT y su variación) solo salen con un copiloto conectado, salvo «red: escucha en todas las interfaces, puerto N» con `--abierto`. En el copiloto, F3 enseña el RTT y su variación (desviación media suavizada de ENet), σ y el retraso medio de la llegada (sobre el paquete más rápido: no es latencia), la pérdida en 5 s y el búfer en uso, su objetivo y su modo; con la red simulada (Z) el RTT sigue en 1 ms porque solo se retienen los estados.»
- `docs/07-entorno-y-portabilidad.md`, fila nueva de opciones: «`--abierto` | El juego que conduce escucha en todas las interfaces, no solo en 127.0.0.1 (jugar desde otra casa, p. ej. con Tailscale). Enseña «red: puerto 29470, escuchando en todas las interfaces» al arrancar y, en F3, «red: escucha en todas las interfaces, puerto 29470» aunque no haya copiloto. No vale con `--copiloto`. Windows pregunta por el cortafuegos la primera vez (aceptar en red privada). Probar `--abierto` en el mismo PC con la IP de Tailscale propia cuenta como remoto en los dos lados: cada ventana lee su mando solo con el foco.»
- `docs/07-entorno-y-portabilidad.md`, `ajustes.txt`: «`bufer_red_ms = auto` (por defecto) o un número de 60 a 150 (ms): el búfer de interpolación del coche en la ventana del copiloto. Fuera de rango se acota al límite y avisa.»
- `docs/07-entorno-y-portabilidad.md`, sección nueva «Jugar a distancia con Tailscale» (la guía de abajo).

### Guía para `docs/07`: jugar a distancia con Tailscale

1. En los dos PC: instalar Tailscale (tailscale.com/download) y entrar con la misma cuenta.
2. En el PC que conduce (el host): `tailscale ip -4` (da una dirección `100.x.y.z`) y `rally.exe --abierto`. Arrancan el juego y, en pantalla, «red: puerto 29470, escuchando en todas las interfaces».
3. Cortafuegos de Windows: la primera vez pregunta; aceptar en red privada. Si no pregunta o bloquea, PowerShell como administrador: `New-NetFirewallRule -DisplayName "Rally Coop" -Direction Inbound -Protocol UDP -LocalPort 29470 -RemoteAddress 100.64.0.0/10 -Action Allow` (solo desde Tailscale).
   - Si alguien pulsó «Cancelar» o denegó en la ventana del cortafuegos, Windows creó una regla de **bloqueo** para `rally.exe`, y el bloqueo manda sobre la regla de entrada UDP 29470. Se ve y se quita en «Windows Defender Firewall con seguridad avanzada» > «Reglas de entrada» (busca `rally.exe`).
   - Cada ruta de `rally.exe` (cada copia de trabajo) pregunta otra vez.
4. En el otro PC: `rally.exe --copiloto <dirección o nombre>`, por ejemplo `rally.exe --copiloto 100.101.102.103` o `rally.exe --copiloto pc-lucas`. Con un nombre que no existe, la ventana puede quedarse unos segundos sin responder antes de decir «no se puede conectar»; si no conecta en 5 s sale la pista de qué comprobar.
5. Qué mirar en F3 (las dos ventanas): RTT y su variación; en el copiloto, σ de la llegada (la variación que sufre la imagen), pérdida en 5 s y el búfer en uso. Si σ pasa de 30 ms o la pérdida del 2 % seis segundos seguidos, el copiloto enseña «red inestable» en su indicador.
6. `bufer_red_ms` (en `ajustes.txt` junto al `.exe` del copiloto, `auto` o de 60 a 150): se cambia con los dos juegos cerrados.
7. Para cambiar los papeles entre pasadas, se cierran los dos juegos y se abren al revés (el cambio de host en marcha es de la fase 5).

## Pide de lo compartido

Nada. (`src/net` y `tests/net` sin tocar. El arreglo de la referencia del reloj al encender o apagar Z, y el de la pérdida falsa con mucho jitter, serían de `red-casas`.)
