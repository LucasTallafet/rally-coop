# Arreglo replay-coche (lote 12, carril herramientas)

Del consultor, 2026-12-17. Origen: propuesta de `manejo-2` (lote 11). Ciclo corto: carril y verificador.

`rally_replay --car <archivo>` repite una grabación con el coche del archivo en lugar del que lleva la grabación. Así se pueden repetir las sesiones de `docs/manejo/` con el coche nuevo.

- La ruta se resuelve con la misma regla que el exe (`resolve_data_path`, lote 10).
- Con `--car`, el hash final no se compara (la grabación es de otro coche): se informa el hash nuevo y se avisa en la salida de que no es comparable.
- Sin `--car`, todo sigue igual: los tests de hoy, en verde.

Rutas: `tools/replay/**` y `tests/tools/**`. Si hace falta tocar `src/io`, para y dilo: es de otro carril.

Criterios:
1. Un test repite una grabación de `tests/data/recordings/` pasando por `--car` un archivo idéntico al coche que lleva la grabación (mismo hash que sin `--car`) y otra vez con un coche distinto (avisa de que el hash no es comparable).
2. Ayuda de `rally_replay` actualizada.
3. Fragmento en `docs/progreso/replay-coche.md`.
