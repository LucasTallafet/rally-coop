# notas-tablet (lote 11, carril plataforma)

Del consultor, 2026-12-16. Fallos N1 y N2 de `mensajes/lote-10-cierre-consultor.md` §2. Sale con `notas-juego` ya fusionada.

## N1: mantener borrar con el mando

Lucas: «el botón de vaciar sigue sin funcionar». Lo hace **con el mando**. Pero el registro dice que la orden llega (`20261216-113201-notas.csv`, paso 23526: `vaciar,ok`, 4 notas borradas). Así que lo que falla está entre el gesto y lo que se ve.

Revisa el gesto de punta a punta con el mando, con un test por punto:
1. Al pulsar **no** sale ninguna orden. «Borrar» sale al soltar antes de 1 s; «vaciar» sale a 1 s con el botón aún pulsado, y al soltar después no sale nada más.
2. El botón de borrar de la tablet se llena mientras se mantiene **con el mando**, igual que con el ratón.
3. Tras «vaciar», el panel del conductor queda vacío, con el tachado y el tono de anulado de `01` §5.3.

Si uno de los tres ya se cumple, su test se queda como protección. Si el fallo resulta estar en otro sitio (por ejemplo, el botón del mando no es el que dice la ayuda), arréglalo y explícalo en el informe.

## N2: el panel nunca enseña una nota pasada

Con el registro `113201` reproducido sobre el estado de notas y la función que llena el panel:
1. En ningún paso el panel enseña una nota con el ancla por detrás del coche.
2. En el paso 23098, la nota 5 («4 derecha», 1263) sale en el **primer** hueco.

Con `notas-juego` fusionada, 1 y 2 deberían cumplirse solos. Si no, el arreglo está en el panel.

## Rutas

`src/platform/**` y `tests/platform/**`. El registro de prueba se copia a `tests/platform/data/` (o a donde ya estén los datos de los tests de plataforma).

## Criterios

- Los tests de N1 (1–3) y de N2 (1–2).
- Release y Debug en verde. Sin capturas golden nuevas, salvo que cambie el dibujo del botón; si cambia, la pareja para Lucas.
- Fragmento en `docs/progreso/notas-tablet.md`.
