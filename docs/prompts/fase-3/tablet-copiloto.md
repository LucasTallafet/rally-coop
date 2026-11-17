# Tarea `tablet-copiloto` (lote 8, carril juego): guardar y sacar la tablet desde el copiloto

Reglas comunes: `docs/prompts/fase-2/comun.md`; su §13 vale dentro del lote. Contratos: `mensajes/lote-8.md` §2. Autonomía: `mensajes/lote-8.md` §5. Criterio de gusto: `docs/agentes/criterio-de-lucas.md`.

Sale con `notas-2` fusionada: el protocolo 5 ya existe y tu mensaje va en él, sin subirlo otra vez. La tecla en la ventana del copiloto (Norte en el mando y T en el teclado) la pone después `conexiones`, en plataforma.

## Por qué

Revisión de controles del 2026-11-16, §4.2. Hoy la acción de guardar y sacar la tablet vive en el host, y solo se dispara con las teclas de depuración 7, 8 y 9 del conductor. El copiloto no puede guardarla. `docs/01` §2 y §8: es una acción del copiloto, con su duración, confirmada por el host con su paso de inicio y de fin.

## Qué hacer

1. **Una orden por red, del copiloto al host,** por el canal fiable: «guardar o sacar la tablet». Otra pulsación durante la acción la cancela. Va en el protocolo 5, en un mensaje nuevo o dentro del de órdenes; lo decide el plan.
2. **El host la aplica a la máquina de acciones** (`src/game/actions.*`) por el mismo camino que las teclas 7, 8 y 9 de hoy, y el resultado vuelve al copiloto en lo que ya le llega: el paso de inicio y el de fin.
3. **`net::Copilot`** gana la función para mandarla. La usará `conexiones`.
4. **Las teclas 7, 8 y 9 del conductor** se quedan hasta que `conexiones` ponga las del copiloto. Las quita esa tarea, no esta.

## Contratos

- No se toca `src/sim` ni `src/platform`.
- La acción ya existe y está grabada (`.rrec`, eventos de acción). Lo que cambia es de dónde viene, no lo que hace: la línea de tiempo y su hash dan lo mismo con la orden del copiloto que con la tecla del conductor.

## Criterios (tests en `tests/net/` y `tests/game/`, Release y Debug)

1. La orden del copiloto llega al host y la máquina de acciones la aplica en el mismo paso en que la aplicaría la tecla del conductor.
2. Otra orden durante la acción la cancela.
3. Una orden de un copiloto que no es el aceptado, o de otro mundo, se descarta y se cuenta, como las de notas.
4. El hash de la línea de tiempo de la máquina sale igual con la orden por red que con el evento local, con las mismas entradas.

## Paradas

- La máquina de acciones no acepta la orden sin tocar `src/sim`.
- Un test de otro carril falla.

Lo demás, decisiones tuyas con su línea en el informe.
