# `sim-menores` (lote 9, carril sim)

Estado: **parada en la parte 1** (la banda media) por la parada del prompt «la vibración en grava baja de 1,5 m/s²»; **la parte 2** (el test intermitente de reservas) **está lista** y es lo único que lleva la rama. Informe: `mensajes/sim-menores-informe.md` de la copia de la rama.

## Fila del registro

| Fecha | Fase | Horas | Qué se hizo | Siguiente paso |
| --- | --- | --- | --- | --- |
| 2026-12-01 | 3 | | `sim-menores` (lote 9, carril sim). **Parte 1, parada:** con `band 0.06 8 20` en `sierra` y `lazadas_irregular` (−25 % de amplitud), la grava de `sierra` en s 2160–3150 da 1,47 m/s² a 0,9·v_ref (antes 1,61; mínimo 1,50) y la de s 0–1580, 1,51 (antes 1,58); además la pasada a 0,9·v_ref de `lazadas_irregular` se sale de la calzada (en s ≈ 766; con 0,07, en s ≈ 1121). La banda real baja solo un 12 % en el tramo entero (un 3–4 % en el mal estado, donde manda el límite de 0,5 g) y los baches crecen en lo lento (44 → 53 en la grava de `sierra`, 36 → 44 de más de 1 cm). Con 0,07, `sierra` da 1,54–1,63. Los tramos se quedan como en el lote 8, a la espera del consultor. **Parte 2:** el fallo de `stage_track: 100000 steps … do not allocate` (lote 8, Debug, `4 == 0`) no es del paso: el contador global cuenta las reservas de los hilos que Windows arranca en el proceso al inicializar los `thread_local` de doctest (un hilo forzado con `CreateThread`: 2 reservas en Debug, 4 en Release). Arreglo en el test: un detector de arranques de hilo (retrollamadas TLS antes y después de la inicialización de la CRT) y la ventana se repite, como mucho 3 veces, si arrancó un hilo dentro. 200 pasadas en Debug con el ctest de Debug en paralelo: 200 de 200, sin ventanas con un hilo nuevo (ventana de 3,8–7,0 s). Modo `irrband` de `rally_stage_measure` (la banda por zonas con dos amplitudes). Tests 986 → 987 en Release (989 con `marcha-atras-2` fusionada) y 960/960 en Debug; huella `0x66c9e3a86632750e`, reservas 1990, telemetría `0xfe3c612ddcaa6805`: sin cambios; `kSimVersion` lo deja en 8 `marcha-atras-2`. Sin validar a ojo | Respuesta del consultor a la pregunta de la banda (informe); con ella, la parte 1 en otra vuelta |

## Hallazgos

| Fecha | Prueba | Resultado | Decisión afectada |
| --- | --- | --- | --- |
| 2026-12-01 | `sim-menores`: `band 0.06` en `sierra` y `lazadas_irregular` (criterio 1 de `irregularidad-b`, 0,9·v_ref) | `sierra`: grava 0–1580 1,58 → 1,51; tierra 1,68 → 1,56; grava 2160–3150 1,61 → **1,47**; mal estado 1,67 → 1,59 m/s². `lazadas_irregular`: grava 1,98 → 1,87; la pasada a 0,9·v_ref se sale (dos ruedas en el aire 369 pasos en s 766). Con 0,07: `sierra` 1,57 / 1,63 / 1,54 / 1,63; `lazadas_irregular` grava 1,93 y la pasada se sale en s 1121 (mal estado) | `05`, 2026-11-27, «Irregularidad, banda media: un 25 % menos»: pregunta al consultor |
| 2026-12-01 | `sim-menores`: lo que baja de verdad la banda con −25 % de amplitud (`rally_stage_measure irrband 0.08 0.06`) | La ganancia g sale del límite de 0,5 g sobre la amplitud, así que donde g ≤ 0,75 la banda real no cambia. rms en el tramo entero −12,1 % (`lazadas_irregular`) y −12,2 % (`sierra`); por zonas, grava −12 a −15 %, tierra −13 %, mal estado −3 a −4 % («igual»: g ≤ 0,75 en toda la zona). Los baches crecen donde g = 1 (su tope resta la banda): grava de `sierra` 0–1580, 44 → 53 baches, 36 → 44 de más de 1 cm | Para el consultor, con la pregunta de la banda |
| 2026-12-01 | `sim-menores`: causa del fallo intermitente de reservas de `stage_track` en Debug | Cada caso de doctest corre en su proceso y ningún test de `rally_tests_sim` lanza hilos, pero un hilo que arranca en el proceso inicializa los `thread_local` de doctest (sus `ostringstream` y su vector de `INFO`) con nuestro `operator new`: 2 reservas por hilo en Debug, 4 en Release. El `4 == 0` del lote 8 encaja con dos hilos en Debug. Descartados: Jolt (el test no lo usa), el orden de los tests (un proceso por caso) y el paso (sería determinista). Los demás tests de reservas de `tests/sim` tienen la misma exposición (lista en el informe) | Pide de lo compartido: el contador por hilo |

## Ediciones propuestas

**`docs/08-bitacora-de-desarrollo.md`, §5 «Problemas esperados y soluciones propuestas», «Fase 3 · Corte vertical», al final de la lista (después de «Memoria de la física del tramo entero…»):**

```
- **Los tests de reservas y los hilos de Windows** (lote 9, `sim-menores`). El contador de `operator new` de los tests es global, y Windows puede arrancar hilos en el proceso de un test (los del cargador o los del grupo de hilos): cada hilo nuevo inicializa los `thread_local` de doctest y reserva 2 veces en Debug y 4 en Release con nuestro `operator new`. Así falló una vez el test de reservas de `stage_track` en Debug (`4 == 0`). Arreglo de ese test: un detector de arranques de hilo (`tests/sim/common/thread_starts.h`, retrollamadas TLS antes y después de la inicialización de la CRT) y repetir la ventana si arrancó uno. El arreglo de fondo, para todos, es un contador por hilo en `tests/common/new_counter.cpp`.
- **La banda media no baja lo que baja su amplitud** (lote 9, `sim-menores`). La ganancia de la banda se calcula para no pasar del límite de 0,5 g con la amplitud del archivo: donde la ganancia es menor que el cociente de las amplitudes, la banda real no cambia. Con 0,08 → 0,06 (−25 %), la banda baja un 12 % en el tramo y un 3–4 % en lo rápido; y como el tope de los baches resta la banda, en lo lento salen más baches. Para bajar la banda en lo rápido, la palanca es el límite (`kStageVerticalAccelLimit` o `kStageBandGainShare`), que cambia la simulación.
```

Sin ediciones de `docs/02` ni de `docs/07`.

Pide de lo compartido:
- **Integrador, `tests/common/new_counter.cpp`:** un contador por hilo junto al global, por ejemplo `thread_local constinit std::uint64_t t_new_count = 0;` incrementado en los dos `operator new`, y `std::uint64_t thread_new_count();` en `new_counter.h`. Es un `thread_local` sin inicialización dinámica, así que no pasa por el `operator new` ni por la retrollamada TLS. Arregla la misma exposición en los 27 archivos que usan `global_new_count()` en todos los carriles; cuando entre, el carril sim quita el detector y la repetición de `test_stage_track.cpp`.
- **Consultor:** la pregunta de la parte 1 (informe, «Pregunta»).
