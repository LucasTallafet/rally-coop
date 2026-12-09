# Fragmento `golden-carretera` (lote 10, arreglo, carril plataforma)

## Registro

| Fecha | Qué | Horas |
| --- | --- | --- |
| 2026-12-09 | Lote 10, `golden-carretera`: regeneradas las 6 capturas de `tests/platform/golden/` (solo imágenes, sin código). En `b75e902` (sin `manejo-1`) las 6 pasan byte a byte; con `manejo-1` (`kSimVersion` 9) ninguna, así que toda la diferencia viene de la física nueva. Tras `golden.ps1 -Regenerar`, `golden.ps1` pasa 6/6. `comprobar.ps1` en Release: 1072/1072, huella 0x2a201e3ead15195e, reservas 1980, telemetría 0x4d2a66ced660c5ad, `kSimVersion` 9. |  |

## Hallazgos

| Hallazgo | Detalle |
| --- | --- |
| Las capturas golden cambian entera con cualquier cambio de la física | Las 6 usan grabaciones reproducidas por la simulación, y la cámara sigue al coche: con otra física, el coche está en otra pose y cambia todo el encuadre (árboles, curva, horizonte), no solo el coche. Píxeles distintos: ojo_zona 98.041, persecucion_zona 155.507, carretera 116.904, interior_ayuda 511.488, interior_f3_t 525.618, tramo_salida 20.702. Comparaciones en `mensajes/golden-<nombre>-vieja-nueva.png` (vieja a la izquierda). |
