# E1-5 · `suelo-relieve`: tallar la carretera en la ladera

Carril **sim**. 14–26 h. **Riesgo alto: la más difícil de E1.** Depende de las tareas 6 y 7 **y del sí de Lucas en el hito 1**. Si en la copia principal no está `D:\Proyectos\RallyCoop\Rally\mensajes\respuestas\e1-hito-1.md`, no empieces. Antes, `e1-comun.md`, `docs/02` §6.6 y `mensajes/lote-12-respuesta-validador-geometria-3.md`.

## 1. Qué hace

Con el formato 3, el terreno junto a la carretera es el de `TerrainBase`, y la carretera lo corta: desmonte por arriba, terraplén por abajo, muro donde no cabe. Con los formatos 1 y 2, todo queda **bit a bit** como hoy.

## 2. Premisas, antes de programar

| Premisa | Si es falsa |
| --- | --- |
| La banda admite finales a 30 m sin romper los abanicos de las horquillas | Dos piezas: cuneta como hoy y talud aparte. Es una decisión tuya, con su motivo |
| La rejilla de 0,75 m sirve para la arista entre talud y terreno | Mide el escalón y propón |
| 15 km cargan en ≤ 5 s y caben. Referencia: 8 km de Córdoba, 2,3 s y 957 000 triángulos; 30 km sintéticos, 11,7 s y 71 MB | **Para:** habría que trocear la carga |

## 3. Reglas

- **Desde la cabeza de la cuneta,** un plano sube o baja con la pendiente de `TerrainBase::cut_slope` (tarea 7) hasta cortar el terreno: roca, hasta 75°; tierra, 1:1,5.
- **Tope:** 20 m de alto y 30 m de ancho. Si no llega, muro hasta 80° como hoy. Si tampoco, error con su `s`, y la semilla falla con `Ground`.
- **El talud no es un plano liso:** su cara admite relieve de baja frecuencia, el mismo para la física y el dibujo. Las vistas de referencia tienen paredes de roca con volumen. No lo dejes imposible por ahorrar vértices.
- **Entre dos pasadas próximas,** el eje medio, como hoy.
- **Más allá,** `TerrainBase::height` sin mezclas inventadas. La colisión, hasta ±60 m.
- **Más de una parte del tramo a la vez:** el orden de construcción depende solo del texto.

**El defecto heredado:** la banda rechaza curvas correctas cuando R menos el núcleo está entre unos 9,6 y 11,2 m, con arcos de radios distintos o ancho variable. En el formato 3 no puede pasar. Los formatos 1 y 2 conservan lo que cargan; lo que hoy rechazan puede pasar a cargar.

**Otro hallazgo del lote 12:** cuando `finish()` lleva un final al centro de un abanico, conserva el `end_u` y el `plane_gap` de antes. En `lazadas` les pasa a 18 de 156 lados, hasta 23 mm. En el formato 3 tienen que ser los del final nuevo; en los formatos 1 y 2 no se toca, porque son bits de tramos que ya cargan.

## 4. Criterios

| Criterio | Valor | Origen |
| --- | --- | --- |
| `lazadas`, `lazadas_irregular`, `sierra` y los casos A, B y B250 del lote 12 | Mismo hash de suelo | Regla |
| Huella, telemetría y grabaciones | Sin cambios | Regla |
| Semillas 1–100 en tierra, 15 km, válidas **con el suelo dentro** | ≥ 95 originales | Condición de Lucas |
| `mensajes/lote-12/soldadura-casos/barrido.cpp` (de la copia principal), en formato 3: aceptado por la capa 1 y rechazado por `build` | 0 de 1500 | Hoy, 218 |
| Escalón banda–rejilla, y la rejilla nunca por encima de la malla | ≤ 40 mm; 0 | `02` §6.6 |
| Paso de simulación, media | ≤ 0,5 ms | `03` |
| Reservas en el paso | 0 | Regla |
| El eje de las semillas válidas | El mismo que aprobó Lucas, bit a bit | Hito 1 |
| Carga de 15 km en el i3-8100 | ≤ 5 s en todas | `e1-comun` §6 |

Además, una pasada del piloto de pruebas (`tests/sim/common/stage_driver.h`) por las semillas 1, 2 y 3 en los dos sentidos, con topes de 60 y de 90 km/h (el piloto ya frena antes de las curvas por su cuenta): sin recolocaciones, sin despegues fuera de los saltos que da la velocidad de referencia y sin rueda en el aire por una costura.

**El piloto hoy solo sabe ir hacia delante:** apunta a `s + ahead`. Añádele el sentido: apuntar a `s − ahead`, rumbo del eje más 180°, `t` cambiada de signo y mirar las curvas hacia atrás. Empieza parado en la recta de meta. Si `StageRun` recoloca por ir al revés, mide sin él y dilo: la pasada de vuelta es de E9.

## 5. Tests

Ladera con desmonte y terraplén a la vez, pared que no llega (muro), horquilla apilada, vaguada, borde del terreno y mar al lado. Rompe el corte con el terreno: tiene que fallar el de la costura.

Dos que faltaban en el lote 12 (revisión R3 de Codex), en `tests/sim/test_stage_band.cpp`:
- C3 partido con `bank 0 5` y `pvi 86 0.086 0`: en el lado derecho de s = 66 m, `plane_gap` ≈ `end_y` − 0,741 m. Una pendiente del arcén anulada tiene que hacerlo fallar;
- cargar A, intentar el caso en que fallan los dos intentos sobre el mismo objeto, y comprobar que conserva la banda y el hash de A.

**Paradas:** la premisa de la carga; cambiar el suelo de un tramo que ya carga; o menos de 95 semillas tras dos enfoques. Un tope que no gusta es un aviso, no una parada.

## 6. No hagas

Ni objetos ni colores. No amplíes la franja de colisión. No toques el modelo del coche.
