# Tarea `notas-2` (lote 8, carril juego): cola, peligros propios y distancia solo en metros

Reglas comunes: `docs/prompts/fase-2/comun.md`; su §13 vale dentro del lote. Contratos: `mensajes/lote-8.md` §2. Autonomía: `mensajes/lote-8.md` §5. Criterio de gusto: `docs/agentes/criterio-de-lucas.md`.

Sale en la oleada 1. Detrás van `diales-2` (la interfaz), `bot-copiloto` y `tablet-copiloto`: tu modelo es su contrato.

## Por qué

La prueba del lote 7 y el cierre del consultor (`mensajes/lote-7-cierre-consultor.md` §1; `05`, 2026-11-17):
- **Cola (pregunta 16):** si se llena (256), se va la nota que llegó primero. «Vaciar» quita todas, también las que ya ha pasado el coche: hoy solo quita las de delante, y las pasadas reaparecen al recolocarse.
- **Peligros (preguntas 15 y 20):** van en un dial propio de 8: cresta, salto, cuidado, no cortes, baches, piedras, se estrecha y contraperalte. El secundario queda con los modificadores: se cierra, se abre y larga.
- **Distancia (pregunta 5):** solo el contador. Va en metros de 0 a 990, y 0 se lee «y». La «y» sale del secundario, y la rueda (con su «300+») desaparece.

## Qué hacer

1. **Modelo de nota** (`src/game/notes.*`):
   - los 8 peligros (los 3 de hoy más 5); «no cortes» pasa de modificador a peligro;
   - modificadores: se cierra, se abre y larga;
   - distancia: ninguna o metros de 0 a 990, con 0 = «y». Quita la clase «300+» y la forma «rueda» si nada las necesita después de esta tarea. Lo que quede muerto se borra (regla de alcance), y el plan dice qué.
2. **Cola:** llena, se descarta la que llegó primero (por orden de llegada, no por ancla). «Vaciar» (la orden de hoy, `ClearPending`; cámbiale el nombre si ya no dice lo que hace) quita todas. Si no había ninguna, el resultado no es «ok»: hoy el registro del 17 dice «ok» con 0 borradas (pasos 25699 y 26535). Un peligro suelto sigue contando como nota del cambio de dirección al que cae (pregunta 11 del lote 7: «es lo que quiero»).
3. **Red:** protocolo 4 → **5** (eres la primera tarea del lote que cambia un mensaje). Un copiloto del 4 se rechaza con el mismo texto de hoy («protocolo 4, este juego usa el 5»). El estado del coche (57 B) no cambia.
4. **Registro de notas:** `format=2` si cambian columnas o valores. Los nombres nuevos, en español como los de hoy.
5. **Lo que deja de existir lo quitas también de `src/platform` solo si no compila sin ello**, y con el mínimo: la interfaz de los diales es de `diales-2`. Si el carril plataforma tiene que cambiar algo para que compile, dilo en el plan, con la lista. Es lo único que puedes tocar fuera de tus rutas, y solo si el hook te deja; si no te deja, deja una función de compatibilidad marcada para borrar y apúntalo para `diales-2`.

## Contratos

- No se toca `src/sim`. Las notas no entran en la grabación, en `state_hash()` ni en la telemetría.
- Sin reservas en la aplicación de órdenes (la cola es de tamaño fijo, como hoy).

## Criterios (tests en `tests/game/`, `tests/net/` y `tests/io/`, Release y Debug)

1. Cola llena: la orden 257 echa a la que llegó primero, aunque esté por delante del coche; el anillo de borradas lo cuenta.
2. «Vaciar» deja la cola vacía, con notas por delante y por detrás del coche; tras recolocarse por detrás, no reaparece ninguna. Sin notas, el resultado es el de «sin nota».
3. Distancia 0 se guarda y se lee como «y»; 10–990, en metros; fuera de rango, se rechaza.
4. Los 8 peligros viajan por la red y llegan iguales; un copiloto del protocolo 4 se rechaza con su texto.
5. El registro escribe los peligros nuevos y la «y» con sus nombres; con `format=2` si cambia.
6. Coste con 10 órdenes/s frente al de hoy (0,007–0,010 ms): sin umbral, se informa.

## Paradas

- Algo de `src/platform` no compila sin tocar más de lo mínimo y el hook no te deja.
- Un test de otro carril falla.

Lo demás, decisiones tuyas con su línea en el informe.
