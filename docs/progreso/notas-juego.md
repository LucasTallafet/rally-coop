# Fragmento: notas-juego (lote 11, carril juego)

## Fila del registro

| 2026-12-16 | 3 | | Lote 11, `notas-juego` (N2): un modificador o una distancia sobre la última nota, si el coche ya la ha pasado (ancla < `s`, la misma regla que «corregir»), da «ya pasada» (resultado 3, sin resultados nuevos) y no cambia nada: ni las notas, ni los ids, ni `erased_total`. La revisión sube 1 y `last_result` queda en Passed, así que la tablet recibe el aviso. `NoteApplied`: `has_note` con la nota destino tal como está, `has_old` falso, `erased` 0; el registro (`format=4`) guarda su id y su ancla. «Borrar», «borrar esta» y «vaciar» no cambian. Protocolo 6 y `format=4` sin cambios; huella, hashes y `kSimVersion` sin cambios. Test con la tabla literal de `20261216-113201-notas.csv` (21 filas), un test por régimen (ancla exacta, +1 mm, recolocado, cola vacía, Invalid, peligro solo, tras borrar) y modelo de referencia con la misma regla. Cambio intencionado de un valor esperado: `tests/io/test_notes_log.cpp`, paso 125, de `ok` a `ya pasada` | `notas-tablet` (ver hallazgos: el panel ya no enseña notas pasadas) |

## Hallazgos

| Fecha | Qué | Resultado | Decisión |
| --- | --- | --- | --- |
| 2026-12-16 | N2 en el registro `113201`, rehecho con la regla nueva (pasos 9505–24246) | 10 filas pasan de `ok` a `ya pasada` (15899, 17102, 17498, 17522, 18008, 20019, 20319, 21815, 21935, 22979), no solo la 22979; siguen en `ok` 18924 y 19272 (nota 3, coche por detrás del ancla), las curvas, el borrar de 21975 y el vaciar de 23526 | Ninguna |
| 2026-12-16 | El panel del conductor no enseña notas pasadas (`NotePanel::update` usa `queue.view(car_s)`, que salta `s < car_s`) | Con el registro, en el paso 23098 la única nota por delante es la 5; según el código sale ya en el primer hueco. La hipótesis de N2 (un modificador vuelve a enseñar una nota pasada) no se sostiene en el código, así que este arreglo no explica «el tercer punto de la fila»: puede referirse al mapa o al cursor de la tablet | Para el consultor antes de revisar `notas-tablet`: sus criterios N2-1 y N2-2 probablemente ya pasan hoy |
| 2026-12-16 | `copilot_app.cpp:343` pega el peligro a la última nota con `has_last && !manual`, sin mirar si está pasada | Hoy ese peligro se pierde sin aviso; con este cambio se sigue perdiendo, pero el copiloto ve «ya pasada». Lo coherente: pegarlo solo si la última sigue por delante y, si no, ponerlo en el cursor | De plataforma y de diseño: `notas-tablet` o el consultor |
| 2026-12-16 | Bot a 150 km/h: órdenes que salen «ya pasada» (`test_copilot_bot.cpp`, `MESSAGE` sin umbral) | Ver el informe (cifras en `lazadas` y `sierra`). El conductor no ve diferencia: el panel solo enseña notas por delante; cambia el registro | Ninguna |

## Ediciones propuestas

**`docs/02-arquitectura.md`, párrafo «Notas (lotes 7 y 8)», en `io/notes_log`:** sustituir «las órdenes `corregir` y `borrar esta` y el resultado `ya pasada`» por «las órdenes `corregir` y `borrar esta` y el resultado `ya pasada`, que también dan el modificador y la distancia sobre una nota que el coche ya ha pasado (ancla < `s`; la fila guarda la nota rechazada, sin `old_note`)».

**Para el consultor, `docs/01-diseno-de-juego.md` §5.2 (solo él lo cambia):** línea 97, «añade un modificador a la última nota» pasa a «…a la última nota, si no está ya pasada»; línea 107, «la distancia se pega a la última nota» pasa a «…si no está ya pasada».

Pide de lo compartido: nada.
