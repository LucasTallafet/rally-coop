# fuzz-juego (lote 11, carril juego)

Del consultor, 2026-12-16 (`mensajes/investigacion-herramientas-2026-12.md` §2.1 y §8). El preset `windows-fuzz` y la opción `RALLY_FUZZ` los pone el integrador en el paso 1.

## Para qué

Los mensajes de red y los `.rrec` llegan de fuera: un paquete corrupto o una grabación truncada no pueden tirar el juego en mitad de una partida a dos. libFuzzer con ASan (los dos vienen con MSVC 19.44; no son dependencias nuevas) busca esas entradas.

## Paso 0: comprobar el enlace (antes de escribir nada más)

Un objetivo mínimo (`LLVMFuzzerTestOneInput` que no hace nada) compilado con `cmake --preset windows-fuzz` y `cmake --build --preset windows-fuzz --target <objetivo>`, que corra 10 s.
- Si no enlaza con `/MT` o falla el preset: **no busques otra vía.** Informa del error exacto y aplica el plan B: los mismos objetivos, compilados con ASan y sin `/fsanitize=fuzzer`, con un `main` que muta el corpus con el PCG del proyecto (semilla fija, 100 000 iteraciones por objetivo).

## Objetivos

Uno por lector, en `tests/net/fuzz/` y `tests/io/fuzz/`:
- `fuzz_net_messages`: cada decodificador de los mensajes del protocolo 6 (estado del coche, órdenes de notas, estado de las notas, el resto de mensajes del host y del copiloto).
- `fuzz_rrec`: el lector del `.rrec` (cabecera, cuerpo y pie), por memoria si el lector lo permite; si solo lee de archivo, a través de un archivo temporal propio.

Corpus inicial en `tests/net/fuzz/corpus/` y `tests/io/fuzz/corpus/`: mensajes de los tests de red que ya existen y 3–4 `.rrec` pequeños de `tests/data/recordings/` (copias, no enlaces).

## En ctest

En los dos presets normales: `fuzz_corpus.net` y `fuzz_corpus.rrec`. Pasan cada archivo del corpus por la misma función con un `main` simple, sin libFuzzer ni ASan. Son segundos.

## Qué se hace con lo que encuentre

Cada objetivo corre **15 minutos** con `windows-fuzz`. Cada caída:
- se arregla en `src/net` o `src/io` (rechazar la entrada con su error, nunca abortar ni leer fuera);
- su entrada pasa al corpus con un nombre que la describe;
- tiene un test con nombre en `tests/net` o `tests/io`.

Las cifras van en el informe: ejecuciones por segundo, cobertura alcanzada y caídas encontradas y arregladas.

## Rutas

`src/net/**`, `src/io/**`, `tests/net/**` y `tests/io/**`. Los `if(RALLY_FUZZ)` van en `tests/net/CMakeLists.txt` y `tests/io/CMakeLists.txt`. Nada en la raíz ni en `cmake/`: si hace falta algo ahí, para y dilo.

## Criterios

1. Paso 0 hecho y su resultado en el informe.
2. Los dos objetivos y su corpus; `fuzz_corpus.*` en ctest, en Release y en Debug.
3. 15 minutos por objetivo sin caídas abiertas: las que salgan, arregladas, con su test.
4. Ningún cambio de formato ni de protocolo. Si arreglar una caída lo pidiera, para y dilo.
5. `revisor-determinismo`: los arreglos en `src/net` y `src/io` no cambian lo que se lee de una entrada válida (los tests de hoy, en verde).

Fragmento en `docs/progreso/fuzz-juego.md`, con la edición propuesta de `docs/07`: cómo se lanza el fuzzing y dónde está el corpus.
