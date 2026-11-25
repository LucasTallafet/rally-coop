# marcha-atras-sesion-2 (lote 8, carril juego)

| Tarea | Estado | Horas |
|---|---|---|
| marcha-atras-sesion-2 | Lista | |

Cambio: `tests/io/test_stage_v8.cpp:501`. `zone_mismatch` vuelve a esperar `!e.hash_ok` (lo que dice la tabla para la zona), no `!want_ok`: con la versión 7 la sesión 165348 cambia el hash, no la zona. Resto del test revisado: las demás comprobaciones con `want_ok` (líneas 483 y 497) son de hash y dependen de verdad de la versión.

Hallazgos: ninguno. Sin ediciones de `docs/02`, `07` ni `08`. Sin peticiones a lo compartido.
