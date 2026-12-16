# Arreglo pendientes-10 (lote 11, carril plataforma)

Del consultor, 2026-12-16. Pendientes del lote 10 (`mensajes/lote-10-cierre-consultor.md` §4). Ciclo corto: carril y verificador.

1. **`help_grid`:** test que fuerza una altura pequeña y comprueba que una sección que no cabe se parte con su título repetido en la columna siguiente (hoy esa rama no la ejecuta ningún test).
2. **«Zona» en la ayuda:** hoy sale en blanco, como si fuera una tecla. Si es el título de las filas G–U, va en amarillo como los demás títulos. Si no lo es, se quita. Si cambia la captura `interior_ayuda.png`, deja la pareja para Lucas en `mensajes/golden-comparacion/` de tu copia.
3. **`tests/platform/test_notes_bot.cpp:144`:** falla con `ctest -j 8` porque comparte la carpeta temporal `rally_bot_test`. Una carpeta por test (por ejemplo, con el nombre del test). Comprobación: `ctest -j 8 -R notes_bot` tres veces seguidas, en verde.
4. **Rutas con tilde:** test que escribe una grabación y `perfiles.csv` en una carpeta temporal con tilde en el nombre (`prueba_ñandú_á`) y los vuelve a leer.

Rutas: `src/platform/**` y `tests/platform/**`. Release y Debug en verde. Fragmento en `docs/progreso/pendientes-10.md`.
