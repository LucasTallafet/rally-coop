# Tarea `limpieza` (lote 8, carril plataforma): tests muertos y `--bench-stage` desde la carpeta del exe

Reglas comunes: `docs/prompts/fase-2/comun.md`; su §13 vale dentro del lote. Contratos: `mensajes/lote-8.md` §2. Autonomía: `mensajes/lote-8.md` §5.

## Qué hacer

1. **Los siete tests de `tests/platform/test_stage_draw.cpp` que miden una rejilla que el tramo ya no dibuja.** Son los del fragmento `bordes-dibujo`, punto 2:
   - `the near grid height is the ground of Jolt plus the relief of the wheel`;
   - `the ring gives the same drawn height as the sampler...`;
   - `the step between the near grid and the far mesh...`;
   - la parte del anillo de `choosing chunks and moving the ring do not allocate`;
   - `the relief with the nearest s against the relief of the wheel`;
   - `the near grid color index is the look of the top triangle`;
   - `rock texels in the near ring...`.

   Se quitan, y con ellos `StageNearSampler` y `NearRing` si nada del juego los usa. Si `irregularidad-b-dibujo` ha vuelto a usar algo de eso, ese trozo se queda y el informe lo dice.
2. **`rally.exe --bench-stage --tramo <archivo>` funciona desde la carpeta del exe**, como el resto de los datos (`find_data_file`). Hoy dice «no se puede abrir» si no se lanza desde la raíz del repo.
3. **Si `marcha-atras` dejó apuntado el texto de «Bajar marcha»** en `drive_keys.cpp` con el umbral nuevo, cámbialo, y también en `teclas.md`.

## Criterios (Release y Debug)

1. Los tests que quedan, en verde, y ninguno mide nada que el juego no use.
2. `--bench-stage --tramo data/stages/lazadas.stage`, lanzado desde la carpeta del exe con una ruta relativa al repo, mide.

## Paradas

- Un test de otro carril falla.
