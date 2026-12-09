# Fragmento `manejo-1` (lote 10, carril sim) — parada en la parte 1

## Registro

| Fecha | Qué | Horas |
| --- | --- | --- |
| 2026-12-09 | Lote 10, `manejo-1` (sim): **parada en la parte 1**. Carcasa sin amortiguamiento en el subpaso recortado (A) y control de tracción sin corte contra la marcha (B), con los criterios de la respuesta del consultor como `CHECK` en el arnés y en un test nuevo de trompos (14 casos × 3 controles, asfalto y grava). Con A + B no se cumplen el criterio 1 (grava, 1ª hacia atrás a 13,9 km/h: 2,03 / 2,10 s frente a < 2,0), el 3 (trompos hasta 1,69 × lo del control apagado frente a ≤ 1,2) ni el 4 (46–170 pasos nulos, casi todos ya a favor de la marcha). La causa es la carcasa que se descarga con el amortiguamiento aún vivo (v_ref < 10 m/s) cuando el control corta de golpe al cruzar −0,1 m/s. Prototipo sin amortiguamiento deslizando (ρ > 2): cumple 1 y 2, trompos a 1,00–1,30 ×; no está en el código. Partes 3–5 sin hacer. Huella, telemetría y `kSimVersion` 8 sin actualizar. |  |

## Hallazgos

| Hallazgo | Detalle |
| --- | --- |
| La carcasa que se descarga anula la fuerza a baja velocidad | Con la huella deslizando sin recorte (ρ ≈ 10) y v_ref de 3–5 m/s, cuando el deslizamiento baja, c·fade·du/dt (≈ +2600 N) anula la fuerza elástica (−2600 N) durante ~0,6 s: F_x ≈ +50 N con la pura en −2600 N. Es el mecanismo de los pasos nulos con el control apagado en 1ª desde parado (aviso 4 de `manejo-medida`). |
| B dispara la descarga al salir de cada caso contra la marcha | Sin corte contra la marcha, al cruzar −0,1 m/s las ruedas llevan 9–23 m/s de deslizamiento y el control corta entero (q ≈ 57); la huella se descarga y salen 46–170 pasos nulos ya a favor de la marcha. |
| Los trompos de 3ª a 70 km/h levantan una rueda con el control apagado | Hacia atrás a 65 km/h tras 0,25 s de freno de mano: carga mínima 0 N en asfalto y en grava, con cualquier control. |
| Con A solo, el control retrasa los trompos | 3 m/s hacia delante con el control bajo: 1,00–1,61 × lo del apagado (asfalto 1ª a 13 km/h, 1,60 ×). |

## Ediciones propuestas (las aplica el integrador)

- Ninguna: la tarea está parada.

## Pide de lo compartido

- Nada. La pregunta para el consultor está en `mensajes/manejo-1-informe.md` §4.
