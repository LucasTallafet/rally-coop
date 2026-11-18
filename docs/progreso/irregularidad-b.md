## Fila del registro

| Fecha | Fase | Horas | Qué se hizo | Siguiente paso |
| --- | --- | --- | --- | --- |
| 2026-11-18 | 3 | | **Lote 8, `irregularidad-b`.** Parte B de la capa de irregularidad en `sim/stage_roughness` (todo por h, la malla no cambia): banda media de 8–20 m con una ganancia local g(s) para que la ondulación más la banda cumplan \|z''\|·v_ref² ≤ 0,5 g (con las derivadas de g, y la cresta: 0,95 g − κ_v·v_ref²); baches sueltos (1 − x²)² de 0,6–2 × 0,5–1,5 m, 60 % hoyos y 70 % en una rodada, con el hondo limitado por la transferencia de la referencia, la banda y la tabla de lavar del sitio, y ninguno en el aterrizaje de los saltos; roderas con caballón, apagadas en las curvas de R < 30 y en asfalto; tabla de lavar en las frenadas del perfil en grava y tierra, apagada entre 45 y 60 Hz de v_ref/λ. Formato 2 con cuatro líneas opcionales (`band`, `washboard`, `bumps`, `ruts`); sin ellas, el tramo del lote 7 bit a bit (suelo `0x02a6755fb2bab28c`, pasada `0x3f7fa54fb79fa258`). La misma función para la rueda y el dibujo: `stage_rough_frame` + `stage_rough_height` / `stage_rough_parts`. `lazadas_irregular`: banda 0,08 m, baches 3–8 cm a 4 por 100 m, roderas 2–4 cm, tabla de lavar 1,5 cm a 0,4–0,8 m; vibración sobre 1 Hz a 0,8·v_ref, grava **1,65 m/s²** (sin la capa 0,40; capa del lote 7 0,44) y mal estado **1,40** (pedido 3–5: aviso); sin vuelos falsos; compresión sobre un bache ≤ 0,151 m. RESUMEN_CIFRAS | `irregularidad-b-dibujo` (usa la interfaz) y `marcha-atras` (kSimVersion) |

## Hallazgos

| Fecha | Prueba | Resultado | Decisión afectada |
| --- | --- | --- | --- |
| 2026-11-18 | `irregularidad-b`: vibración vertical sobre 1 Hz (método del consultor) en `lazadas_irregular` a 0,8·v_ref, cada componente sola | Grava (s 0–640) / mal estado (s 1040–1400): sin capa 0,40 / 0,32 m/s²; capa del lote 7 0,44 / 0,89; solo banda 1,58 / 1,36; solo baches 0,45 / 1,01; solo roderas 0,45 / 1,05; solo tabla de lavar 0,45 / 0,89; todo 1,65 / 1,40. Con el conductor de test (60 km/h): todo 0,90 / 0,66 | Revisión de la tarea, cambio 2 (solo empuja el muelle): lo corto casi no cuenta en la mediana; la vibración es la banda |
| 2026-11-18 | `irregularidad-b`: el mal estado y el límite a_v | Con \|z''\|·v_ref² ≤ a_v la aceleración de la carretera tiene tope, y en la recta de meta v_ref es de 29–40 m/s: la ganancia de la banda baja a 0,08–0,4. Mal estado 1,40 m/s² con a_v = 0,5 g; 1,54 con 0,75 g y 1,81 con 1 g (y entonces la compresión llega a 0,207 m, el tope). Ni con 1 g se llega a 3–5. Los baches (4 → 12 por 100 m) no cambian la mediana | `05`, «Capa de irregularidad, parte B»: con un a_v único, el mal estado no puede vibrar el doble que la grava a más velocidad. Pregunta al consultor (informe) |
| 2026-11-18 | `irregularidad-b`: «apoyada» por la carga | La carga de la telemetría (λ del muelle / dt) llega a 0 en el 20–40 % de los pasos con alguna rueda en las rectas de `lazadas` **sin la capa**, a 16 m/s (balanceo de 0 a 6 kN con la compresión casi quieta), y en las horquillas el coche queda sobre una diagonal (FL y RR con carga 0 y contacto 1) durante 1,4 s a 3,5 m/s. Con «sin carga» como «sin apoyo», casi no quedan ventanas limpias de 1 s | Criterio 2 y ventanas del criterio 1: se miden por `contact`; la carga, como relación con la misma pasada sin la capa. Para la 2.10 (el modelo de suspensión y la carga que ve el neumático) |
| 2026-11-18 | `irregularidad-b`: la pasada guionizada a v_ref | Con `StageDriver` y `lateral` 100, a 0,9·v_ref se sale en la R 100 (s 1022) y en la frenada tras la meta; a 0,85 completa (1,84 m/s² en la grava); a 0,8, con margen (1,65) | La banda del criterio 1 se comprueba a 0,8·v_ref (decisión provisional del carril) |

## Ediciones de `docs/02`, `07` y `08`

### `docs/02-arquitectura.md` §6.1, al final del párrafo que empieza por «`stage_text_without_irregularity(texto)` da el mismo tramo sin la sección»

Añadir, tras ese párrafo:

> **Parte B (lote 8): lo que nota la rueda.** Cuatro líneas más, opcionales y como mucho una vez cada una, en `[irregularity]`:
>
> ```text
> band      <A m> <λmin> <λmax>   # banda media (8–20 m), por h
> washboard <A m> <λmin> <λmax>   # tabla de lavar (0,3 ≤ λmin ≤ λmax ≤ 2 m), en las frenadas
> bumps     <hmin> <hmax> <n>     # baches sueltos: hondo o alto (m, ≤ 0,15) y cuántos por 100 m (≤ 30)
> ruts      <hmin> <hmax>         # roderas: hondo (m, ≤ 0,10)
> ```
>
> Un tramo sin ninguna se lee, se valida y se construye como antes, bit a bit; `StageAxis::hash()` solo las añade si están. Todo va por h, como el microrrelieve (`sim/stage_roughness.h`): la malla no cambia. Flujos de `Pcg32`: 7 la banda, 8 los baches, 9 las roderas, 10 la tabla de lavar. Las tablas por s van en la rejilla de 1 m de la velocidad de referencia (§6.7), que el tramo solo construye si hay parte B.
> - **Banda media:** 4 ondas como las de §6.1 (a ∝ λ), por σ(s) y por una ganancia local g(s) en una rejilla de 10 m con paso suave: en cada muestra, g ≤ (L − z_o''·signo(b))/\|b\| con L = 0,92·a_eff/v_ref², b la banda sin ganancia y a_eff = min(0,5 g, 0,95 g − κ_v·v_ref²); el menor en ±10 m, pendiente ≤ 0,01/m y, como g' y g'' también curvan, se bajan los puntos donde la suma pasa del 98 % del límite. En todo el núcleo, con la franja de mezcla en el borde exterior del arcén.
> - **Baches:** proceso de Poisson de n·σ_max por 100 m aceptado con σ(s)/σ_max, en [0, L]; ninguno en [s_inicio − 10, s_fin + 40] de cada salto. Forma d·(1 − u²)²·(1 − w²)², ℓ de 0,6 a 2 m, ancho de 0,5 a 1,5 m. Hondo U[hmin, hmax]·σ, 60 % hoyos, con tope 0,083 − 0,0039·a_ref − (σ·g·A_banda + tabla de lavar) m: el recorrido que queda en equilibrio menos 2 cm de margen, menos lo que baja el morro con la aceleración de la referencia en el sitio (√(a_lat² + a_long²) del perfil) y lo que sube debajo a la vez. El 70 % en una rodada (centro real ± 0,715 m ± 0,25 m), los demás en cualquier sitio de la calzada.
> - **Roderas:** −D·c((\|w\| − 0,715)/0,30) + 0,3·D·c(w/0,35), w = t − centro real, c(x) = (1 − x²)². D = (hmin + (hmax − hmin)·q(s))·σ·G·S, con q de dos ondas lentas (40–120 m), G el apagado de las curvas de R < 30 y S = 0 en asfalto (rampa de ±5 m en cada cambio de superficie).
> - **Tabla de lavar:** dos ondas iguales, una en cada mitad de [λmin, λmax], uniformes a lo ancho de la calzada. Envolvente: donde el límite activo del perfil es la frenada, en grava o tierra, media móvil de ±4 m, por σ; cada onda se apaga entre 45 y 60 Hz de v_ref/λ (a 240 Hz, ≥ 4 muestras por ciclo).
> - **Validación:** con la parte B, el límite de la ondulación pasa a ser \|z_o'' + z_b''\|·v_ref² × 1,02 ≤ 0,5 g (`kStageVerticalAccelLimit`), y no 0,0033 m⁻¹: «s = …: la ondulación y la banda media dan … m/s² a v_ref … y el límite es 4.91 m/s²: baja 'height' o 'band', o alarga su onda». Sin parte B, el de siempre.
> - **La rueda y el dibujo:** `stage_rough_frame(track, marco del microrrelieve)` una vez por rueda y paso, y `stage_rough_height(track, marco, s, t)` en cada muestra de la huella (`stage_rough_parts` da además la banda, la tabla de lavar, el caballón, las rodadas y los baches por separado, para el dibujo). Sin Jolt ni `SimWorld` en la firma, sin reservas y sin estado. `CarWheelTester` no la llama si el tramo no tiene parte B. `WheelTelemetry::h` lleva la suma.

### `docs/08-bitacora-de-desarrollo.md`, al final de la bitácora del lote 8

> **2026-11-18, `irregularidad-b`.** La carretera de tierra que «se siente» sale casi entera de la banda media de 8–20 m: en este modelo la carretera solo empuja por el muelle (sin masa no suspendida y con el amortiguador sobre la carrocería), así que lo corto —baches, tabla de lavar, roderas— llega a la rueda y al neumático pero casi no mueve la carrocería por encima de 1 Hz. Y el límite por la aceleración vertical a v_ref pone un tope a esa banda que no depende de la velocidad: el mal estado, más rápido, no puede vibrar el doble que la grava. Si se quiere, hay dos caminos: un a_v propio del mal estado, o masa no suspendida (2.10), que haría que lo corto sí se notara.

## Pide de lo compartido

- Al consultor: el mal estado no llega a 3–5 m/s² con a_v = 0,5 g (1,40); ni con 1 g (1,81). ¿Un a_v mayor solo donde la escala pasa de 1, o se acepta la cifra hasta la 2.10?
- Al consultor: la definición de «apoyada» por la carga (revisión de la tarea, cambio 4) deja fuera casi todas las ventanas también sin la capa (hallazgo 3). El carril mide con `contact` y deja la carga como relación. ¿Vale?
