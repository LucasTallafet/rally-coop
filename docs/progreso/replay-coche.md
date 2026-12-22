# Fragmento de progreso: replay-coche (lote 12, carril herramientas)

## Registro

| Tarea | Horas |
|---|---|
| replay-coche: `rally_replay run --car <archivo.car>` | |

## Hallazgos

| Hallazgo | Detalle |
|---|---|
| `--car` cambia `header.car_text` en memoria una vez tras `load()` | Lo usan `replay`, `--telemetry` y `--bench`. Sin tocar `src/io`. Error (código 2) si la grabación no lleva coche o el `.car` no se lee. |
| Salida con `--car` | Línea `hash: 0x...`, `coche: <ruta>` y `aviso: el hash no es comparable ...`; nunca «hash OK» ni «FALLO»; código 0 o 2. |
| «Mismo coche» se mide por relación | `reference.car` está con CRLF en las grabaciones y con LF en git: el test compara hash con `--car` frente a sin `--car`, no bytes. |
| Test `replay.car_swap` | `tests/tools/check_replay_car.py` sobre `actions_v7.rrec`: sin `--car`, mismo coche (H1 == H0), otro coche con ruta relativa desde fuera de la raíz (H2 != H0), archivo inexistente (código 2). |

## Ediciones propuestas

- `docs/02`, `07`, `08`: ninguna obligatoria. Opcional en `docs/07` (herramientas): «`rally_replay run <archivo> --car <coche.car>` repite con otro coche; el hash no es comparable».

## Lo que pido de lo compartido

- Pasar `src/platform/utf8_args.cpp` a `rally_loop` (es Win32 puro): `rally_replay` duplica hoy `exe_folder_utf8` (unas 20 líneas en `tools/replay/main.cpp`) porque `rally_platform` lleva raylib. Es de otro carril.
- Límite conocido: `argv` llega en ANSI; una tilde en la ruta de `--car` se lee mal (igual que en los demás subcomandos).
