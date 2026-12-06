# Tarea `grabaciones-v9` (lote 10, carril juego): tests de `io` independientes de la física, antes de `manejo-1`

Reglas comunes: `docs/prompts/fase-2/comun.md` (§13 dentro del lote). Contratos: `mensajes/lote-10.md` §2. Autonomía: `mensajes/lote-8.md` §5.

Sustituye a `sesiones-historicas`. Va en la oleada 1 y **se fusiona antes de que salga `manejo-1`**.

## Por qué

`manejo-1` cambia la física del coche en la zona y en la carretera. No pasaba desde el lote 1: la huella es la misma desde entonces. El prototipo A de `marcha-atras-2` ya lo midió (`mensajes/lote-9/marcha-atras-2/marcha-atras-2-informe-parada.md` y `scratch/hashes_base.txt` frente a `hashes_mode1.txt`):
- cambian `bench_lap`, `road_off` y `road_run`, de formato 6;
- cambian las sesiones `20261014-165144` y `20261014-165534`, además de `165348`; `165320`, `165323` y `165623` no cambian.

Con eso fallan tests de este carril que `manejo-1` no puede tocar:
- `tests/io/test_stage_v8.cpp`, «the recordings of formats 1 to 7 give what they gave before» (l. 441–505):
  - el hash de cada grabación y `format_version < 8`;
  - cifras fijas de la física: `timed_steps` 25262 y `road_steps` 16834 y 16580;
  - lo que se espera de las sesiones según la versión (`expected_hash_ok`, l. 416), que hoy da por hecho que solo `165348` cambia.
- `tests/io/test_format7.cpp` (l. 238 y siguientes): `format_version == 6` y hash OK.
- Regenerarlas con `rally_replay rewrite` las pasa al formato 8 (`io::rewrite_footer`), y los dos tests lo rechazan.

## Qué hacer

1. **Busca primero** todo test fuera de `tests/sim` que fije una cifra que dependa de la física: el hash de una grabación, pasos, tiempos, recolocaciones o posiciones. Mira `tests/io`, `tests/game`, `tests/net`, `tests/platform` y `tests/tools`. Pon la lista en el informe, con archivo y línea, arriba del todo:
   - los de tu carril, los arreglas (punto 2);
   - los de otro carril, solo los dices: el director se los pasa a Lucas antes de lanzar `manejo-1`.
2. **Los tests de formato comparan con la propia grabación,** no con cifras escritas:
   - hash OK frente a su pie;
   - los pasos cronometrados, los de carretera y la pasada, frente a lo que guarda el pie; si su formato no lo guarda, sin cifra (eso lo cubren los tests de `tests/sim`, que son de quien cambia la física).
   
   Lo que prueban no cambia: que se leen, se vuelven a serializar igual y se repiten enteras.
3. **Reescribir el pie sin cambiar de formato:**
   - `io::rewrite_footer` (o una función hermana) con la opción de conservar el `format_version` de la grabación; `serialize` ya escribe los formatos anteriores;
   - y una forma de lanzarla que pueda usar el carril sim sin tocar tu código, como `RALLY_WRITE_STAGE_REC` en `test_stage_v8.cpp`. Por ejemplo, `RALLY_REWRITE_RECORDINGS=<carpeta>` en un test de `tests/io`, que repite cada `.rrec` de la carpeta, reescribe en su sitio las que no dan su hash, con su mismo formato, y dice cuáles. Sin la variable, no escribe nada.
   
   Escribe en tu informe la orden exacta para el carril sim.
4. **Sesiones de `docs/manejo/`:**
   - con `kSimVersion` ≤ 8, como hoy: 5 dan su hash; `165348`, desde la 7, no;
   - con ≥ 9, sin hash esperado: se repiten enteras, sale el aviso de versión distinta y el hash se informa con `MESSAGE`. No se fija cuáles cambian: depende de lo que haga `manejo-1`.
   
   El comentario dice la causa (`manejo-1`, 2.10) y cita `05` (2026-11-19 y 2026-11-24: las grabaciones de Lucas no se reescriben).

## Criterios (Release y Debug)

1. En verde con la versión 8 de `integracion`, sin cambiar ninguna grabación de `tests/data` ni de `docs/manejo`.
2. **La herramienta, de ida y vuelta:** una copia de `road_run.rrec` en la carpeta de salida de los tests, con el pie estropeado (otro hash y otros pasos), sale de la reescritura en formato 6 e igual, byte a byte, a la original.
3. Con una versión simulada de 9 (un parámetro de la función de lo esperado), las 6 sesiones no tienen hash esperado y el test exige que se repitan hasta el final.
4. Mutación: si una repetición se corta antes del final, el test falla.
5. La lista del punto 1, completa.

## Paradas

- Un test de otro carril falla.
