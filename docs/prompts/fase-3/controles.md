# Tarea `controles` (lote 8, carril plataforma): mando desde la tabla, recolocar mantenido, ajustes solo parado y botones nuevos

Reglas comunes: `docs/prompts/fase-2/comun.md`; su §13 vale dentro del lote. Contratos: `mensajes/lote-8.md` §2. Autonomía: `mensajes/lote-8.md` §5. Criterio de gusto: `docs/agentes/criterio-de-lucas.md`.

Viene de la revisión de controles del consultor del 2026-11-16 (`claude/mapeo-controles.md` del proyecto). El arreglo `dial-teclas` del lote 7 ya hizo los contextos del copiloto (P1), la horquilla en el 7 (P2), el cursor quieto con un dial abierto (P5) y la flecha retenida (P9). Esta tarea hace lo demás de su §4.1. **No toca la simulación:** no cambia la huella, ni la telemetría, ni el formato de grabación. Recolocar sigue llegando a la simulación como el mismo bit; el tiempo mantenido se cuenta en la plataforma.

## Qué hacer

1. **El mando del copiloto, leído de su tabla (P6).** Hoy `gamepad.cpp` lee a mano la cruceta, los hombros, Oeste y Back, y los gatillos de los diales salen del acelerador y del freno del conductor (`pad.throttle`, `pad.brake`). Con la reasignación de la fase 5, cambiar el acelerador del conductor movería el dial secundario.
   - `PadControl` gana `Start`, `FaceEast`, `LeftStickPress` y `RightStickPress`.
   - El mando del copiloto se lee de su tabla con `pad_for`, como el del conductor.
   - `count_key_conflicts` cuenta también los controles del mando repetidos en contextos que se cruzan; las parejas de una misma fila no cuentan.
2. **Recolocar mantenido 0,4 s (P4),** con R y con Norte, y un anillo de progreso. Soltar antes no hace nada. `kResetHoldS = 0.4`, en la plataforma.
3. **Ajustes que reconstruyen el mundo o empiezan otra grabación, solo con el coche parado (< 2 km/h) o en pausa (P3).** Son 1, 2, 3, F2, F5, F6, F8, G, U, Y, K y Retroceso.
   - Con el coche en marcha no hacen nada y sale el mensaje «Para cambiarlo, para el coche o pausa (P)».
   - Los que no reconstruyen siguen como están: 4/5, F7, F9, F4, H y los de depuración.
   - Un solo guardián común para todos, no una comprobación por tecla.
   - Monitor / 30 fps pasa de F a **F10**: hay que añadir F10 a `RALLY_KEYS`, con el valor 299.
4. **Botones nuevos (P7, P8, P10).**
   - Conductor: Start = pausa; Back = cámara (la misma acción que Tab).
   - Copiloto: Este = orientación del mapa; L3 e Inicio = cursor al de por defecto (el siguiente cambio de dirección sin nota por delante del coche); R3 = cámara.
   - En `teclas.md`, los textos de G y U dicen en qué modo vale cada una.
   - El texto de «Bajar marcha» lo cambia `marcha-atras` con su umbral, no esta tarea.
5. **La ayuda del copiloto, en la tecla `<>` y en la H** (`05`, 2026-11-17). `<>` es la tecla ISO de al lado de la Z; los teclados ANSI no la tienen, y por eso la H se queda. **Lo primero:** comprobar si raylib 6.0 tiene una constante para esa tecla (`SDL_SCANCODE_NONUSBACKSLASH`). Si no la tiene, se lee el scancode de SDL dentro de `src/platform`, y el plan dice cómo. Con un dial abierto, ninguna de las dos hace nada (como hoy la H).

## Criterios (tests en `tests/platform/`, sin ventana ni mando; Release y Debug)

1. `count_key_conflicts` da 0 con la tabla nueva. Un test con dos filas de la misma ventana y el mismo `PadControl` da un choque.
2. Ninguna fila del copiloto usa un control del mando que `gamepad.cpp` no lea (test sobre la tabla y la lista de controles leídos).
3. Los gatillos de los diales del copiloto no se mueven al cambiar las asignaciones del conductor.
4. Recolocar: mantenido 0,39 s no da el bit; 0,40 s lo da una sola vez; soltar y volver a pulsar empieza de cero.
5. Ajustes: a 10 km/h, la tecla 1 no cambia el ABS ni reconstruye; parado o en pausa, sí.
6. `<>` y H abren la ayuda sin dial abierto; con un dial abierto, no.
7. `docs/teclas.md` coincide con la tabla generada.

## Paradas

- Para leer `<>` habría que salirse de `src/platform` o añadir una dependencia.
- Recolocar mantenido obliga a tocar el `SaveState` o la simulación.
- Un test de otro carril falla.

Lo demás, decisiones tuyas con su línea en el informe. Para la prueba de Lucas (10 min, una pasada de cada papel con mando), deja dicho en el informe qué probar:
- pulsar 1, 2, 3, F y R a propósito en marcha: no deben hacer nada, salvo R mantenida;
- pausar y cambiar de cámara con el mando;
- la ayuda con `<>`.
