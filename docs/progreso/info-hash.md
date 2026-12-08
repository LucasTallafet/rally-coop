# Fragmento `info-hash` (lote 10, carril herramientas)

## Registro

| Fecha | Qué | Horas |
| --- | --- | --- |
| 2026-12-08 | Lote 10, `info-hash` (herramientas): en `replay.info_actions_v7` el hash de la línea de tiempo pasa de valor fijo a patrón de 16 cifras hexadecimales (`0x[0-9a-f]{16}`), para que `manejo-1` pueda reescribir `actions_v7.rrec` con la física 9 sin romper el test. El valor lo siguen comprobando los tests de `tests/io`. | |

## Hallazgos

| Hallazgo | Detalle |
| --- | --- |
| Sin hallazgos | Cambio solo en `tests/tools/CMakeLists.txt`. |

## Ediciones propuestas (las aplica el integrador)

- `docs/02`, `docs/07`, `docs/08`: sin cambios.

## Pide de lo compartido

- Nada.
