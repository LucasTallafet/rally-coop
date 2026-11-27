# Tarea `dos-ventanas` (lote 9, carril plataforma): conductor y copiloto en un PC

Reglas comunes: `docs/prompts/fase-2/comun.md` (§13 dentro del lote). Contratos: `mensajes/lote-9.md` §2. Autonomía: `mensajes/lote-8.md` §5. Criterio de gusto: `docs/agentes/criterio-de-lucas.md`.

## Por qué

La fase 3 se cierra con una sesión a dos (`docs/04`), y esa sesión va a ser en el PC de Lucas: el host en una ventana y `--copiloto` en otra. Hoy solo recibe entrada la ventana que tiene el foco. Lucas no pudo probar §2.2–2.5 de la prueba del lote 8 («no puedo tener el foco en 2 ventanas»).

## Qué hacer

1. **El mando, sin foco.** Cada proceso lee su mando aunque su ventana no tenga el foco. SDL lo permite con `SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS`; hay que ponerlo antes de que raylib inicie SDL. Solo en `src/platform`, sin dependencias nuevas.
2. **Un mando para cada papel.** Con dos mandos conectados, el conductor usa uno y el copiloto el otro. De partida:
   - el conductor, el primero que se conectó;
   - el copiloto, el segundo;
   - con `--mando <n>` se elige a mano.
   
   Con un solo mando, lo usa el conductor, y el copiloto va con teclado y ratón en la ventana con el foco. Cada ventana enseña en su overlay qué mando usa, con su nombre y su tipo, como hoy.
3. **El teclado y el ratón siguen siendo de la ventana con el foco,** como pide el sistema. Con el foco en el copiloto, el teclado no mueve el coche.
4. **La vibración** va al mando de cada papel: la del conductor, a su mando.
5. **Que el mando de un papel no actúe nunca en la otra ventana.** Hoy, con las dos ventanas abiertas, Back y R3 solo actúan en la que tiene el foco; con esta tarea, actúan siempre en su papel.
6. **El modo de un solo papel no cambia:** con una sola ventana, el mando funciona con y sin foco igual que hoy.

## Criterios (tests en `tests/platform/`, sin ventana ni mando; Release y Debug)

1. Con dos mandos simulados, la asignación es la descrita, y `--mando <n>` la cambia.
2. La lectura del mando de cada papel no depende de si su ventana tiene el foco: test sobre la función que decide de quién es cada evento.
3. Con un solo mando, el copiloto no lo lee.
4. `count_key_conflicts` da 0, y `docs/teclas.md` coincide con la tabla.

Para la prueba de Lucas, deja dicho en el informe qué hacer: dos ventanas en un PC con dos mandos; él conduce con un mando mientras el foco está en el copiloto, y el otro canta con el segundo mando.

## Paradas

- El aviso de SDL no llega a tiempo sin tocar raylib.
- Un test de otro carril falla.

Lo demás, decisiones tuyas con su línea en el informe.
