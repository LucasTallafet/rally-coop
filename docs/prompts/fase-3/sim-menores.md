# Tarea `sim-menores` (lote 9, carril sim): banda media más baja y test intermitente de reservas

Reglas comunes: `docs/prompts/fase-2/comun.md` (§13 dentro del lote). Contratos: `mensajes/lote-9.md` §2. Autonomía: `mensajes/lote-8.md` §5.

Sale después de `marcha-atras-2`: las dos cambian hashes de sim.

## 1. Banda media de la irregularidad, un 25 % más baja

Lucas, en la prueba del lote 8, sobre las ondas de 8 a 20 m: «marea un poco; bájalo un poco, pero buen camino» (`05`, 2026-11-27).

- En `data/stages/sierra.stage`, `band 0.08 8 20` pasa a `band 0.06 8 20`. En `lazadas_irregular.stage`, la misma proporción.
- Solo cambia el texto de los tramos: actualiza sus hashes en los tests y no subas `kSimVersion`, porque el mismo texto sigue dando el mismo resultado.
- Vuelve a medir la vibración en grava con el método de `irregularidad-b` (debe seguir entre 1,5 y 3 m/s²) y da la cifra de antes y la de después.

## 2. El test intermitente de reservas de `stage_track`

`stage_track: 100000 steps on the road, off it and acquiring do not allocate` (`tests/sim/test_stage_track.cpp:1025`, `CHECK( 4 == 0 )`) falló una vez en Debug en la copia de `notas-2`, que no toca la simulación. Aislado, pasa 5 de 5 y 20 de 20.

- Busca la causa:
  - un contador de reservas global que cuenta las de otro hilo, como el de la red o el del registro;
  - una reserva de Jolt la primera vez;
  - o el orden de los tests.
- Arréglalo en el test, no en la simulación, salvo que la reserva sea de verdad del paso: entonces es una parada con las cifras.
- Repite el test 200 veces en Debug con los demás tests corriendo en paralelo y da el resultado.

## Paradas

- La reserva es del paso de la simulación.
- La vibración en grava baja de 1,5 m/s².
- Un test de otro carril falla.
