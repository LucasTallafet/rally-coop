# `manejo-3a`: el coche que eligió Lucas

Carril: **sim**. 2–3 h. Riesgo bajo: solo datos y tests. Antes, `docs/prompts/fase-2/comun.md`. Va **antes** de E1-1.

## 1. Por qué

Prueba de Lucas del 2026-12-23, con seis perfiles que fijaban todos los ajustes: los dos mejores fueron el 04 y el 03. El coche base pasa a ser el del 04.

## 2. Qué cambia

`data/cars/mid_awd_turbo.car`, cuatro valores:

| Clave | Hoy | Nuevo |
| --- | --- | --- |
| `[tire.asphalt] mu_peak` | 1,10 | 1,25 |
| `[tire.dirt] mu_peak` | 0,80 | 0,90 |
| `[tire.gravel] mu_peak` | 0,72 | 0,85 |
| `[engine] torque_scale` | 1,0 | 0,75 |

- Los comentarios de esas claves y los que dicen 350 CV o 257 kW se ponen al día: con 0,75 son unos 193 kW (262 CV) a 7840 rpm. Es una decisión de manejo, no un dato del coche real.
- Antes de tocarlo, copia el de hoy a `data/cars/mid_awd_turbo_lote12.car`, con una cabecera que diga qué es, como en `mid_awd_turbo_lote10.car`. Es el A/B.
- Nieve y arena no se tocan: Lucas no las ha probado con este coche.
- **La velocidad de referencia sigue con su μ de 0,72** (`ReferenceCar`): de ella salen notas, tiempos y criterios del generador. Propón en `docs/02` que ese valor ya no es el del coche del juego y corrige el comentario de `reference_speed.h`. Ni una cifra: el suelo irregular de los tramos también depende de ella.

**No cambian:** `tests/data/cars/reference.car`, los otros tres coches del juego, `src/`, la huella, la telemetría, `kSimVersion` ni las grabaciones. Si alguno cambia, para.

## 3. Tests que fallarán

El consultor ha compilado con gcc `test_aids`, `test_car`, `test_drivetrain` y `test_handling` con el coche nuevo. Fallan tres casos, todos de `test_drivetrain.cpp`:

1. **«peaks at 257 kW».** El mismo test comprueba 257 kW ± 3 % en `mid_awd_turbo_lote12` y 193 kW ± 3 % en `mid_awd_turbo`; las rpm, igual.
2. **«the manejo-1 car variants…».** `mid_awd_turbo_lote12` toma las cuatro claves que hoy tiene `mid_awd_turbo`. La fila de `mid_awd_turbo` añade `torque_scale` y `mu_peak` tres veces, porque el test cuenta líneas.
3. **«in a drift the automatic holds the upshift».** El guion (grava, 2ª, 65 km/h, 60 % de gas, volante a tope) ya no hace derrapar al coche: |β| se queda en 9,7°, y era el objetivo. **La parada que dice su comentario queda resuelta aquí:** `reference.car` sigue con el 60 % y `mid_awd_turbo` pasa al **80 %**, con los mismos CHECK. Con gcc espera los 180 pasos completos, cambia y no toca el limitador. Si con MSVC no llega a la espera completa, busca el gas entre 0,70 y 0,90 y deja escrito cuál; los CHECK no se relajan.

`hairpin_measure` y `handling_measure` son mediciones: míralas si comprueban algo. Los de `tests/platform/` no los he podido compilar. Los que leen este coche miran geometría y rutas, así que no deberían moverse. Si falla uno por otra cosa, para.

## 4. Informe

Una tabla con el coche de hoy y el nuevo: 0–100 y 100–0 en asfalto, tierra y grava, con control bajo y ABS, en llano. Orientación del consultor, con gcc: en grava, 0–100 de 4,7 a unos 4,75 s y 100–0 de 56 a 47 m; en asfalto, 100–0 de 37 a 34 m.

**Paradas:** cambia la huella, la telemetría o una grabación; un CHECK de los de §3 no se puede cumplir sin relajarlo.
