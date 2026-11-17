# Tarea `conexiones` (lote 8, carril plataforma): el bot en el host y la tablet en el copiloto

Reglas comunes: `docs/prompts/fase-2/comun.md`; su §13 vale dentro del lote. Contratos: `mensajes/lote-8.md` §2. Autonomía: `mensajes/lote-8.md` §5. Criterio de gusto: `docs/agentes/criterio-de-lucas.md`.

Sale con `bot-copiloto` fusionada y la plataforma libre.
- **Si `tablet-copiloto` ya está fusionada,** haz las dos partes.
- **Si no lo está,** haz solo la parte 1; la parte 2 va después como arreglo `conexiones-tablet`, con su línea en «Arreglos» del lote.

## Parte 1: el copiloto bot en el host

1. **`rally.exe --bot-copiloto`, en el modo tramo:** el host construye un `game::CopilotBot` por mundo y le pasa la `s` y la velocidad del coche en cada paso o fotograma, según lo que pida la interfaz del bot. Sus órdenes van a la `NoteQueue` del host por el mismo camino que las del copiloto (`DemoWorld::update_network`), y quedan en el registro de notas.
2. **Una tecla que lo enciende y lo apaga en marcha,** en la tabla y en `teclas.md`. Al encenderlo, la cola se vacía. En pantalla se ve que el bot está activo.
3. **Si hay un copiloto conectado, el bot no canta,** y lo dice en pantalla: las notas de una persona no se mezclan con las del bot.
4. **El panel, los pitidos y la vibración** funcionan con el bot igual que con una persona: no hay que tocar nada si las órdenes entran por la cola.

## Parte 2: la tablet desde el copiloto

1. **Norte en el mando y T en el teclado,** en la ventana del copiloto, mandan la orden de `tablet-copiloto` (`net::Copilot`). Otra pulsación durante la acción la cancela.
2. **Se quitan las teclas de depuración 7, 8 y 9 del conductor,** de la tabla y de `teclas.md`.

## Criterios (tests en `tests/platform/`, sin ventana; Release y Debug)

1. Con el bot activo y el coche avanzando en `lazadas` de forma guionizada, la cola recibe las seis notas de la tabla del informe de `bot-copiloto`, en los mismos pasos.
2. Con un copiloto conectado, el bot no añade órdenes.
3. Parte 2: la tecla del copiloto manda una orden, y otra pulsación durante la acción manda la cancelación.
4. `count_key_conflicts` da 0, y `teclas.md` coincide con la tabla.

## Paradas

- Un test de otro carril falla.

Lo demás, decisiones tuyas con su línea en el informe.
