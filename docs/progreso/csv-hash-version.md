## Fila del registro

| Fecha | Fase | Horas | Qué se hizo | Siguiente paso |
| --- | --- | --- | --- | --- |
| 2026-11-18 | 3 | | **Lote 8, arreglo `csv-hash-version`.** El hash del CSV sintético (`tests/io/test_csv_hash.cpp`) se calcula ahora con el valor de la línea `# sim_version=` sustituido por `0`, de modo que mide solo el formato y no depende de `kSimVersion` (`docs/09` §4). `kExpectedCsvHash` cambia una vez: `CSV hash: 0x4f7f22a7fa276eee -> 0x810a61b440c10145`. Test nuevo: la línea `# sim_version=` del CSV sale con `std::to_string(kSimVersion)` (relación, sin copiar la cifra). Sin tocar `telemetry_csv.cpp`, el formato del CSV ni sim: huella `0x66c9e3a86632750e`, reservas 1990, telemetría `0xfe3c612ddcaa6805` y `kSimVersion` 5 sin cambios | `irregularidad-b` (5 → 6) y `marcha-atras` ya no rompen este hash |

## Hallazgos

Ninguno.

## Ediciones de `docs/02`, `07` y `08`

Ninguna.

## Pide de lo compartido

- `docs/progreso.md` cita el hash viejo `0x4f7f22a7fa276eee` en una fila histórica; el integrador puede dejarla (era el valor de entonces) o anotar el nuevo.
