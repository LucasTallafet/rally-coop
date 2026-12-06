# Tarea `red-casas` (lote 10, carril juego): lo mínimo para jugar desde dos casas

Reglas comunes: `docs/prompts/fase-2/comun.md` (§13 dentro del lote). Contratos: `mensajes/lote-10.md` §2. Autonomía: `mensajes/lote-8.md` §5.

## Por qué

`05`, 2026-11-27: de la fase 5 se adelanta lo mínimo para jugar desde dos casas: conexión por IP sobre Tailscale, búfer de interpolación ajustable y medida de la variación de latencia. Lo demás (cambio de host, menús, resumen) sigue en la fase 5. Presupuesto de `03`: estado del coche a 30 Hz y menos de 5 KB/s por sentido.

## Lo que hay hoy (comprobado en `integracion`, `2c7387c`)

- `Host::start` escucha solo en 127.0.0.1 (`src/net/host.cpp:185`): **desde otra casa no se puede conectar.**
- El copiloto se ata a 127.0.0.1 para que Windows no pregunte por el cortafuegos (`src/net/copilot.cpp:138`): **así no llega a una dirección remota.**
- El retardo de interpolación es una constante, `kInterpolationDelay` = 100 ms (`src/net/protocol.h`).
- La red simulada (`LinkSimulator`, tecla Z) solo afecta a los estados que recibe el copiloto: el RTT de ENet no la ve.
- Las direcciones de ENet son IPv4.
- `dos-ventanas` ya decide los dos papeles en el copiloto por la dirección de bucle local; en el host, con `copilot_connected()`, que no distingue.

## Qué hacer (en `src/net` y `src/game`; la red no lee el reloj, el tiempo le llega como argumento)

1. **Escuchar fuera de 127.0.0.1, solo si se pide:**
   - `Host::start` escucha, por defecto, en 127.0.0.1, como hoy (sin aviso del cortafuegos en una sesión en un PC), y en todas las interfaces solo si se le pide;
   - el copiloto se ata a 127.0.0.1 solo si la dirección del host es de bucle local; si no, a cualquiera.
2. **Copiloto local o remoto:**
   - local = el otro extremo está en 127.0.0.0/8; cualquier otra dirección, también una del propio PC, es remota;
   - es una función pura de la dirección, sin leer nada del sistema;
   - el host lo expone como estado, y lo usa `red-casas-plataforma` para el reparto de mandos de `dos-ventanas`, que solo vale en local.
3. **La medida:**
   - **para la pantalla:** el RTT de ENet y su variación, y la pérdida;
   - **para el búfer, en el copiloto:** la variación de la llegada de los estados, que es lo que sufre la interpolación y lo que sí ve la red simulada. Sale de cada llegada frente a su paso del host (`StateBuffer` ya estima el paso del host); la pérdida, de los pasos de cadencia que faltan;
   - en los dos casos, la media y la variación de los últimos N segundos (de partida, 5 s), expuestas para la pantalla y el registro.
4. **El búfer de interpolación del copiloto, a partir de la medida:**
   - de partida, búfer = clamp(2 × variación + 1 intervalo de envío, 60, 150) ms;
   - cambia poco a poco, para que el coche no dé saltos;
   - un valor fijo del jugador lo sustituye si existe;
   - con el copiloto local y sin red simulada, 100 ms, como hoy;
   - es una función pura, con sus tests, y `StateBuffer` recibe el búfer como valor en lugar de la constante.
5. **Lo que no cambia:** el estado del coche (57 B, 30 Hz), las órdenes de nota por el canal fiable y el protocolo, salvo que algo de lo anterior lo exija (entonces 7, `mensajes/lote-10.md` §2).

## Criterios (`tests/net/` y `tests/game/`; Release y Debug)

1. La clasificación: 127.0.0.1 y 127.1.2.3, locales; 100.101.102.103, 192.168.1.20 y 10.0.0.5, remotas.
2. Por defecto el host escucha en 127.0.0.1; con la opción, en todas las interfaces. Un copiloto se conecta al host por 127.0.0.1 en los dos casos.
3. Con la red simulada (100 ms de latencia, 20 ms de variación y 1 % de pérdida), la variación de llegada medida queda a ±10 % de la teórica de la distribución de `LinkSimulator` (la calculas y la citas), y la pérdida, a 1 ± 0,5 %.
4. El búfer sale dentro de 60–150 ms, sigue a la variación y cambia como mucho a la velocidad que fijes (de partida, 5 ms por segundo; justifícala). Local sin red simulada: 100 ms.
5. El ancho de banda sigue por debajo de 5 KB/s por sentido (medido).
6. Determinismo: con las mismas entradas y los mismos tiempos, la misma medida y el mismo búfer.

## Paradas

- Un test de otro carril falla.
