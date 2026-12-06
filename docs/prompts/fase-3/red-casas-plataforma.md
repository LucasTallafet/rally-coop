# Tarea `red-casas-plataforma` (lote 10, carril plataforma): abrir el host, conectar por dirección o nombre, el búfer y la latencia en pantalla

Reglas comunes: `docs/prompts/fase-2/comun.md` (§13 dentro del lote). Contratos: `mensajes/lote-10.md` §2. Autonomía: `mensajes/lote-8.md` §5.

Sale con `red-casas` fusionada.

## Lo que hay hoy (comprobado en `integracion`, `2c7387c`)

- `rally.exe --copiloto [dirección[:puerto]]` ya existe (`src/platform/copilot_args.h`), pero solo con una IP de cuatro números, sin nombres. **No hace falta `--conectar`.**
- El host del juego que conduce escucha solo en 127.0.0.1.

## Qué hacer

1. **El host, abierto solo si se pide:** `rally.exe --abierto`.
   - Escucha en todas las interfaces (`red-casas`) y enseña al arrancar el puerto y «escuchando en todas las interfaces».
   - Sin `--abierto`, como hoy: solo 127.0.0.1.
   - La dirección que se le dicta al otro la da Tailscale (`tailscale ip -4`, en la guía).
2. **`--copiloto` admite también un nombre** (por ejemplo, el nombre de Tailscale del PC del host) con su puerto opcional.
   - Si la conexión falla, un mensaje dice qué comprobar: la dirección, el puerto, el cortafuegos y que el host esté abierto con `--abierto`.
3. **El búfer de `red-casas`, en la interpolación del coche remoto:**
   - `ajustes.txt`: `bufer_red_ms = auto` (por defecto) o un número de 60 a 150;
   - con el copiloto en el mismo PC y sin red simulada, `auto` da los 100 ms de hoy.
4. **La latencia en pantalla:**
   - F3, en las dos ventanas: la media, la variación, la pérdida y el búfer en uso;
   - si la variación pasa de 30 ms o la pérdida del 2 %, un aviso pequeño en la tablet del copiloto, nunca en el panel del conductor.
5. **El reparto de mandos de `dos-ventanas`, solo con el copiloto local,** usando el estado de `red-casas`. Con el copiloto remoto, cada PC lee su mando como hoy con un papel.
6. **La guía, en el fragmento, para `docs/07`.** Corta y con los comandos exactos:
   - instalar Tailscale en los dos PC y entrar con la misma cuenta;
   - en el PC que conduce (el host): `tailscale ip -4` y `rally.exe --abierto`;
   - el cortafuegos de Windows, si pregunta o bloquea: permitir `rally.exe`, o una regla de entrada UDP 29470 solo desde Tailscale (PowerShell como administrador: `New-NetFirewallRule -DisplayName "Rally Coop" -Direction Inbound -Protocol UDP -LocalPort 29470 -RemoteAddress 100.64.0.0/10 -Action Allow`);
   - en el otro PC: `rally.exe --copiloto <dirección o nombre>`;
   - qué mirar en F3;
   - para cambiar los papeles entre pasadas, se cierran los dos y se abren al revés (el cambio de host en marcha es de la fase 5).

## Criterios (`tests/platform/`, sin ventana; Release y Debug)

1. `--copiloto` acepta `100.101.102.103`, `100.101.102.103:7777`, `pc-lucas` y `pc-lucas.tail1234.ts.net:7777`; rechaza lo mal formado con su mensaje.
2. `--abierto` se lee; sin él, el host escucha en 127.0.0.1.
3. `ajustes.txt` lee y escribe `bufer_red_ms` (`auto` y números), y fuera de rango lo ajusta al límite y avisa.
4. Con la red simulada (Z, 100 ms y 20 ms), la interpolación usa el búfer de `red-casas`, y la posición dibujada del coche remoto no salta: la diferencia entre fotogramas consecutivos queda acotada (la cota la fijas tú y la justificas).
5. Con el copiloto local, el reparto de mandos es el de `dos-ventanas`; con uno remoto simulado, no.
6. `count_key_conflicts` da 0, y `docs/teclas.md` coincide con la tabla.

Para la prueba de Lucas, deja dicho en el informe qué probar: la red simulada con Z (100 ms y 20 ms) y si el coche del copiloto se ve suave; y la guía de Tailscale leída. La prueba real entre casas queda para cuando juguéis a distancia.

## Paradas

- Un test de otro carril falla.
