# Fragmento `manejo-medida` (lote 10, carril sim)

## Registro

| Fecha | Qué | Horas |
| --- | --- | --- |
| 2026-12-07 | Lote 10, `manejo-medida` (sim): parte A de `manejo-1`, solo medida. Instrumentos nuevos en `tests/sim`, que informan con `MESSAGE` sin fijar cifras del coche: el arnés del control de tracción ampliado (13,9 km/h, gas desde que se pulsa, pasos nulos por el módulo, carga mínima), `drivetrain: rolling clutch diagnosis…` (freno de mano, frenada, ruedas bloqueadas y trompos, con el control apagado y bajo), el ejecutable de medida `rally_hairpin_measure` (la horquilla de R 17 de `sierra` guionizada con la ayuda encendida y apagada, con y sin frenada; fuera de ctest porque tarda 89 s en Debug) y `aids: quasi-static roll per g…` (alabeo por g y reparto, con las barras a 0, a su valor y corregidas). Dos prototipos por variable de entorno, medidos en la copia y quitados antes del commit: A (carcasa) y el embrague cerrado por la velocidad de la caja (1000 y 1250 rpm). Premisas: 1 se cumple (igual que en `marcha-atras-2`); 2, a medias (vuelve a «arranque» y cerrarlo no cala, pero los episodios largos de Lucas son trompos: el coche va hacia atrás con una marcha adelante); 3 no se cumple tal cual (sin pedales a 77 km/h la ayuda recorta un 66 %; frenando antes, un 38 %); 4 se cumple (0,538 °/g medido frente a 0,536 de la cuenta con el factor de Jolt; la conversión multiplica las barras por 7,7 y 10,7); 5, la aritmética. Tests: 1024 → 1026 (Release 1026/1026, Debug 999/999). Huella `0x66c9e3a86632750e`, reservas de Jolt 1990, telemetría `0xfe3c612ddcaa6805`, `kSimVersion` 8 y las grabaciones: sin cambios. |  |

## Hallazgos

| Hallazgo | Detalle |
| --- | --- |
| Los episodios largos de «débil con gas» son trompos | Los 8 episodios de más de 0,3 s de `embrague.csv` (`diagnostico-manejo`) empiezan con el coche a 9–70 km/h hacia atrás y una marcha adelante; el 83 % del tiempo débil es «contra la marcha» y el 58 % con el control de tracción cortando más de 50 N·m. El peor (1,92 s, «1ª a 32 km/h») es un trompo: el freno de mano a fondo con el gas, se suelta y el embrague cerrado arrastra el motor de 8200 a 1286 rpm en 0,6 s; luego, freno y gas a la vez durante 1,5 s. El embrague con el lado de la caja con signo no lo toca. |
| La conversión de las barras a Jolt multiplica su rigidez | El impulso de la barra entra como sesgo de la parte blanda del muelle de Jolt, y la barra efectiva queda en K·dt·(c + dt·k): ×7,69 delante y ×10,65 detrás con la suspensión media (×5,87/×8,12 blanda, ×10,64/×14,74 dura). Las barras dan el 88 % de la rigidez al alabeo (con la corrección, el 44 %). |
| Sin barras, el alabeo cuadra con la cuenta | Barras a 0: 4,367 °/g medido frente a 4,271 de m·a·h/K_φ (+2 %), igual con ζ 0,35 que con 0,70. |
| Bloquear las ruedas sin ABS lleva el motor al ralentí | En 2ª a 50 km/h, 0,5 s de freno a fondo sin ABS: el motor cae a 1090 rpm y el embrague pasa a «arranque» a 38,6 km/h. Ganar 10 km/h tarda 0,87 s frente a 0,52 s con el embrague cerrado desde el principio; con el prototipo del embrague, 0,86 s: lo que cuesta es subir el motor, no el modo del embrague. |
| Pasos nulos en 1ª desde parado con el control apagado | 72 (asfalto) y 126 (grava) hoy; 71 y 93 con el prototipo A. No es el ciclo de la carcasa; no lo he diagnosticado. |
| El embrague cerrado por la velocidad de la caja rompe el control desde parado | Con el prototipo a 1000 rpm, `aids: traction control on snow…`, `…in sand` y `…in reverse on snow` fallan (rizado 0,90–1,30 frente a ≤ 0,1), y la pasada del conductor de `stage_roughness` se sale. Las ruedas que patinan suben el lado de la caja sobre el umbral. |
| Tras un trompo, el control en bajo retrasa la salida | De 1ª o 2ª hacia atrás a 13–40 km/h con gas, 3 m/s hacia delante tarda 1,35–2,09 veces lo que tarda con el control apagado (1,9–2,7 s frente a 0,9–2,0 s). Con el prototipo A, 1,00–1,34 veces. |
| Una rueda se levanta en la trampa de 1ª a 13,9 km/h | Asfalto, 1ª hacia atrás a 13,9 km/h con el gas mantenido y el control en bajo o alto: la carga mínima llega a 0 N (6 s atrapado). Con el prototipo A, 1287 N. |

## Ediciones propuestas (las aplica el integrador)

- `docs/02-arquitectura.md`: sin cambios (no cambia ningún mecanismo).
- `docs/07-entorno-y-portabilidad.md`: sin cambios.
- `docs/08-bitacora-de-desarrollo.md`, al final del lote 10: «Lote 10, `manejo-medida`: las premisas de `manejo-1` medidas antes de construir. El prototipo A de la carcasa sigue quitando las trampas con el código de hoy (pasos nulos 3535 → 0 a 5,9 y 13,9 km/h). El alabeo es 4,5 veces menor que la cuenta porque Jolt mete el impulso de la barra en la parte blanda del muelle, y la barra efectiva sale multiplicada por 7,7 delante y 10,7 detrás (depende de k y de c); sin barras, la cuenta cuadra con un 2 %. Los episodios largos de embrague débil de Lucas eran trompos (el coche hacia atrás con una marcha adelante), no el embrague tras el freno de mano. Cerrar el embrague por la velocidad de las ruedas no cala, pero tampoco acelera la salida tras bloquearlas, y hace saltar el control de tracción desde parado en nieve y arena. Los instrumentos se quedan en `tests/sim` y solo informan.»

## Pide de lo compartido

- Nada para este lote. Para `manejo-1`: si se arregla la carcasa (prototipo A), cambian 3 sesiones del 2026-10-14 y `bench_lap`, `road_off` y `road_run`, y fallan `format7` y `stage_v8` (`tests/io`, carril juego) y `telemetry_py.road_check_recordings` (herramientas), que esperan esos hashes; lo tiene que prever el consultor en los contratos de `manejo-1`.
