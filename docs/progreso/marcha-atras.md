## Fila del registro

| Fecha | Fase | Horas | Qué se hizo | Siguiente paso |
| --- | --- | --- | --- | --- |
| 2026-11-25 | 3 | | **Lote 8, `marcha-atras`.** Parte 0: el test de coste de `stage_track` pasa de 2 / 6 µs absolutos a un cociente frente al bucle de `pose()` + seno/coseno del propio test, medido en trozos emparejados de 1000 pasos (3 veces cada uno desde el mismo estado, el mínimo), con límites 13 en carretera y 58 fuera (el peor de 25 pasadas × 1,5: 8,08–8,48 y 35,9–38,4, con el equipo libre, con una compilación de Debug y con los 4 núcleos ocupados; 0,70–0,72 y 3,15–3,27 µs). Parte 1: N → R en los dos modos y 1ª → N en automático por debajo de 6 km/h (`kReverseEngageSpeed`, \|v\| del cuerpo, hacia delante o hacia atrás) en lugar de 2; `GearboxInput::body_speed` (infinito por defecto); `kGearStopSpeed` se queda en 2 km/h para las acciones. Criterios: 5,9 → R y 6,1 → N con la caja sola y con el coche entero (pulsa a 5,898 y 6,099 km/h), en los dos modos y sentidos; 1ª → N automática a 5,9 sí y a 6,1 no; secuencial sin límite. Premisas con los cinco coches: ω_e ≥ 1000 rpm, nunca sobre el limitador, sin NaN, el embrague dentro de su capacidad, LCP sin fallos; gas 0: no va hacia atrás y se para en 11,5 s (grava 3,9 s); a fondo: parado en 0,54–0,75 s y hacia atrás en 0,60–0,85 s. Huella `0x66c9e3a86632750e`, reservas 1990 y telemetría `0xfe3c612ddcaa6805` sin cambios. `kSimVersion` 6 → 7: la sesión `docs/manejo/sesiones/2026-10-14/20261014-165348.rrec` ya no da su hash (paso 20226, 1ª → N en automático a 5,697 km/h; consultor, opción A, y arreglo `marcha-atras-sesion`); las 7 grabaciones de `tests/data/recordings/` solo cambian el byte de la versión. Paso de `bench_lap`: 0,0387 ms. Sin validar a ojo | `limpieza` o su arreglo (el texto de «Bajar marcha») y `tc-baja-velocidad` (lote 9) |

## Hallazgos

| Fecha | Prueba | Resultado | Decisión afectada |
| --- | --- | --- | --- |
| 2026-11-24 | `marcha-atras`, Parte 0: el coste del seguimiento con otra carga en el PC | Con bloques de 100 000 pasos y los 4 núcleos ocupados, el paso fuera de la carretera pasa de 3,2 a 6,3 µs y la referencia (bloques de 8 ms) no se mueve: el cociente sube de 37 a 74. Con trozos de 1000 pasos (0,1 ms la referencia, 0,7–3 ms el paso) repetidos 3 veces, el peor es 38,1. Con trozos largos el paso casi nunca se libra de perder el turno; la referencia, que dura poco, sí | Lección «los umbrales de rendimiento se comparan con una referencia medida en la misma pasada»: además, a la misma escala de tiempo |
| 2026-11-24 | `marcha-atras`: la sesión `20261014-165348.rrec` con el umbral nuevo | Paso 20226 (84,275 s): Lucas pulsa bajar en 1ª, en automático, a 5,697 km/h (4,26 hacia delante). Con 2 km/h seguía en 1ª; con 6, a N, y la pasada diverge (hash `0xab1f6c5f0af5fd24` → `0x3a39935d3662ce97`). Las otras 5 sesiones no tienen pulsaciones entre 2 y 6 km/h | `05`, 2026-11-24 (la fila del consultor): con `kSimVersion` 7 esa sesión ya no se reproduce |
| 2026-11-24 | `marcha-atras`: control de tracción y embrague soltado con el motor arriba a baja velocidad | Con el control en alto o en bajo, el gas mantenido en N y R engranada rodando hacia delante a 4–6 km/h, el coche se queda 15 s casi quieto (a 5,9 km/h sigue a 0,13 m/s hacia delante; a 5 y 4, a −0,13 y −0,43 m/s): las 4 ruedas giran hacia atrás con 5,4–5,7 m/s de deslizamiento, el control corta el motor a 2260–2780 rpm y la fuerza longitudinal media del neumático es 0 (la «pura», −2220 N). **Ya pasa hoy en 1ª:** rodando hacia atrás a 5,9 km/h en N, gas mantenido y subir a 1ª, el coche se queda a −0,05 m/s 15 s; a 1,9 km/h solo llega a 1,13 m/s en 15 s. Con el control apagado, nada de esto (va hacia atrás en 0,32 s) | Tarea `tc-baja-velocidad` (lote 9, consultor). La marcha atrás a 6 km/h se prueba con el control apagado |

## Ediciones de `docs/02`, `07` y `08`

### `docs/02-arquitectura.md`, lista del coche, al final de la viñeta «**Transmisión:**» (la que acaba en «… (`sim/car_controller.h`).»)

Añadir, tras ese punto:

> Caja R – N – 1ª … 5ª en los dos modos: bajar de N a R y, en automático, de 1ª a N, solo con \|v\| del cuerpo < 6 km/h (`kReverseEngageSpeed`, `sim/drivetrain.h`), hacia delante o hacia atrás; `update_gearbox` recibe ese módulo en `GearboxInput::body_speed` (infinito por defecto: en marcha). Rodando hacia delante, el embrague en arranque patina y frena el coche; al ralentí no muerde y el coche sigue rodando como en N. `kGearStopSpeed` (2 km/h) queda solo para el `car = stopped` de las acciones (`src/game`).

### `docs/08-bitacora-de-desarrollo.md`, al final de la bitácora del lote 8

> **`marcha-atras` (2026-11-24).** El test de coste del seguimiento fallaba con otra copia compilando: pasó a un cociente frente a la carga del propio test, pero la primera versión (bloques largos alternos) también fallaba con los núcleos ocupados, porque la referencia, de 8 ms, cabía en un turno del planificador y el paso, de 100–300 ms, no. Lección: la referencia se mide a la misma escala de tiempo que lo medido (trozos de 1000 pasos emparejados, con el mínimo de 3). La marcha atrás a 6 km/h cambió una sola de las 6 sesiones de Lucas, justo por el gesto que la motivó (1ª → N a 5,7 km/h): se aceptó con `kSimVersion` 7 y la grabación no se reescribe. Al medir el control de tracción en R salió un fallo de antes: con el control encendido y el motor arriba, soltar el embrague a baja velocidad deja el coche casi quieto (lote 9, `tc-baja-velocidad`).

## Lo que pido de lo compartido

- **El texto de «Bajar marcha»** (`src/platform/drive_keys.cpp:60-62`, y `docs/teclas.md` regenerado): lo hace un arreglo de plataforma (director). Texto propuesto en `mensajes/marcha-atras-informe.md`.
- **La fila de `05`** del consultor (2026-11-24, «Grabaciones de Lucas y `kSimVersion` (marcha atrás)»): la aplica el integrador en el commit de documentos.
