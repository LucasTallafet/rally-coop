# manejo-2 (lote 11, carril sim)

Del consultor, 2026-12-16. Fuentes: `mensajes/lote-10-cierre-consultor.md` §2 (H1–H4), `mensajes/lote-10/prueba.md` (P1–P5), `mensajes/lote-10/manejo-medida-respuesta.md` y el informe de `manejo-1`.

## Qué pide Lucas (prueba del lote 10)

- Alabeo: «se siente mejor antes, el nuevo es demasiado brusco».
- Coche «algo pesado, falta agilidad»; la trasera sale con facilidad a la salida de la curva.
- Turbo a 3000 rpm («el más estable»). Confirmado.
- En la horquilla de R 17 sale mejor **sin** la ayuda de dirección (también pasó en el lote 9).
- El control de tracción quita algo de empuje en «alto» (grava y asfalto) y en «bajo» sobre grava.

## Rutas

Solo las del carril sim: `src/sim/**`, `data/cars/**`, `tests/sim/**`, `tests/data/cars/**`, y `tests/data/recordings/**` para reescribirlas. Las herramientas de medida que ya existen se usan; si hace falta una nueva y vive en `tools/`, no es tuya: mide con un test o un ejecutable de `tests/sim/`.

## Parte 0: medida (sin cambios, en el informe)

Con las grabaciones del 2026-12-16 (`build/windows-release/src/Release/grabaciones/`; `perfiles.csv` dice qué perfil es cada una) y con los arneses de `manejo-medida`:

1. **01 frente a 02** (zona, asfalto): pico de alabeo, pico de velocidad de alabeo, reparto delantero de la transferencia lateral en régimen y en transitorio (0,2–0,5 s tras invertir el volante), sobrepaso de la guiñada.
2. **06 frente a 07** (horquilla de R 17): ángulo pedido frente a aplicado, velocidad de salida y tiempo, con y sin freno de mano.
3. **08–13:** tiempo de 0 a 30 km/h frente a «no», y la fracción del tiempo con el control cortando.

Tabla en el informe. Si una cifra contradice la hipótesis de su parte, esa parte se informa y se deja como está (no es parada).

## Parte 1: turbo

`mid_awd_turbo.car`: `threshold_rpm = 3000` y `full_rpm = 4500`, con el comentario de origen (lote 10, perfil 04). Antes, `mid_awd_turbo_lote10.car` = copia exacta del base del lote 10, con un comentario en la cabecera (para el A/B de la prueba). `mid_awd_turbo_umbral3000.car` se borra si nada lo usa; si lo usa un test, ese test pasa al base.

## Parte 2: alabeo y trasera

En `mid_awd_turbo.car`, las barras:

1. Alabeo total con la suspensión media: **0,54 °/g ± 10 %** (el de antes; `mid_awd_turbo_alabeo_antes.car` da 0,538).
2. Reparto delantero de la transferencia lateral en régimen: **0,50–0,55** (hoy 0,484; más delante = menos sobreviraje a la salida).
3. Con un guion de salida de curva en grava (2ª o 3ª, gas a fondo desde el vértice), el pico del ángulo de deriva del coche es **menor** que con `mid_awd_turbo_lote10.car` y con `mid_awd_turbo_alabeo_antes.car`.
4. Respuesta a un escalón de volante a 60 km/h en asfalto: el tiempo hasta el 63 % de la guiñada estable **no es mayor** que con `mid_awd_turbo_lote10.car` («pesado»).
5. La prueba de derrape sigue pasando. **Si falla: parada.**

Se ajustan las barras (delante y detrás). Si con las barras no se cumplen 2 y 3 a la vez, se puede tocar el amortiguador de rebote de cada eje dentro de ±20 %. Nada más del coche.

`mid_awd_turbo_alabeo_antes.car` se queda.

## Parte 3: ayuda de dirección en la horquilla

Casos de `rally_hairpin_measure` como los de Lucas: 2ª, con y sin freno de mano, en la horquilla de R 17 de `sierra`.

1. Con la ayuda: tiempo de la horquilla **≤ 1,02 veces** el tiempo sin ella, y velocidad de salida **≥ 0,98 veces**.
2. Por encima de 50 km/h, los casos de `manejo-1` dan lo mismo que hoy.
3. Se respeta la fila «Dirección» de `05`: limita al ángulo de máximo agarre, solo hacia el centro, nunca gira más de lo pedido, sin límite en contravolante. Dentro de eso, el método es libre (la banda, el peso de la rotación, el freno de mano).

Si 1 no se cumple sin salir de 3, se informa con las cifras y la ayuda se queda como en el lote 10.

## Parte 4: control de tracción

Arnés de salida desde parado en 1ª, en marcha atrás y tras un trompo (freno de mano y gas):

1. «Bajo» en grava: tiempo de 0 a 30 km/h **≤ 1,05 veces** el de «no».
2. «Alto», en grava y en asfalto: **≤ 1,15 veces** el de «no».
3. El control sigue sirviendo: deslizamiento medio de las ruedas motrices en los 2 primeros segundos **menor** que con «no», en los dos niveles.
4. Sigue sin cortar contra la marcha (`manejo-1`).

## Parte 5: pendiente del lote 10

Comentario en el test de `stage_world` sobre el origen de la base de la versión 8: lote 10, `manejo-1`, y la cifra (`manejo-1-respuesta-3.md` §1.1).

## Cierre

- Un commit por parte. `kSimVersion` 9 → 10, la huella y las grabaciones de `tests/data/recordings/`, una sola vez, en el último commit, que lo dice en su mensaje. Las grabaciones se reescriben con la herramienta de `grabaciones-v9`, sin cambiar de formato.
- Test de reproducibilidad en el resumen.
- Todos los tests en verde en Release y en Debug. Si falla uno de otro carril, se dice en el informe con su cifra y el director lo pasa como arreglo: no para esta tarea.
- Fragmento en `docs/progreso/manejo-2.md`, con las filas de `05` propuestas: alabeo, ayuda de dirección y control de tracción, con fecha y motivo.
