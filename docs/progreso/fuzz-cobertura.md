# Fragmento: fuzz-cobertura (lote 11, carril juego)

## Fila del registro

| 2026-12-17 | 3 | | Lote 11, `fuzz-cobertura` (arreglo del consultor sobre `fuzz-juego`): fuzzing de red con `-max_len=16384` y la semilla `valid_world_lazadas.bin` (13 474 B, el mensaje de mundo de `lazadas` con el coche de referencia) en el corpus; 15 min de `fuzz_net_messages` en un proceso: 20 468 476 ejecuciones, 0 caídas, 0 arreglos en `src/`. Los tests `fuzz_seeds_net` y `fuzz_seeds_rrec` entran por `LLVMFuzzerTestOneInput` (el mismo código de `fuzz_net_messages.cpp` y `fuzz_rrec.cpp`); con cualquiera de los dos puntos de entrada vacío fallan (21 y 8 comprobaciones). Protocolo 6, `.rrec` 8, huella, hashes y `kSimVersion` sin cambios | |

## Hallazgos

| Fecha | Qué | Resultado | Decisión |
| --- | --- | --- | --- |
| 2026-12-17 | Sin `-max_len`, libFuzzer limita a 4096 B y no llegaba a mutar el mundo de `lazadas` | Con `-max_len=16384` y la semilla de 13 474 B: `lim: 13474` al cargar el corpus, 0 caídas en 20,5 M ejecuciones | `-max_len=16384` pasa a la receta de `docs/07` |

## Resumen del fuzzing de red

Orden (desde `build/windows-fuzz/tests/net/Release`, un solo proceso): `fuzz_net_messages.exe ../../../fuzz-work/net <repo>/tests/net/fuzz/corpus -max_len=16384 -max_total_time=900 -timeout=10 -artifact_prefix=../../../fuzz-art/`. Resultado: 20 468 476 ejecuciones en 901 s (22 717 exec/s al final), `lim: 13474` al cargar las 21 semillas (corpus final 165 entradas, 81 Kb), `ft` 673, 0 caídas, 0 artefactos, 0 cuelgues.

## Ediciones propuestas

**`docs/07-entorno-y-portabilidad.md`, sección «Fuzzing (lote 11)»:** en la línea de lanzamiento de `fuzz_net_messages.exe` añadir `-max_len=16384` (el mensaje de mundo de `lazadas` son 13 474 B; el límite por defecto, 4096, no lo alcanza). Añadir a la lista de corpus: «`valid_world_lazadas.bin` es el mensaje de mundo de `lazadas` con el coche de referencia (se genera con el mismo `RALLY_WRITE_FUZZ_NET_CORPUS`); los tests `fuzz_seeds_*` pasan cada semilla por `LLVMFuzzerTestOneInput`, el punto de entrada real de libFuzzer, y miran el resultado con `fuzz::last_result()`».

Pide de lo compartido: nada.
