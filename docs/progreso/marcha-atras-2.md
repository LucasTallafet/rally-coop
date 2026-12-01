# `marcha-atras-2` (lote 9, carril sim)

## Registro de sesiones

| Fecha | Fase | Horas | Qué se hizo | Siguiente paso |
| --- | --- | --- | --- | --- |
| 2026-11-28 | 3 · lote 9 `marcha-atras-2` | | **Parte 1 (diagnóstico) y parte 3 (umbral); la parte 2 pasa a la 2.10** (consultor, opción 2). Diagnóstico del control de tracción a baja velocidad: la causa es un ciclo de periodo 2 del amortiguamiento de la carcasa del neumático, no el control (hallazgo abajo); test `traction control diagnosis` (solo informa; `RALLY_WRITE_TC_LOG` escribe el registro paso a paso). Umbral de N → R (los dos modos) y de 1ª → N (automático) de 6 a 14 km/h (`kReverseEngageSpeed`). Criterio 4: 13,9 → R y 14,1 → N con la caja sola (tres sentidos, dos modos, y 14,0 no) y con el coche entero; 1ª → N a 13,9 sí y a 14,1 no, en los dos sentidos. Premisas con los cinco coches a 5,9, 10 y 13,9 km/h, hacia delante y hacia atrás, con gas 0, desde que se pulsa y mantenido, y con el embrague cerrado a 13,9 (salida a 20,9 km/h): ω_e > 0 y nunca sobre el limitador, sin NaN, embrague dentro de su capacidad, LCP sin fallos y ninguna rueda sin carga mientras frena; con gas 0 se para (27 s desde 13,9 km/h en asfalto). Control apagado, R a 13,9 km/h hacia delante: parado en 0,52–1,32 s y hacia atrás en 0,58–1,46 s; deceleración máxima 0,39–0,99 × la de la frenada a fondo desde 13,9 km/h (límite 1,10); embrague en su capacidad con el gas mantenido. `kSimVersion` 7 → 8; las 7 grabaciones de `tests/data/recordings/` solo cambian el byte de la versión. Huella `0x66c9e3a86632750e`, reservas 1990 y telemetría `0xfe3c612ddcaa6805` sin cambios; ninguna de las 62 grabaciones (55 sesiones y 7 de test) cambia su hash. Tests 986 → 988 en Release (el diagnóstico y la medida a 14 km/h). Paso de `bench_lap`: 0,042 ms (con otra compilación en marcha). Sin validar a ojo; Lucas prueba los 14 km/h con el control de tracción apagado | La 2.10: el ciclo de la carcasa (con `diagnostico-manejo`) |

## Hallazgos de las pruebas

| Fecha | Prueba | Resultado | Decisión afectada |
| --- | --- | --- | --- |
| 2026-11-28 | `marcha-atras-2`: control de tracción, R a 5,9 km/h hacia delante y 1ª a 5,9 hacia atrás con gas | **Neumático: ciclo de periodo 2 en el amortiguamiento de la carcasa.** Con el coche casi parado y la rueda deslizando entre 0 y 10 m/s con la huella recortada, F_x salta entre ±D en subpasos alternos (±2697,5 N) y su media es 0: el recorte ρ_max depende de ω (por el `fade`) y el amortiguamiento c·fade·Δu/h actúa sobre el cambio de u que produce el propio recorte (ganancia de lazo ~3 por subpaso). Sin control de tracción, dura hasta 2,5 s con gas parcial; con el control encendido, la rueda queda atrapada (coche a 0,13 m/s durante 15 s). Prototipo A (sin amortiguamiento en el subpaso en que la huella se recorta): quita las trampas y cambia la huella, la telemetría y 25 de 62 grabaciones. Prototipo B (sin corte en contra de la marcha): deja trampas y crea otra | Se arregla en la 2.10, junto con `diagnostico-manejo`, con una sola subida de la huella (consultor, 2026-11-28). La marcha atrás a 14 km/h se prueba con el control apagado |

## Ediciones de `docs/02`, `07` y `08`

Ninguna: el control de tracción no cambia (`docs/02:123` sigue valiendo) y el umbral no está en `02`.

## Pide de lo compartido

- **`ajustes-plataforma` (plataforma):** el texto de «Bajar marcha», `src/platform/drive_keys.cpp:61-62`, con «14 km/h» en lugar de «6 km/h» las dos veces:
  `"caja R, N, 1 a 5: de 1 a N (en automático, solo muy despacio: menos de 14 km/h) y de N a "` / `"R por debajo de 14 km/h, hacia delante o hacia atrás; en secuencial, una marcha (no si "`. Y `docs/teclas.md:17`, la tabla que imprime su test, con el mismo cambio.
- **Integrador (con el consultor):** las ediciones de `docs/01-diseno-de-juego.md:218` y de `docs/05` están en `mensajes/marcha-atras-2-informe.md` de la copia de la tarea (§6).
