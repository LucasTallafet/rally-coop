# `manejo-3b`: tres modos de dirección para comparar, y ayudas por defecto

Carril: **plataforma**. 5–7 h. Riesgo medio. Antes, `docs/prompts/fase-2/comun.md`. `mensajes/` no viaja en git: léelo en la copia principal. Se puede empezar ya; los tests de §5.3 necesitan `manejo-3a` fusionada.

## 1. Por qué

Hoy el stick manda el ángulo de las ruedas **respecto al morro**. Eso falla de tres formas, y las tres salen en las pasadas de Lucas (`mensajes/codex/pruebas-12-02-resultado.md` y `-12-03-resultado.md`):

- **Al soltar en un derrape, las ruedas quedan rectas y el derrape sigue creciendo.** En un coche real girarían solas hacia donde va el coche. Pasó en 22 de los 58 derrapes de más de 35°.
- **Con giro hacia dentro y gas, el derrape no tiene límite.** Hay giro interior sostenido en 32 de esos 58.
- **Con el volante a tope, las delanteras pasan de su máximo agarre y el coche no gira.** Horquilla derecha de `004922`: falta giro y se sale recto.

Medido en llano con el coche nuevo, control bajo y ABS (gcc, `mensajes/manejo-2026-12-23/banco-direccion.cpp` y `banco-mano.cpp`):

| Prueba | Directa (hoy) | Autoalineada | Por deriva |
| --- | --- | --- | --- |
| Grava, 80 km/h: medio stick y gas 1 s, soltar y gas otro segundo. Deriva máxima · final | 48° · 48° | 25° · 7° | 13° · 1° |
| Lo mismo en tierra | 40° · 40° | 25° · 7° | 16° · 1° |
| Freno de mano y soltar: veces que el coche se endereza, de 108 casos. Grava · tierra · asfalto | 16 · 7 · 19 % | 65 · 53 · 50 % | 78 · 65 · 55 % |
| Stick a tope sin gas, 80 km/h, agarre lateral. Grava · tierra · asfalto | 0,74 · 0,74 · 0,95 g | 0,75 · 0,76 · 0,95 g | 0,79 · 0,83 · 1,10 g |
| Grava, 60 km/h, medio stick y gas 2 s: deriva y velocidad final | 44°, 61 km/h | 36°, 75 km/h | 11°, 92 km/h |

**Riesgo conocido del modo por deriva:** en una horquilla con freno de mano a 60 km/h, si no se suelta el stick, el coche rota más que hoy (85° de deriva frente a 49° en grava).

## 2. Qué hace

En `rally_loop`, una función pura sin memoria. `a` es el ángulo de la velocidad del centro del eje delantero respecto al morro, positivo a la derecha: `atan2(v_right + yaw_rate · d, v_forward)`, con `d` la distancia del centro de masas al eje delantero. `v = v_forward`.

`objetivo = clamp((stick · E(v) + f(v) · a) / max_steer, −1, 1)`

| Modo | `f` | `E` |
| --- | --- | --- |
| `directa` | 0 | `max_steer` |
| `autoalineada` | 0 hasta 5 m/s, 1 desde 8, lineal entre medias | `max_steer` |
| `por_deriva` | La misma | `max_steer` hasta 8 m/s, 14° desde 14 m/s, lineal entre medias |

- En `por_deriva`, el stick pide cuánto deslizan las delanteras respecto a su marcha; el giro de la curva lo pone `a`. Los 14° son el máximo agarre en grava y valen para todas las superficies: no los cambies al pasar de una a otra, porque se notaría como un tirón.
- **No es la ayuda de F6.** Aquella recorta y deja zona muerta, y Lucas la descartó. Esta reparte todo el recorrido del stick.
- Con `v` ≤ 5 m/s, marcha atrás y trompos, los tres modos son iguales.
- Vale para stick, teclado y ratón. La sensibilidad se aplica antes. No toca el bit de eje digital, los pedales ni los botones.

**Dónde:** en `DriveDemo::step`, antes de `world_.step`, **en cada paso** y con el estado del paso anterior de la simulación, nunca el interpolado. Así da lo mismo a 30 que a 144 fps.
**La grabación guarda el objetivo final.** Por eso no cambian la simulación, el formato, el protocolo ni la huella. **Al repetir una grabación (`draw_golden`) no se aplica otra vez.**

## 3. Ajuste

- `ajustes.txt` y perfiles: `direccion_modo = directa`, `autoalineada` o `por_deriva`. **Por defecto, `directa`** hasta que Lucas elija. Cuenta para «modificado» y para lo que no se guarda (`settings_for_saving`).
- `recording_settings_text` lleva la clave: sin ella no se puede deducir lo que pedía el stick.
- F3: stick pedido y objetivo final, uno al lado del otro. `aids_summary` dice el modo.
- Sin tecla nueva: se prueba con perfiles. El volante del interior ya sigue a la dirección aplicada: se verá girar solo.

## 4. Ayudas por defecto

En `PlayerSettings`: `abs = true` y `traction = Low`. La suspensión ya es media y la ayuda de F6 ya está desactivada. **No toques los valores por defecto de `sim::DriverAids`:** son los de los tests y las grabaciones antiguas. Quien ya tiene `ajustes.txt` conserva lo suyo. Lucas pidió en octubre arrancar sin ABS; los perfiles que ha elegido ahora lo llevan.

Cambian los tests de `test_player_settings.cpp` que fijan los valores de antes, y los de perfiles que partan de ellos.

## 5. Criterios

1. Función: signo a cada lado, igual a `directa` por debajo de 5 m/s y hacia atrás, tope en ± 1, y continua en 5, 8 y 14 m/s.
2. Con `directa`, la entrada que llega a la simulación es idéntica, bit a bit, a la de hoy.
3. Con la simulación, tramo llano de grava, `mid_awd_turbo.car`, control bajo y ABS, a 80 km/h: medio stick y gas a fondo 1 s, soltar el stick y gas otro segundo.
   - `directa`: |β| acaba por encima de 30°;
   - `autoalineada`: no pasa de 35° y acaba por debajo de 12°;
   - `por_deriva`: no pasa de 20° y acaba por debajo de 5°.
4. Con el mismo stick en cada paso, da lo mismo que el fotograma dure 1, 4 u 8 pasos.
5. Repetir una grabación hecha con `por_deriva` da el mismo hash final.
6. Mide e informa, sin umbral: en `lazadas_irregular`, recto a 80 km/h y con el stick centrado, cuánto se mueve el objetivo por los baches. No metas un filtro por tu cuenta.
7. Clave en `ajustes.txt` y en perfiles: leer, escribir, valor desconocido y repetida.

## 6. La prueba

En `mensajes/lote-<N>/perfiles/`, cinco perfiles completos (modelo: `mensajes/manejo-2026-12-23/perfiles/`), todos con `data/cars/mid_awd_turbo.car`, control bajo, ABS, suspensión media, secuencial, sensibilidad 60 y F6 desactivada:

1. `lazadas_irregular`, `directa`; 2. `lazadas_irregular`, `autoalineada`; 3. `lazadas_irregular`, `por_deriva`; 4. `sierra`, `autoalineada`; 5. `sierra`, `por_deriva`. En `sierra`, `directa` ya está jugada: es el perfil 06 del 23.

Preguntas para Lucas:
1. Al soltar el stick después del freno de mano, ¿podías prever cuánto iba a seguir girando el coche?
2. ¿En cuál te salen las horquillas?
3. ¿En cuál sientes que conduces tú, y en cuál que conduce el juego?

El resultado de `mensajes/codex/pruebas-12-04` puede quitar un modo antes de la prueba: míralo al preparar los perfiles.

**Paradas:** cambia la huella o un formato; los criterios 3 o 5 no se cumplen.
