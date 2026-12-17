## Registro de sesiones (fila)

| 2026-12-16 | 3 · lote 11 `manejo-2` | — | Lote 11, `manejo-2` (sim): **lista con avisos** (`mensajes/manejo-2-informe.md` de la copia). **Parte 0**: medida de las grabaciones de la prueba del lote 10 con `rally_handling_measure` (nuevo, `tests/sim`, fuera de ctest): todas repiten con «hash OK»; solo se excluyen las de menos de 1 s. Alabeo en marcha: 2,35 °/g y reparto delante 0,483 con el coche del lote 10 (perfil 01), 1,38 °/g y 0,508 con las barras de antes (02). Horquilla de R 17: Lucas entra a 64,3 (06, con ayuda) y 54,4 km/h (07, sin ella) en 2ª, baja a 1ª en s 1275 y sale en 6,17 y 6,07 s a 59,5 y 50,6 km/h. Sus salidas desde parado en 1ª, repetidas con el control en no / bajo / alto: «bajo» no las retrasa (1,72 → 1,64 s; 2,64 → 2,56 s). **Parte 1**: `mid_awd_turbo.car` con el turbo a 3000/4500 rpm; `mid_awd_turbo_lote10.car`, copia exacta del base del lote 10; la cabecera de `alabeo_antes` dice que es el del lote 10 con sus barras; el test de variantes compara con el del lote 10. **Parte 2**: barras 123550 / 96550 N/m: 0,542 °/g (0,54 ± 10 %) y reparto delante 0,540 con la suspensión media; |β| pico a la salida de una curva de grava 41,75° (lote 10 42,06°, alabeo de antes 42,25°); escalón de guiñada igual (61,2 ms los tres); la prueba de derrape pasa con el coche nuevo. **Parte 3**: la ayuda de dirección se queda como en el lote 10 (ganancia 2). Con el gesto de Lucas en la horquilla de R 17 (`rally_hairpin_measure`: 2ª y 1ª en s 1275, sin ABS, dirección del robot y pedales fijos, corte a 8 s), 3.1 se exige en cada entrada de 50 a 66 km/h: con la ganancia 4 fallan 3 de las 7 entradas que cuentan (a 54 km/h, salida 0,724 ×; a 66 y a 52 con freno de mano, solo llega sin la ayuda), así que no se cambia. **Parte 4**: el control de tracción se queda como estaba: retrasa la marcha atrás (1,23 ×) y los trompos (hasta 1,23 ×) y ninguna constante global lo arregla sin romper sus tests; la causa es el reparto (corta el motor entero por la rueda que más desliza). 4.3 se comprueba con la ventana entera de 2 s en los tres niveles y con los trompos: el deslizamiento baja del 71 al 94 %. 4.3 solo se exige donde el control corta en algún nivel; en `mid_awd_turbo` eso deja fuera solo el trompo en asfalto en 3ª desde −70 km/h (0,39 m/s en los tres niveles, sin corte). Excepción aprobada por el consultor el 2026-12-17; no relaja ningún umbral. **Parte 5**: el comentario del origen de `kPlainP99V8`. Sin cambios de código en `src/sim`: `kSimVersion` sigue en 9, y la huella (`0x2a201e3ead15195e`), las reservas de Jolt (1980), el hash de la telemetría y las grabaciones de `tests/data/recordings/` no cambian. | Lucas: A/B del coche (`mid_awd_turbo_lote10.car` y `alabeo_antes` frente al nuevo) y de la ayuda en la horquilla |

## Hallazgos (filas)

| 2026-12-16 | Lote 11, `manejo-2` | **El control de tracción pierde tiempo por el reparto, no por sus constantes.** Corta el motor entero por la motriz que más desliza. En `mid_awd_turbo` (67 % del par detrás), al salir hacia atrás la carga pasa al eje delantero: la trasera llega a su permitido (q ≈ 0,87) y la delantera se queda en 0,25 m/s de deslizamiento, sin usar su agarre; sin control, la delantera desliza 2–7 m/s y empuja. 0–30 km/h en R en grava: 1,60 s sin control, 1,97 s con «bajo». Con los límites a 2,2 / 1,4 (lo que dejan los tests de nieve), 1,22 ×. | Decidir si el control mira cada eje por separado (cambio de método, no de constantes) |
| 2026-12-16 | Lote 11, `manejo-2` | **El robot de la horquilla es caótico con el gas a fondo en 1ª.** El mismo guion trompea o no según décimas de km/h de entrada, en los dos sentidos: con la ayuda frente a sin ella, de 0,65 × a 1,55 × de tiempo en una entrada suelta, también con `reference.car` (que con la ganancia 2 falla 3.1 en la mayoría de entradas). Una mediana de la rejilla lo esconde (la revisión de Codex lo vio: 0,932 × de mediana con fallos de 1,55 × por entrada); el criterio se exige por entrada. | Si se vuelve a medir la ayuda, un conductor de test más estable que el gas a fondo en 1ª |
| 2026-12-16 | Lote 11, `manejo-2` | **El turbo a 3000 rpm hace salir más la trasera en las salidas lentas; las barras apenas lo mueven.** Salida de una curva de grava a fondo en 2ª desenrollando el volante: desde 35 km/h, |β| pico 38,6° con el coche del lote 10 y 48,05° con el mismo coche y el turbo a 3000 (48,6° con el coche nuevo, que lleva además las barras); desde 56 km/h, el turbo no cambia nada (ya hay presión plena) y las barras bajan de 42,06° a 41,75°. | Lucas juzga el turbo a 3000 con las salidas lentas |
| 2026-12-16 | Lote 11, `manejo-2` | **El alabeo en marcha es mayor que el cuasiestático.** Con las barras de antes, en las pasadas de Lucas sale 1,38 °/g (cuasiestático 0,54); con las del lote 10, 2,35 (2,4). El reparto en marcha coincide con el de la cuenta (0,483 y 0,508). | Ninguna |

## Ediciones propuestas

### docs/05-decisiones.md (las aplica el consultor)

Filas nuevas en el historial:

| 2026-12-16 | Barras estabilizadoras (alabeo) | La rigidez del archivo: 2,4 °/g (provisional) | 123550 / 96550 N/m en `mid_awd_turbo.car`: 0,54 °/g con la suspensión media, como el de antes, y 0,54 de la transferencia lateral delante (lote 10: 0,484) | Prueba del lote 10: Lucas prefiere el alabeo de antes; `manejo-2`: con más reparto delante, menos |β| a la salida de la curva en grava que con el del lote 10 y que con el de antes |
| 2026-12-16 | Ayuda de dirección (banda) | Se vuelve a medir en el lote 11 | Se queda como en el lote 10 (alivio con ganancia 2) | `manejo-2`: en la horquilla de R 17 con el gesto de Lucas, la ganancia 4 incumple 3.1 en 3 de 7 entradas (a 54 km/h sale a 0,724 × de la velocidad sin la ayuda; a 66 km/h solo llega sin ella); el robot es muy sensible a la entrada; la regla del consultor (vuelta 2) es que, si no se cumple por entrada, la ayuda se queda como en el lote 10. Entre las dos pasadas de Lucas de la prueba del lote 10, con la ayuda 1,016 × de tiempo y 1,18 × de salida |
| 2026-12-16 | Control de tracción (salidas) | Sin revisar | Se queda como está | `manejo-2`: retrasa la marcha atrás (1,23 ×) y los trompos (hasta 1,23 ×) por el reparto; ninguna constante lo arregla dentro de sus tests. Las salidas de Lucas en 1ª no las retrasa (1,64 frente a 1,72 s) |

### docs/02-arquitectura.md

Ninguna.

### docs/07-entorno-y-portabilidad.md

Ninguna.

### docs/08-bitacora-de-desarrollo.md

Al final, sección nueva:

> **Lote 11, `manejo-2`: medir con un robot caótico.** En la horquilla de R 17 el robot (StageDriver con gas a fondo desde el vértice en 1ª) trompea o no según décimas de km/h de entrada, y con la ayuda frente a sin ella un caso suelto va de 0,65 × a 1,48 ×. Una mediana de la rejilla daba «pasa» con entradas que fallaban por un 55 %; el criterio se exige en cada entrada, la ganancia 4 no lo cumple y la ayuda se queda como estaba. Y el control de tracción: perdía tiempo al salir hacia atrás no por cuánto deja deslizar, sino porque mira la rueda que más desliza y corta el motor entero; con el par sobre todo detrás y la carga pasando delante, la delantera se queda sin usar.

## Pide de lo compartido

- `tools/replay` (`rally_replay run`) no tiene `--car`: no se pueden repetir las sesiones de `docs/manejo/` con el coche nuevo ni pasarles `drift_check.py`. Si hace falta, una tarea de herramientas.
