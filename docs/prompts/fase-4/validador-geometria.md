# validador-geometria (lote 12, carril sim)

Del consultor, 2026-12-17. Base: `docs/02-arquitectura.md` §6.4 (capa 1) y §5–6 (formato `.stage`, `StageAxis`, `StageTrack::build`).

## Para qué

La capa 1 del validador de la fase 4 dice, en milisegundos, si un tramo es geométricamente posible. Hoy se escribe sobre el formato `.stage` que ya existe, para tenerla lista cuando el generador produzca tramos (lote 13).

## Rutas

`src/gen/**` y `tests/sim/**` (los tests de `src/gen` van ahí). `src/gen/` no existe todavía: `src/CMakeLists.txt` la incluye si tiene `CMakeLists.txt` (paso 1 del lote). Tú escribes `src/gen/CMakeLists.txt`, con la biblioteca `rally_gen`, que enlaza `rally_sim` y `rally_fp_strict` (los flags de coma flotante de la física, como en `src/sim/CMakeLists.txt`) y nunca raylib ni SDL, y la enlazas en `tests/sim/CMakeLists.txt`. Si hace falta un ejecutable de medida, en `tests/sim/`. Nada en `src/sim/` salvo lo imprescindible para leer el tramo. Si necesitas cambiar algo de `src/sim/`, dilo en el plan y que lo apruebe el revisor de diseño.

## Qué

Una función pura en `src/gen/` (por ejemplo, `gen::validate_geometry(const sim::StageAxis&, const GeometryLimits&) -> GeometryReport`) que **no lanza ni aborta**: devuelve la lista de fallos, cada uno con su tipo, la `s` (o el par de `s`) y la cifra.

1. **Autointersección:** ninguna parte de la calzada con arcenes se cruza con otra no consecutiva.
2. **Separación:** dos partes con |Δs| > 50 m están a más de `2 · (semiancho de calzada + arcén) + margen` (margen por defecto, 4 m) en todo su recorrido.
3. **Pendiente:** el valor absoluto de la pendiente no pasa de `max_grade` (por defecto 0,16, provisional hasta el banco del lote 12).
4. **Radios verticales:** el radio de las curvas verticales convexas y cóncavas no baja de sus mínimos (por defecto 150 m y 100 m, provisionales).

Los límites, en `GeometryLimits`, con sus valores provisionales comentados. El lote 13 los sustituye por el percentil 99 del banco de tramos.

Reglas de `src/gen`, como la física: matemática por `rmath`, sin `<random>`, sin `unordered_*`, sin reloj. El resultado no depende del orden de iteración: los fallos se dan ordenados por `s`.

## Criterios

1. `sierra` pasa las cuatro comprobaciones con los límites por defecto. Si no pasa alguna, se informa con su cifra. Puede que el límite provisional sea el que está mal: se dice, no se cambia el tramo.
2. `lazadas` falla la separación entre los brazos de las lazadas (s 730–858): según la cabecera del `.stage`, la distancia mínima entre puntos del eje con |Δs| > 50 m está entre 8 y 15 m, por debajo de `2 · (2,6 + arcén) + 4` m. El informe da los pares de `s` y la cifra.
3. Tramos sintéticos en los tests, uno por fallo, con su `s` esperada: un ocho (autointersección), una horquilla demasiado cerrada para la separación, una rampa del 20 % y una cresta de R 60 m.
4. Coste: menos de 50 ms para un tramo de 30 km en Release (el sintético de 30 km de `stage_track`), medido en un test o en un ejecutable de medida.
5. Huella, telemetría y `kSimVersion` sin cambios.
6. Fragmento en `docs/progreso/validador-geometria.md`, con la edición propuesta de `docs/02` §6.4.
