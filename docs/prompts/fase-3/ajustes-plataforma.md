# Tarea `ajustes-plataforma` (lote 9, carril plataforma): sacudida más suave, nombres de los botones y respuesta en la tablet

Reglas comunes: `docs/prompts/fase-2/comun.md` (§13 dentro del lote). Contratos: `mensajes/lote-9.md` §2. Autonomía: `mensajes/lote-8.md` §5. Criterio de gusto: `docs/agentes/criterio-de-lucas.md`.

## 1. Sacudida de cámara más suave

Lucas, en la prueba del lote 8: «marea más que ayuda», y la intensidad, «menos» (`05`, 2026-11-27).

- De partida, la mitad de la ganancia vertical y de la de cabeceo y alabeo de `camara-sacudida`, con el tope en ±1 cm y ±0,4°.
- Si al medir ves que lo que marea es una banda concreta (por ejemplo, de 4 a 6 Hz), puedes cortar esa banda en lugar de bajarlo todo. Lo dices en el informe, con la función de transferencia de antes y de después.

## 2. Los botones del mando con su nombre

Lucas: «pone Q - hombro izquierdo; lo de hombro izquierdo no se entiende. Debería decir LB, L1 o L según el controlador» (`05`, 2026-11-27).

- En la ayuda (H), en `docs/teclas.md` (en una columna por familia o con los tres nombres) y en los mensajes de pantalla, cada botón sale con el nombre de su familia:
  - **Xbox:** A, B, X, Y, LB, RB, LT, RT, View, Menu, LS, RS;
  - **PlayStation:** Cruz, Círculo, Cuadrado, Triángulo, L1, R1, L2, R2, Share/Create, Options, L3, R3;
  - **Switch Pro:** B, A, Y, X, L, R, ZL, ZR, −, +, LS, RS.
- La familia es la del mando activo de cada papel (el overlay ya la sabe). Sin mando, se ven los nombres de Xbox.
- Si `marcha-atras-2` dejó apuntado el texto de «Bajar marcha» con 14 km/h, cámbialo aquí.

## 3. Respuesta visual al pulsar en la tablet

Lucas: «echo en falta que, al pulsar los botones, pueda ver una respuesta en pantalla, como si pulsara el botón».

- Al confirmar una nota, un peligro, un modificador o una distancia, la posición elegida del dial da un destello corto (de partida, 150 ms), y la fila de la cola marca la nota que acaba de entrar.
- Con el mando, con el teclado y con el ratón, igual.
- Colores y forma, con el criterio de Lucas, del estilo de la tablet.

## Criterios (tests en `tests/platform/`, sin ventana; Release y Debug)

1. Sacudida: la función de transferencia nueva, en una tabla en el informe; con F9 apagado, el ojo no cambia; el tope se cumple con un impacto de 5 g.
2. Cada fila de la tabla de teclas con un control del mando tiene su nombre en las tres familias; la ayuda usa el de la familia activa.
3. La confirmación de una nota produce un destello en su posición y acaba a los 150 ms. Es un test del estado; el dibujo, con capturas, solo si el plan lo justifica.
4. `docs/teclas.md` coincide con la tabla; `count_key_conflicts` da 0.

## Paradas

- Un test de otro carril falla.
