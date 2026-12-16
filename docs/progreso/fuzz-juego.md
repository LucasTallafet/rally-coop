# Fragmento: fuzz-juego (lote 11, carril juego)

## Fila del registro

| 2026-12-16 | 3 | | Lote 11, `fuzz-juego`: dos objetivos de libFuzzer con ASan (`fuzz_net_messages`: los 8 decodificadores del protocolo 6; `fuzz_rrec`: `io::parse` y `io::parse_world`) en `tests/net/fuzz/` y `tests/io/fuzz/`, con su corpus (20 mensajes generados con los codificadores reales y 4 `.rrec` copiados, uno de formato 8), `fuzz_corpus.net` y `fuzz_corpus.rrec` en ctest y los tests `fuzz_seeds_net` / `fuzz_seeds_rrec`. 15 min por objetivo con `windows-fuzz`: 21,6 M ejecuciones de red y 71 305 de `.rrec`, 0 caídas, 0 arreglos en `src/`. Protocolo 6, `.rrec` 8, huella, hashes y `kSimVersion` sin cambios | |

## Hallazgos

| Fecha | Qué | Resultado | Decisión |
| --- | --- | --- | --- |
| 2026-12-16 | `/fsanitize=fuzzer` solo instrumenta lo que se compila con él | Con las opciones `/fsanitize-coverage=...` en `rally_net`: `ft` 659 a los 10 s; sin ellas: 107 | Las opciones van en `tests/net` y `tests/io` dentro de `if(RALLY_FUZZ)` |
| 2026-12-16 | `fuzz_rrec` con ASan es lento: `valid_stage_lazadas.rrec` tarda 5,7 s por entrada (0,43 s sin ASan); una mutación tardó 11 s | `parse_world` llama a `StageTrack::build` (`src/sim`), no instrumentado; no es un cuelgue | Para el consultor, fuzzing del `.stage` (lote 12): ahí dominará el tiempo; `-timeout=30` en `fuzz_rrec` |
| 2026-12-16 | El enlazador de MSVC no reconoce `/fsanitize=fuzzer` (LNK4044); la opción del compilador ya trae libFuzzer | Solo en `target_compile_options` | Ninguna |

## Ediciones propuestas

**`docs/07-entorno-y-portabilidad.md`, sección nueva «Fuzzing (lote 11)»:**

- Configurar y compilar solo con `--target`, nunca la compilación completa (arrastraría `rally.exe`, raylib y SDL con ASan): `cmake --preset windows-fuzz` y `cmake --build --preset windows-fuzz --target fuzz_net_messages fuzz_rrec`. Salida en `build/windows-fuzz/tests/net/Release/` y `build/windows-fuzz/tests/io/Release/`.
- MSVC solo trae ASan dinámico: el exe necesita `clang_rt.asan_dynamic-x86_64.dll`; CMake lo copia junto al exe (de la carpeta del compilador). Sin él, el exe falla al arrancar con 0xC0000135. Solo afecta a estos exes.
- Lanzar un solo proceso por objetivo (sin `-jobs`, `-workers` ni `-fork`), con las carpetas de trabajo fuera del repositorio:
  `mkdir build/windows-fuzz/fuzz-work/rrec build/windows-fuzz/fuzz-art` y, desde la carpeta del exe, `fuzz_rrec.exe ../../../fuzz-work/rrec <repo>/tests/io/fuzz/corpus -max_total_time=900 -timeout=30 -artifact_prefix=../../../fuzz-art/`. Igual para `fuzz_net_messages.exe` con `fuzz-work/net`, `tests/net/fuzz/corpus` y `-timeout=10`.
- Corpus: `tests/net/fuzz/corpus/` y `tests/io/fuzz/corpus/` (`valid_*` y, si hay caídas arregladas, `crash_*`; marcados `binary` en `.gitattributes`). Al guardado solo entran reproductores de caídas, minimizados con `-minimize_crash=1`. Las semillas de red se regeneran con `RALLY_WRITE_FUZZ_NET_CORPUS=<carpeta>` y `rally_tests_net -tc="fuzz_seeds_net: write*"`.
- `ctest --preset windows-fuzz` (filtro `^fuzz_`) pasa el corpus por los objetivos con ASan y `-runs=0`; en `windows-release` y `windows-debug`, `fuzz_corpus.net` y `fuzz_corpus.rrec` lo pasan por un pasador simple.

Pide de lo compartido: nada.
