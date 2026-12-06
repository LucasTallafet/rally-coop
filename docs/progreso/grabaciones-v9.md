## grabaciones-v9 (lote 10, carril juego)

Fila del registro (`docs/progreso.md`):

| Tarea | Fecha | Horas | Resultado |
|---|---|---|---|
| lote-10 `grabaciones-v9`: tests de `io` independientes de la física y herramienta que reescribe el pie sin cambiar de formato (`rewrite_footer(rec, keep_format)`, `RALLY_REWRITE_RECORDINGS`) | 2026-12-06 | | Lista (ver informe) |

Hallazgos:

| Fecha | Hallazgo | Estado |
|---|---|---|
| 2026-12-06 | `tests/tools/CMakeLists.txt:102` (herramientas) fija el hash de la línea de tiempo de `actions_v7` (`0xf3fdf0407b175af8`): depende de la física (`kGearStopSpeed`) y fallará con `manejo-1` aunque se reescriba la grabación. Lo arregla quien toque `tests/tools`. | Abierto |
| 2026-12-06 | `test_actions_recording.cpp:196-198` (3 rechazos, 3 cancelaciones y 1 del coche) fija un escenario de la física en vivo; el margen medido está en el informe. | Abierto |

Ediciones propuestas:

- `docs/07-entorno-y-portabilidad.md`, línea 242 (junto a `rewrite <archivo>`), añadir: «Para reescribir el pie de `tests/data/recordings` sin cambiar el formato cuando cambia la física: `RALLY_REWRITE_RECORDINGS=<ruta absoluta de tests/data/recordings> rally_tests_io -tc="rewrite_recordings: tool*"` (Release). Reescribe en su sitio las que no dan su pie (versión de la simulación distinta o cualquier campo del pie), con su formato y su cabecera, y dice cuáles. Nunca escribe en `docs/manejo/`. Antes, `RALLY_WRITE_STAGE_REC` para `stage_lazadas`.»
- `docs/05-decisiones.md`, fila del 2026-11-19 («compara el hash aunque la versión no coincida»): añadir «Desde la versión 9 de la simulación, las sesiones de `docs/manejo/` no tienen hash esperado: se repiten enteras, con el aviso de versión, y el hash se informa. Lo fija el contrato del lote 10 §2 (`manejo-1`, 2.10); las grabaciones de Lucas siguen sin reescribirse.»

Pide de lo compartido: nada.