# Informe: fuzz-cobertura (lote 11, carril juego)

Estado: **Lista**. Rama `lote-11/fuzz-cobertura`, desde `92a4b3a`. Solo `tests/net/**` y `tests/io/**`; `src/` sin tocar.

## 1. Cobertura de red
- Semilla nueva `tests/net/fuzz/corpus/valid_world_lazadas.bin`: **13 474 B** (mundo de `lazadas` de la cabecera del `.rrec` + `reference_car_text()`), la cifra exacta del consultor. El generador (`RALLY_WRITE_FUZZ_NET_CORPUS`) la escribe y el test comprueba que mide más de 8192 B y que decodifica.
- Campaña de 15 min, un solo proceso, sin `-jobs/-workers/-fork`: `fuzz_net_messages.exe <build/windows-fuzz/fuzz-work/net> <corpus> -max_len=16384 -max_total_time=900 -timeout=10 -artifact_prefix=<build/windows-fuzz/fuzz-art/>`. Carpetas de trabajo y artefactos en `build/windows-fuzz/`; nada escrito en el repositorio.
- Resultado: `Done 20 468 476 runs in 901 second(s)`, `lim: 13474` al cargar el corpus (antes 4096), `ft: 673`, 22 717 exec/s, **0 caídas**, 0 artefactos, 0 cuelgues. Log: `mensajes/fuzz-cobertura-net.log` (de esta copia).
- `ctest --preset windows-fuzz`: 2/2 (`fuzz_corpus.net` con 21 archivos y `fuzz_corpus.rrec`).

## 2. Semillas por el punto de entrada real
- `fuzz_seeds_net` y `fuzz_seeds_rrec` llaman a `LLVMFuzzerTestOneInput`, y `rally_tests_net`/`rally_tests_io` compilan `fuzz_net_messages.cpp` / `fuzz_rrec.cpp` (los mismos archivos que los objetivos). Como el punto de entrada devuelve siempre 0, cada módulo de ayuda guarda el resultado de su última llamada (`fuzz::last_result()`, `clear_last_result()`; -1 si no se llamó) y el test lo lee tras la llamada.
- **Rotura a mano medida:** con `LLVMFuzzerTestOneInput` de `fuzz_net_messages.cpp` vacío, `fuzz_seeds_net` falla (21 comprobaciones; 97 aserciones, 76 bien). Con el de `fuzz_rrec.cpp` vacío, `fuzz_seeds_rrec` falla (8 de 19). Deshecho: ambos archivos restaurados y `git status` sin ellos.

## 3. Comprobaciones
- `tools/ci/comprobar.ps1` Release completo: **OK · tests 1166/1166 · huella 0x2a201e3ead15195e · reservas Jolt 1980 · telemetría 0x4d2a66ced660c5ad · kSimVersion 9**, 696,7 s de ctest (la copia compite con el verificador por los 4 núcleos). Debug no, como se pidió. Protocolo 6 y `.rrec` 8 sin cambios; `src/` sin tocar, así que huella, reservas, hashes y `kSimVersion` no pueden cambiar (los valores son los que da la base).
- Formato: `clang-format --dry-run --Werror` sobre los archivos tocados, sin avisos. `sim_rules.*` dentro de ctest.
- Tiempos aproximados: compilación fría de la copia ~5 min, fuzzing 15 min, comprobar Release ~25 min.
- Ningún proceso de fuzzing vivo.

## Para Lucas
Nada que probar jugando (solo tests y corpus).

## Avisos
- Ninguno bloqueante. Nota: el mensaje de red se mutó con 165 entradas de corpus y `ft` 673; la cobertura no creció respecto a la campaña anterior de forma notable, pero ya cubre el tamaño completo del mensaje.
