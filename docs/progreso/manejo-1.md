# Fragmento `manejo-1` (lote 10, carril sim)

## Registro

| Fecha | Qué | Horas |
| --- | --- | --- |
| 2026-12-09 | Lote 10, `manejo-1` (sim): **lista con avisos**. Con las respuestas del consultor (`manejo-1-respuesta.md` y `manejo-1-respuesta-2.md`). **Parte 1**: el amortiguamiento de la carcasa solo en adherencia (rampa de ρ 1 a 2 y 0 en el subpaso recortado) y el control de tracción sin corte contra la marcha; los criterios 1–5 pasan como `CHECK`. **Parte 3**: la ayuda de dirección en 25–50 km/h con alivio por guiñada y freno de mano; P6 pasa (recorte 0,086, rueda interior 27,5°). **Parte 4**: las barras estabilizadoras dan en Jolt la rigidez del archivo (antes, ×7,7 delante y ×10,7 detrás con la media): 2,42 °/g con la media (antes 0,54), a ±1,7 % de la cuenta en los tres ajustes, y `mid_awd_turbo_alabeo_antes.car` para el A/B. **Parte 5**: test de las variantes del turbo y del alabeo. `stage_roughness: criterion 2` pasa tras la parte 4 (1 paso frente a 1 + 24). `kSimVersion` 9; huella, telemetría, reservas de Jolt (1980) y hashes de los tramos nuevos; `road_run`, `road_off`, `zone_lap` y `zone_lap_other_zone` regeneradas con su conductor en formato 6, `stage_lazadas` con su generador y el pie de `bench_lap` y `actions_v7` reescrito. Tres criterios de otras tareas que comparan con lazadas lisa, adaptados como aviso (informe §1). |  |

## Hallazgos

| Hallazgo | Detalle |
| --- | --- |
| Las barras estabilizadoras eran 7–11 veces más rígidas de lo que dice el archivo | Jolt pasa el impulso de la barra, K·Δx·dt, como sesgo de la parte blanda del muelle, que lo toma como velocidad: en equilibrio la barra efectiva es K·dt·(c + dt·k) (×7,69 delante y ×10,65 detrás con la suspensión media del coche de referencia, y distinto en cada ajuste). Desde manejo-1, `make_car_constraint` le pasa K / (dt·(c + dt·k)). Alabeo con la media: 0,54 → 2,42 °/g (`mid_awd_turbo`), 0,50 → 2,39 (`front_awd_turbo_5cyl`), 0,53 → 2,69 (`front_awd_turbo_groupa`), 0,55 → 2,50 (`front_rwd_na`). |
| Con las barras de verdad, lazadas lisa deja de vibrar | Con las barras de antes, el coche en lazadas sin capa tenía hasta un 8 % de pasos-rueda sin contacto en las rectas y un p99 del salto de carga de 188–632 N; con las de verdad, 0 % y 50–332 N. Los criterios que se fijaron como cociente frente a lazadas lisa (capa del lote 7, salidas 1a) quedan con un denominador mucho menor. |
| La carcasa que se descarga anula la fuerza a baja velocidad | Con la huella deslizando sin recorte (ρ ≈ 10) y v_ref de 3–5 m/s, cuando el deslizamiento baja, c·fade·du/dt (≈ +2600 N) anulaba la fuerza elástica (−2600 N) durante ~0,6 s. Es el mecanismo de los pasos nulos con el control apagado en 1ª desde parado (aviso 4 de `manejo-medida`): con el amortiguamiento solo en adherencia, de 71 y 93 pasos a 1 y 2. |
| Las grabaciones de escenario no sobreviven a un cambio en la salida | Las entradas se repiten en bucle abierto: con la carcasa nueva, la salida desde parado cambia desde el paso 184 (2,9 m/s) y las mismas entradas sacan el coche de la carretera. Se regeneran con su conductor conservando el formato de la guardada (`tests/sim/common/stored_recording.h`). |
| La pendiente del giro semi-implícito con el factor de adherencia empeora los trompos | Si el término de la carcasa de ∂F_x/∂ω también se apaga deslizando, el trompo de 1ª a 13 km/h en grava pasa de 1,29 a 1,30 × y queda una pasada con 2 pasos nulos. Se queda con fade. |
| El alivio por guiñada solo está a medias al entrar en la curva | Girando a fondo o en giro estable dentro de la banda, r sale saturado (r = 1). Con un golpe de volante parcial desde la recta, r está entre 0 y 1 durante 41 pasos en asfalto y 16 en grava. |

## Ediciones propuestas (las aplica el integrador)

**`docs/05-decisiones.md`** (las propone el carril; las decide el consultor):
- Fila «Física del coche (carcasa)» (2026-10-05), añadir al final del texto de la decisión: «… hasta 10 m/s de v_ref, **y solo en adherencia: el término se apaga entre ρ 1 y 2 (rampa lineal) y en el subpaso en que la huella se recorta** (manejo-1, 2026-12-09)».
- Fila «Dirección» (línea 72), cambiar la banda de la ayuda: «la ayuda actúa entre **25 y 50 km/h**; dentro de la banda, la fracción de la mezcla de cada lado es (1 − r)·t + r·t⁴, con r = max(clamp(2·guiñada·v/(μ_pico·g), 0, 1), freno de mano) (manejo-1, 2026-12-09)».
- Control de tracción: «el control no corta con la rueda girando contra la marcha (|v| > 0,1 m/s en sentido contrario) (manejo-1, 2026-12-09)».

**`docs/02-arquitectura.md`**, sección del coche (suspensión), añadir: «Barras estabilizadoras: Jolt aplica la barra como sesgo de la parte blanda del muelle, y la barra efectiva es K·dt·(c + dt·k). `make_car_constraint` le pasa K / (dt·(c + dt·k)) por eje, con el k y el c del ajuste, para que la efectiva sea la K del archivo (manejo-1)».

**`docs/07-entorno-y-portabilidad.md`**: actualizar los valores de referencia: huella `0x2a201e3ead15195e`, reservas de Jolt 1980, telemetría `0x4d2a66ced660c5ad`, `kSimVersion` 9.

**`docs/08-bitacora-de-desarrollo.md`**, entrada nueva «Lote 10, manejo-1: las barras de Jolt»: «Las barras estabilizadoras llevaban desde la 2.4 una rigidez 7–11 veces mayor que la del archivo, porque Jolt aplica el impulso de la barra como sesgo de la velocidad del muelle. El coche apenas balanceaba (0,54 °/g) y, en lazadas lisa, vibraba hasta despegar ruedas. Con la corrección, 2,42 °/g; `mid_awd_turbo_alabeo_antes.car` guarda el alabeo de antes para el A/B».

## Pide de lo compartido

- **Plataforma:** regenerar la captura dorada `carretera.png` (es el paso 9300 de `road_run`, que cambia con la física 9; `manejo-1-respuesta-2.md` §1).
- **Consultor:** decidir sobre los tres criterios adaptados (informe §1, avisos 1–3).
