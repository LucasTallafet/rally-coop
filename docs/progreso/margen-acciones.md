## margen-acciones (lote 10, carril juego)

Fila del registro (`docs/progreso.md`):

| Tarea | Fecha | Horas | Resultado |
|---|---|---|---|
| lote-10 `margen-acciones`: el escenario de `actions_recording` cancela `prueba_parado` con margen | 2026-12-08 | | Lista con avisos (ver informe) |

Hallazgos:

| Fecha | Hallazgo | Estado |
|---|---|---|
| 2026-12-08 | El criterio «más de 3 km/h al cancelar» no se puede cumplir: el coche cancela en el primer paso por encima de `kGearStopSpeed` (2 km/h) y un coche que arranca gana unas centésimas por paso. El test comprueba > 2 km/h y el margen en pasos. | Cerrado |
| 2026-12-08 | Se alarga `prueba_parado` (`execute_ms` de 200 a 1000) en el texto de acciones del test, que se monta con las constantes `kPrepareMs/kExecuteMs/kCollectMs`; el test saca la duración (288 pasos) de `parse_actions`, la misma tabla que usa la máquina. Margen medido sobre la acción real: cancela en el paso 1493 a 2,054 km/h y la acción acabaría en el 1688, 195 pasos (antes 3). Con `execute_ms = 200` el CHECK del margen falla (1553 <= 1496). La primera versión (eb23d13) dejaba el 200 en el texto real; corregido en la vuelta 2. | Cerrado |

Ediciones propuestas: ninguna.

Pide de lo compartido: nada.
