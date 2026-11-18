# Tarea `bot-copiloto` (lote 8, carril juego): copiloto bot de desarrollo

Reglas comunes: `docs/prompts/fase-2/comun.md`; su §13 vale dentro del lote. Contratos: `mensajes/lote-8.md` §2. Autonomía: `mensajes/lote-8.md` §5. Criterio de gusto: `docs/agentes/criterio-de-lucas.md`.

Sale con `notas-2` y `velocidad-referencia` fusionadas. La conexión al juego (`--bot-copiloto`) la hace después `conexiones`, en plataforma.

## Por qué

`docs/02` §10: «Copiloto bot de desarrollo desde la fase 3: coloca notas correctas a partir de la velocidad de referencia, para probar sin depender de otra persona». Sirve para que Lucas pruebe el panel, los pitidos y el ritmo de las notas conduciendo solo. Después, para comparar con lo que canta una persona. La cola se diseñó para esto («para que el copiloto bot del lote 8 cante sin red», fragmento de `notas`).

## Qué hacer

1. **`game::CopilotBot`, puro** (sin red, sin raylib, sin reservas por fotograma). Se construye con el tramo, sus cambios de dirección (`direction_changes`) y el perfil de `velocidad-referencia`. Por paso o por fotograma recibe la `s` y la velocidad del coche, y devuelve las órdenes de nota de ese momento, las mismas que mandaría un copiloto. El host las aplica a su `NoteQueue` por el mismo camino que las del copiloto, y salen en el registro de notas como las demás. Si el registro tiene que distinguirlas, añade una columna de origen; solo si `notas-2` ya ha subido el formato.
2. **Qué canta,** para cada cambio de dirección:
   - el grado, de la escala del paso 1 sobre la velocidad límite local de la curva que da `velocidad-referencia` (no la mínima del perfil: `05`, 2026-11-18), con H para giro ≥ 135° y < 45 km/h;
   - el lado;
   - «se cierra» o «se abre» si la curvatura cambia mucho entre la primera y la segunda mitad (fija tú el umbral);
   - los peligros que salen de la geometría: «cresta» si el alzado es convexo y tapa la curva siguiente, o si `velocidad-referencia` lo limita por la cresta; «salto» donde ella marca un salto. Los demás peligros (piedras, baches, se estrecha, contraperalte, no cortes, cuidado) no salen de la geometría de hoy; el bot no los canta, y el informe lo dice;
   - la distancia hasta el cambio siguiente, redondeada a 10 m, y 0 («y») si es menor que el umbral que fijes (de partida, 20 m).
3. **Cuándo lo canta:** como un copiloto real, una o dos notas por delante. De partida, cada nota sale cuando el coche está a unos 5 s de su ancla a la velocidad actual, y nunca a menos de 60 m. Nunca dos órdenes en el mismo paso si una persona no podría. Tras recolocarse por detrás, no repite lo que ya está en la cola.
4. **Determinista:** las mismas entradas dan las mismas órdenes. Sin aleatorios; si algún día hace falta, con el PCG.

## Contratos

- No se toca `src/sim` ni `src/platform`. Lo que necesites de la velocidad de referencia, por su interfaz pública.
- El bot no cambia ninguna nota de una persona: si hay copiloto conectado, el bot no canta (lo decide `conexiones`; tú das la función).

## Criterios (tests en `tests/game/`, Release y Debug)

1. En `lazadas`: las seis notas, con su grado, su lado y su distancia, en una tabla en el informe. Las dos horquillas salen como H. Cada nota sale a 5 s ± 1 paso de su ancla a velocidad constante.
2. Con el coche a 150 km/h, nunca sale una nota a menos de 60 m de su ancla.
3. Si el coche se recoloca por detrás, la cola no tiene notas repetidas.
4. Determinismo: dos pasadas con las mismas entradas dan las mismas órdenes en los mismos pasos.
5. En `sierra`, si está fusionado: la tabla de notas entera en el informe, con cuántos grados de cada clase salen.
6. Coste por fotograma: sin umbral, se informa.

## Paradas

- La interfaz de `velocidad-referencia` o de `notas-2` no da lo que hace falta.
- Un test de otro carril falla.

Lo demás, decisiones tuyas con su línea en el informe.
