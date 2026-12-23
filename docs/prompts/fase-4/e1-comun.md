# E1 · Reglas comunes de las diez tareas

Lee esto antes que tu prompt. Después: `docs/plan/e1-diseno.md`, `docs/prompts/fase-2/comun.md` (§3, §4, §7, §9–§11 y §13) y `.claude/rules/simulacion.md`.

## 1. Orden

| Tarea | Carril | Horas | Depende de |
| --- | --- | --- | --- |
| 1 `relieve` | sim | 8–14 | Lote 12 cerrado |
| 2 `corredor` | sim | 8–13 | 1 |
| 3 `eje` | sim | 10–17 | 2 |
| 4 `visor` | herramientas | 6–10 | 1 para empezar; 2 y 3 para terminar |
| **Hito 1: Lucas aprueba los mapas** | — | — | 4 |
| 5 `suelo-relieve` | sim | 14–26 | **Hito 1**, 6 y 7 |
| 6 `formato-3` | sim, y un encargo corto a juego | 6–11 | 1 y 3 |
| 7 `celdas` | sim | 3–5 | 1 |
| 8 `objetos` | sim | 4–8 | 5 y 7 |
| 9 `terreno-lejano` | plataforma | 8–14 | 6 y 7 para empezar; 8 para terminar |
| 10 `jugar-semilla` | plataforma | 3–6 | 5 (el hito 2 no espera a la 8 ni a la 9) |

**La puerta del hito 1 es dura.** Las tareas 5, 8 y 10 no se abren hasta que exista `mensajes/respuestas/e1-hito-1.md` con el sí de Lucas. La 6, la 7 y el terreno de la 9 sí pueden ir antes: no cambian la física. Si Lucas pide cambios en las carreteras, vuelven las tareas 2 o 3, no la física.

**Lo que está en `mensajes/` no viaja en git.** Tu copia de trabajo no lo tiene: la respuesta de Lucas, los informes, el prototipo y `barrido.cpp` se leen en la copia principal, `D:\Proyectos\RallyCoop\Rally\mensajes\`, sin escribir en ella.

## 2. Qué es una semilla válida

Se decide sobre **el eje final**, no sobre el corredor, y la decide la tarea 3. La 2 solo comprueba lo que se puede medir en una polilínea. Todas a la vez:
1. mide los kilómetros pedidos, ±1 m;
2. no se cruza ni comparte recorrido: `validate_geometry` sin fallos, con las prolongaciones de salida (20 m) y de frenada (250 m), que ya mira;
3. la salida y la meta quedan a 90° o más vistas desde el collado (hasta 15 km);
4. `StageTrack::build` la acepta.

**El objetivo de 95 sobre 100 cuenta semillas originales.** Una semilla que falla cuenta como fallo aunque el juego la sustituya por la siguiente. Nunca se informa solo de las efectivas.

## 3. Motivos de fallo

Un solo enumerado, `gen::Reject`, en `src/gen/reject.h` (lo crea la tarea 2): `None`, `NoPass`, `NoFirstDescent`, `NoSecondDescent`, `SameSide`, `TooShort`, `TooClose`, `BadEnds` (sin sitio para frenar), `AxisFit`, `Grade`, `Geometry`, `Ground`. Cada uno con su texto en español para el visor. Un motivo nuevo se añade ahí.

**Un solo bucle de reintentos,** en `generate_stage` (tarea 3): ocho intentos por semilla, contando los que fallan en el corredor, en el eje y en `build`. El intento `k` es siempre el mismo candidato (collado y metas), sin depender de qué intentos se hayan probado antes: así un ajuste que falla no repite el mismo corredor. Al agotarlos, la semilla falla con el motivo del **último**. Se devuelven los contadores de todos y el último trazado. `NoPass` no se reintenta: no hay candidatos, ni trazado que enseñar.

## 4. Aleatorios y versiones

| Flujo de `Pcg32(seed, flujo)` | Uso |
| --- | --- |
| 32 | Relieve base |
| 33 | Detalle fino |
| 34 | Elección de collado, reparto de la subida y puntos |
| 35 | Ancho, peralte e irregularidad del eje |
| 36, 37 | Geología; humedad y suelo |
| 38, 39 | Rocas; masas de bosque |

- `kTerrainVersion` = 1. Cambia cuando cambie el relieve de una semilla.
- `kGeneratorVersion` = 1. Cambia cuando cambie la carretera de una semilla.
- **`kSimVersion` no sube:** ninguna de las diez tareas puede cambiar la huella, la telemetría ni el suelo de `lazadas` (`0xacdcd1b800bb9d7d`) o `sierra` (`0xb3431ec6a5f33a8f`). Si cambian, para.
- Todo en `double`, por `rmath`, sin reloj, sin hilos, sin `unordered_*`. Los costes de búsqueda, en enteros, y los empates, por índice de celda.

## 5. El prototipo

`mensajes/e1/prototipo-2.cpp` es la referencia de **resultados**, no de código: usa `float`, `std::` y atajos. No lo copies.

Medido con él, a 15 km y con `analyze.py` del banco sobre el corredor suavizado (sin eje, ancho ni física):

| | Banco, montaña | Banco, tierra (6 carreteras) | Prototipo, 100 semillas |
| --- | --- | --- | --- |
| Cambios/km, total | 7,98 | 7,48 | 7,66 |
| Giro 25/50/75 % | 28/50/87° | 27/49/84° | 32/58/95° |
| Horquillas/km | 0,64 | 0,36 | 0,72 |
| Semillas válidas en planta, sin mirar los extremos / con ellos | — | — | 100 / 100 de 100; 82 / 79 al primer intento |
| Separación mínima entre pasadas | 6,8 m | — | 14,4 m |
| Relieve y búsqueda, con los extremos: mitad / 95 % / peor | — | — | 4,5 / 13,5 / 24,3 s |

El ritmo y la separación son los de la versión sin extremos (`prototipo-2.cpp`). Los tiempos son de la máquina del consultor con dos procesos a la vez, no del i3-8100; nueve semillas pasan de 10 s, por los reintentos.

**La primera versión solo daba 5 de 24** (`mensajes/e1/contraste-codex/informe.md`). Lo que lo arregló: elegir la meta durante la búsqueda, cuando la carretera ya mide lo pedido, y prohibir a la segunda bajada la zona de la primera.

## 6. Tiempo

**El objetivo es un máximo: 10 s en el i3-8100 para 15 km, en todas las semillas,** desde que se pide hasta que se puede conducir, con reintentos y sustituciones dentro. La mitad y el 95 % sirven para saber dónde se va el tiempo, no para aprobar. Reparto de partida para el peor caso:

| Relieve | Corredor | Eje y capa 1 | Suelo y carga |
| --- | --- | --- | --- |
| 1,5 s | 3 s | 0,5 s | 5 s |

Cada tarea mide su parte con 100 semillas y da la mitad, el 95 % y el peor caso. **Prohibido cortar por reloj:** la misma semilla tiene que dar lo mismo en cualquier PC. Pasarse no es una parada: va al principio del informe con su cifra. La tarea 10 mide el total. Los 30 km no tienen límite en E1: se mide y se informa.

## 7. Aspecto

La dirección artística manda (`docs/agentes/direccion-artistica.md`): paisajes ricos, expresivos y naturales. **«Low-poly» no es un argumento para quitar detalle,** ni en el relieve ni en las rocas. Lo que se quite se justifica con lo que se ve o con milisegundos medidos. El suelo gris del hito 2 es provisional y no fija ningún límite.

## 8. Dueños

`data/regions/**` y `src/gen/**` son de sim; `tools/gen/**`, de herramientas; `data/looks/**`, de plataforma. Las líneas de `src/CMakeLists.txt` y `cmake/` se piden al integrador en el fragmento.

## 9. Precauciones para `revisor-diseno`

Las pide Lucas (2026-12-22). En la revisión de la tarea y en la del plan, di expresamente cómo queda cada una de las que tocan a esa tarea. Sin respuesta, el plan no pasa.

1. **Los reintentos por los extremos de frenada, probados de verdad** (tareas 2 y 3). El plan dice cómo se prueba, y el informe nombra las semillas con algún intento en `BadEnds` y enseña, para cada una, los intentos, el motivo de cada uno y el resultado; el `verificador` repite al menos dos. En el prototipo fueron la 22, la 45 y la 88; en el código serán otras. No vale deducirlo de las que pasan a la primera, ni quitar la condición para que pasen. Si ninguna de las 100 falla así, se prueba con una región o un límite que lo provoque.
2. **La ficha regional, solo en copias temporales** (tareas 1, 6, 7 y 10). Las pruebas que la borran o la cambian trabajan con una copia en la carpeta temporal del sistema, **fuera del repositorio**: `find_upwards` busca `data/` subiendo hasta 8 carpetas, y desde dentro encontraría la original y la prueba saldría bien sin probar nada. Al empezar, la prueba comprueba que la ficha original no se ve desde ahí. Nunca se toca `data/regions/` de una copia de trabajo ni la de la principal, y al acabar solo se borra lo que creó la prueba.
3. **Un solo cálculo del relieve** en todo el proceso (tareas 3, 4, 6 y 10): los reintentos, la capa 1, `build`, el mundo, el suelo que se dibuja y el terreno lejano comparten el mismo `TerrainBase`. Se cuenta con `TerrainBase::builds()`, no se supone. El copiloto es otro proceso y hace el suyo: uno.

## 10. Trabajo en paralelo

- **Lo primero es el hito 1.** En simulación, 1 → 2 → 3 sin nada en medio. Las tareas de un mismo carril van en serie.
- **Mientras se montan los mapas y Lucas los mira,** simulación hace la 7 y después la 6, en ese orden: así la geología entra ya en el formato y no se regenera nada.
- **Herramientas** empieza la 4 en cuanto la 1 esté fusionada, con una semilla de datos escritos a mano, y la termina con la 3.
- **Plataforma** sigue con `muestra-arte`, y toma el terreno de la 9 cuando estén la 6 y la 7. La parte de los objetos espera a la 8.
- **La 5, la 8 y la 10 no se abren,** ni siquiera para planificar, sin el sí de Lucas al hito 1.
