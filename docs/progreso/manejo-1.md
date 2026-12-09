# Fragmento `manejo-1` (lote 10, carril sim) — parada en la parte 1 (P1)

## Registro

| Fecha | Qué | Horas |
| --- | --- | --- |
| 2026-12-09 | Lote 10, `manejo-1` (sim): **parada en la parte 1 por P1** (segunda parada). Con la decisión del consultor (`manejo-1-respuesta.md`, opción 2): el amortiguamiento de la carcasa solo en adherencia (rampa de ρ 1 a 2) junto a A (sin él en el subpaso recortado) y B (el control sin corte contra la marcha). Los criterios corregidos de la parte 1 pasan como `CHECK` (1: ≤ 1,738 s; 2: −1 a +3 %; 3: trompos ≤ 1,29 ×; 4: ≤ 1 paso nulo por pasada; 5: carga mínima 1305 N en el arnés), y pasan sin tocarlos el serpenteo, los de parado y los de derrape. Pero las grabaciones de escenario pierden su escenario: `road_run` y `road_off` ya no completan la pasada y `zone_lap` no completa la vuelta (se separan desde el paso 184 de la salida, a 2,9 m/s; con A solo se conservan, y regeneradas con su conductor también). Falla además `stage_roughness: criterion 2` (lazadas, 412 pasos con dos ruedas sin carga frente a 269 + 24). Parte 3 programada (banda 25–50 km/h con alivio por guiñada y freno de mano), con sus tests y la horquilla en verde, sin ctest completo; partes 4 y 5 sin hacer. Huella, telemetría y `kSimVersion` 8 sin actualizar. |  |

## Hallazgos

| Hallazgo | Detalle |
| --- | --- |
| La carcasa que se descarga anula la fuerza a baja velocidad | Con la huella deslizando sin recorte (ρ ≈ 10) y v_ref de 3–5 m/s, cuando el deslizamiento baja, c·fade·du/dt (≈ +2600 N) anulaba la fuerza elástica (−2600 N) durante ~0,6 s. Es el mecanismo de los pasos nulos con el control apagado en 1ª desde parado (aviso 4 de `manejo-medida`): con el amortiguamiento solo en adherencia, de 71 y 93 pasos a 1 y 2. |
| Las grabaciones de escenario no sobreviven a un cambio en la salida | Las entradas se repiten en bucle abierto: con la carcasa nueva, la salida desde parado cambia desde el paso 184 (2,9 m/s), el coche va 1 m desplazado a los 9–11 s y las mismas entradas lo sacan de la carretera. |
| La carcasa nueva alarga la diagonal en las horquillas lentas con la capa | `stage_roughness: criterion 2`, lazadas_irregular con el conductor de test: el episodio más largo con dos ruedas sin carga pasa a 412 pasos con la capa (269 sin ella); con A solo, 278 frente a 329. No son vuelos (dos ruedas en el aire: 7–15 pasos). |
| Los trompos de 3ª a 70 km/h levantan una rueda con el control apagado | Hacia atrás a 65 km/h tras 0,25 s de freno de mano: carga mínima 0 N en asfalto y en grava, con cualquier control (el criterio 5 no cuenta en los trompos). |
| La pendiente del giro semi-implícito con el factor de adherencia empeora los trompos | Si el término de la carcasa de ∂F_x/∂ω también se apaga deslizando, el trompo de 1ª a 13 km/h en grava pasa de 1,29 a 1,30 × y queda una pasada con 2 pasos nulos. Se queda con fade (como hoy). |

## Ediciones propuestas (las aplica el integrador)

- Ninguna mientras la tarea esté parada. Texto propuesto para la fila de `05` «Física del coche (carcasa)» (2026-10-05), para el consultor: «Sobre la velocidad de deformación de la huella, hasta 10 m/s de v_ref, **y solo en adherencia: el término se apaga entre ρ 1 y 2 (rampa lineal) y en el subpaso en que la huella se recorta**».

## Pide de lo compartido

- Nada. La pregunta para el consultor está en `mensajes/manejo-1-informe.md` §4.
