## Fila del registro

| Fecha | Fase | Horas | Qué se hizo | Siguiente paso |
| --- | --- | --- | --- | --- |
| 2026-11-19 | 3 | | **Lote 8, arreglo `stage-v8-version`.** `rally::io::replay` tiene un tercer parámetro `compare_other_version` (por defecto `false`: `rally_replay` y el resto se comportan como hoy). Con `true`, una `kSimVersion` distinta de la grabada no corta la comparación; la diferencia queda en `version_mismatch` y en el campo nuevo `ReplayResult::warning`. El test `stage_v8: the recordings of formats 1 to 7 give what they gave before` repite las 12 con `true` (las 6 sesiones de `docs/manejo/` además con una copia en memoria con `kSimVersion + 1`) e imprime el aviso con `MESSAGE`. Test nuevo: con versión distinta, por defecto no compara; con `true`, una entrada alterada o un hash cambiado fallan. Mutación (`kGravity` 9,81 -> 9,80 en `car_data.cpp`, sin commitear): el test falla en las 6 sesiones (22 aserciones; p. ej. `hash final distinto: grabado 0xd4021cdb5ae863da, repetido 0x4acaeb17a9abc4e5`). Con `kSimVersion` 6 temporal, el test pasa y el aviso sale (`grabada con la versión de la simulación 5 y esta es la 6`). Huella, telemetría, reservas y `kSimVersion` 5 sin cambios | `irregularidad-b` (5 → 6): ver «Pide de lo compartido» |

## Hallazgos

Ninguno.

## Ediciones de `docs/02`, `07` y `08`

Ninguna.

## Pide de lo compartido

- **`irregularidad-b` al subir a 6:** con `kSimVersion` 6 fallan otros dos tests de `tests/io/test_stage_v8.cpp` que no son este: `the stored lazadas recording replays with hash OK...` (línea 291 exige `sim_version == kSimVersion`) y `another stage text warns that the stage changed...` (usa la misma grabación). Usan `tests/data/recordings/stage_lazadas.rrec` (datos del carril sim, versión 5) y `replay` por defecto. Hay que regenerar esa grabación con la 6 (`RALLY_WRITE_STAGE_REC`) o pasar esos dos tests a `compare_other_version`; no es de este arreglo.
- `docs/05` (lo aplica el integrador): la fila de la respuesta del consultor (2026-11-19, «Grabaciones de Lucas y `kSimVersion`»).
