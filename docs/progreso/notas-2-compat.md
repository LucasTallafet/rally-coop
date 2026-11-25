Fragmento de `notas-2-compat` (lote 8, carril juego). Lo pasa el integrador a `progreso.md`.

## Fila del registro

| 2026-11-25 | 3 · lote 8 `notas-2-compat` | | Se borra el bloque `// compat lote 8` de `src/game/notes.h`: `wheel_distance`, `kWheelMetres`, los alias `DistanceKind::Link`/`Over300`, `clear_pending_order` y `DistanceSource::Wheel`, más los tests de juego, red y registro que lo usaban. El byte de forma sigue en la red y la columna `distance_source` en el registro. Un origen mayor que `Counter` (el 2 de la rueda) se rechaza: `valid(NoteDistance)` da falso y la red lo descarta. Sin cambios de protocolo (5), `.rrec` (8), registro (`format=2`), huella, reservas, telemetría ni `kSimVersion`. | | |

## Hallazgos

| Fecha | Dónde | Qué | Qué hacer |
|---|---|---|---|
| 2026-11-25 | `notas-2-compat` | Grep a 0 de `wheel_distance`, `DistanceSource::Wheel`, `Link`, `Over300` y `clear_pending_order` en `src/platform` y `tests/platform` antes de borrar | Nada |

## Ediciones de docs/02, 07 y 08

Ninguna.

## Lo que pido de lo compartido

Nada.
