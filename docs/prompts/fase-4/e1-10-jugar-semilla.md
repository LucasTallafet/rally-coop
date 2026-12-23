# E1-10 · `jugar-semilla`: pedir una montaña y conducirla

Carril **plataforma**. 3–6 h. Riesgo medio. Depende de la tarea 5, y con ella del hito 1. No espera a las tareas 8 ni 9. Antes, `e1-comun.md`.

## 1. Qué hace

**Es el hito 2.** `rally.exe --semilla 7 --region corsica --km 15 --superficie tierra` genera el tramo, lo valida y te deja en la salida.

## 2. Reglas

- Los cuatro parámetros tienen valor por defecto: semilla al azar, que se enseña siempre, `corsica`, 12 km y tierra. Kilómetros, de 4 a 30. Junto a `--tramo`, error claro.
- **Si la semilla falla,** prueba la siguiente, hasta 5, y lo dice en pantalla y en el registro: «semilla 7: las pasadas quedan demasiado juntas; uso la 8». Sin éxito, mensaje con los cinco motivos.
- Se genera en un hilo de fondo con una pantalla de espera que se mueve y dice el paso. **El resultado no depende del hilo ni del tiempo.**
- El `.stage` se guarda en `generados/<región>-<km>-<superficie>-<semilla efectiva>.stage`, junto al exe, y se puede abrir con `--tramo`. Las grabaciones llevan el texto del tramo, como hoy.
- **Sin trabajo doble:** el `track` que devuelve `generate_stage` va en `WorldDesc::stage_track` (tarea 6), y el relieve no se vuelve a calcular. Desde pedir la semilla hasta conducir, `TerrainBase::builds()` sube uno por cada semilla probada, sustituciones incluidas, y nada más.
- F1 enseña semilla pedida y efectiva, región, longitud e intentos.

## 3. Premisa: el copiloto

El copiloto recibe el texto del tramo dentro del mundo (`build_copilot_world`), y ese texto lleva los valores de su región (tarea 6): tiene que funcionar **sin tocar `src/net` ni el protocolo**. Compruébalo con dos procesos, el del copiloto desde una copia temporal sin la ficha de la región (`e1-comun` §9.2). Si no se cumple, el hito 2 se juega en un PC y lo dejas escrito con lo que costaría.

Si el hash del terreno no coincide, el copiloto ve un error que dice que los dos PC tienen versiones distintas. Mide también cuánto tarda él en estar listo.

## 4. Criterios

| Criterio | Valor |
| --- | --- |
| Desde pedir hasta poder conducir, 15 km, tierra, semillas 1–100 en el i3-8100, **con sustituciones** | ≤ 10 s en todas. Se dan la mitad, el 95 %, el peor y el desglose por etapas |
| Lo mismo a 30 km, semillas 1–10 | Se mide |
| Mismo tramo por la línea de órdenes que por `rally_gen_tool` | Bytes iguales, comparando por semilla efectiva |
| Pantalla de espera | Ningún fotograma de más de 50 ms |
| Memoria con 15 km cargados | ≤ 1 GB (`03`) |

Si alguna pasa de 10 s, da la tabla por etapas y qué recortarías primero. No es una parada. Un candidato: el suelo se construye dos veces, una para la física y otra para dibujarlo (`stage_checked.cpp`).

## 5. Lo que prueba Lucas

En una copia congelada: las **diez primeras semillas** en el mapa del visor, con las fallidas a la vista, y tres conducidas: las dos primeras **válidas** y otra que él elija, siempre distintas entre sí y de esas diez. Una sustituta no cuenta como otra. Tierra primero.

1. ¿Es un tramo de rally creíble? ¿Y si das la vuelta en la meta y lo haces al revés?
2. ¿Se hace largo, corto o repetitivo?
3. ¿Dónde se nota que lo ha hecho una máquina?
4. ¿Hay desmontes o caídas que no te creas?

El suelo sin adornos es provisional: aquí se juzga la carretera.

**Paradas:** la de Lucas.

## 6. No hagas

Ni menús (fase 5), ni pentágonos (E7), ni segunda pasada (E9).
