# Tarea `camara-sacudida` (lote 8, carril plataforma): la cámara vibra con la carrocería

Reglas comunes: `docs/prompts/fase-2/comun.md`; su §13 vale dentro del lote. Contratos: `mensajes/lote-8.md` §2. Autonomía: `mensajes/lote-8.md` §5. Criterio de gusto: `docs/agentes/criterio-de-lucas.md`.

## Por qué

`docs/01` §7.4 pide «vibración de cámara según la superficie». La prueba del lote 7 dice que la carretera «se siente y se ve lisa». La telemetría da 0,45–0,64 m/s² rms por encima de 1 Hz en grava. A 5 Hz, eso mueve el ojo unos 0,6 mm; ni con el triple llegaría a 2 mm. Además, la cabeza de hoy (`platform/head_motion`, F9: resorte de 2,5 Hz, ζ 0,6, ±2 cm vertical) filtra justo lo que haría notar un bache. Los juegos de rally exageran esa vibración en el dibujo, y aquí se hace igual: es el arreglo más barato de la sensación (`mensajes/lote-7-cierre-consultor.md` §1).

## Qué hacer

1. **Una sacudida del ojo por encima de la cabeza de hoy,** en la plataforma (`rally_loop`, sin raylib), por paso y dibujada con el alpha de la pose como la cabeza. La entrada es lo que ya calcula `platform/car_feedback`: la aceleración vertical de la carrocería, la velocidad de la suspensión y los sucesos de impacto. Banda de unos 4 a 25 Hz, vertical y un poco de cabeceo y alabeo, con una ganancia que haga visible un bache de grava. Los valores de partida los decides tú. Una referencia: 1 m/s² rms a 8 Hz da 3–5 mm rms en el ojo, con un tope suave de ±1,5 cm y ±0,6°.
2. **La superficie se nota:** con la misma entrada, el asfalto vibra menos que la grava, porque ya lo hace la física. No hace falta un factor por superficie si sale solo; si no sale, uno pequeño, dicho en el informe.
3. **Va con la tecla de la cabeza (F9):** con la cabeza apagada, tampoco hay sacudida. Una tecla propia solo si la pide el criterio de Lucas; en principio, no.
4. **Las capturas de `tests/platform/golden/`:** que no cambien (sin sacudida en el modo de captura, como las demás ayudas de la cabeza, si ya es así), o que cambien solo las de dentro del coche, dicho en el plan antes de regenerar.
5. **Nunca toca la simulación:** solo lee.

## Criterios (tests en `tests/platform/`, sin ventana; Release y Debug)

1. Función de transferencia: con una aceleración senoidal de prueba de 1 m/s², el desplazamiento rms del ojo a 2, 8 y 20 Hz es el que fijes tú (tabla en el informe), y a 0,5 Hz no añade nada a la cabeza de hoy.
2. Igual a 30 y a 60 fps (la integración va por paso, como la cabeza).
3. El tope suave se cumple con un impacto de 5 g.
4. Con F9 apagado, el ojo es el de hoy bit a bit.
5. Coste por fotograma: sin umbral, se informa.

## Paradas

- `car_feedback` no da lo que hace falta sin tocar la simulación.
- Un test de otro carril falla.

Lo demás, decisiones tuyas con su línea en el informe. Para la prueba de Lucas, deja dicha en el informe una pregunta: «¿la sacudida ayuda, o marea?».
