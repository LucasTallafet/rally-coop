# notas-juego (lote 11, carril juego)

Del consultor, 2026-12-16. Fallo N2 de `mensajes/lote-10-cierre-consultor.md` §2.

## El fallo

Registro `build/windows-release/src/Release/grabaciones/20261216-113201-notas.csv`:
- paso 21975: `borrar` quita la última nota (la 4, anclada en 1141, con el coche en 1153);
- la «última» pasa a ser la 3, anclada en 995 y ya pasada;
- paso 22979: un `modificador` se aplica a la 3 con el coche en 1187, casi 200 m por detrás, con resultado `ok`;
- después, la nota nueva (la 5, en 1263) le sale a Lucas en el tercer hueco del panel.

## Qué se cambia

Un **modificador** o una **distancia** cuya nota destino ya está pasada (ancla < `s` del coche, la misma regla que usa «corregir») da el resultado «ya pasada» (el 3, que ya existe) y no cambia nada: ni la nota, ni su generación, ni el estado que se manda.

«Borrar», «borrar esta» y «vaciar» no cambian: borrar una nota recién pasada es legítimo (el paso 21975 lo era).

## Rutas

`src/game/**` y `tests/game/**`; `tests/net/**` solo si hace falta un test de extremo a extremo. Sin cambio de protocolo (6) ni de registro (`format=4`): el registro ya escribe el resultado.

## Criterios

1. Test con la secuencia de órdenes del registro `113201` (pasos 9505–24246, con el `car_s` de cada fila): la orden del paso 22979 da «ya pasada» y la nota 3 queda como estaba.
2. Un modificador y una distancia sobre una nota no pasada siguen dando `ok` (tests de hoy).
3. Los tests que fallan sin el cambio: al menos el 1.
4. Determinismo: lo de siempre (`revisor-determinismo`).

Fragmento en `docs/progreso/notas-juego.md`, con la edición propuesta de `docs/02` (registro de notas: «ya pasada» también para modificador y distancia).
