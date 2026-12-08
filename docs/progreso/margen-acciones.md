## margen-acciones (lote 10, carril juego)

Fila del registro (`docs/progreso.md`):

| Tarea | Fecha | Horas | Resultado |
|---|---|---|---|
| lote-10 `margen-acciones`: el escenario de `actions_recording` cancela `prueba_parado` con margen | 2026-12-08 | | Lista con avisos (ver informe) |

Hallazgos:

| Fecha | Hallazgo | Estado |
|---|---|---|
| 2026-12-08 | El criterio «más de 3 km/h al cancelar» no se puede cumplir: el coche cancela en el primer paso por encima de `kGearStopSpeed` (2 km/h) y un coche que arranca gana unas centésimas por paso. El test comprueba > 2 km/h y el margen en pasos. | Cerrado |
| 2026-12-08 | Se alarga `prueba_parado` (`execute_ms` de 200 a 1000) en el texto del test; el margen deja de depender de cuándo cruce los 2 km/h. | Cerrado |

Ediciones propuestas: ninguna.

Pide de lo compartido: nada.
