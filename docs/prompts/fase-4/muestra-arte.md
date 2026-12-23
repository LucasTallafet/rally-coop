# `muestra-arte`: 400 m con el aspecto que buscamos

Carril: **plataforma**. 22–35 h. Riesgo medio. Lee antes `docs/agentes/direccion-artistica.md` con sus dos imágenes, `docs/02` §8 y `docs/prompts/fase-2/comun.md`.

## 1. Para qué

Hoy el mundo se acaba a 60 m de la carretera, tiene siete colores y no tiene sombras. Antes de producir nada hay que saber dos cosas: **si el estilo gusta a Lucas dentro del motor** y **cuánto cuesta cada pieza en la RX 580**. Es una muestra: lo que se queda y lo que se tira está en §3.

## 2. Qué se ve

- Un trozo de unos 400 m de `sierra.stage` con curva en ladera, elegido por ti. La física, el tramo y su hash no cambian: se conduce igual que hoy.
- Se activa con `--muestra-arte`. Sin esa opción, el juego dibuja lo de siempre, píxel a píxel.
- Dentro de la muestra, una forma de apagar cada pieza por separado (sombras, bruma, cielo, suavizado de bordes, roca, vegetación, variación procedural). Tecla u opción, lo que decida la revisión: sin ella no hay A/B ni medida.

| Pieza | Referencia |
| --- | --- |
| Sol, sombras en 3 cascadas, luz de cielo, tono | Sombras frías, luz cálida (`piloto.jpg`) |
| Bruma de profundidad y cielo con degradado | Capas de montaña que se aclaran con la distancia |
| Fondo hasta unos 6 km: ladera de enfrente, valle y mar | Malla propia de la plataforma, fuera de los ±60 m |
| Roca ocre y rojiza con facetas grandes | Tono por cara, altura y pendiente. Con y sin variación procedural en el shader |
| Un pino, con 4 variantes y 3 niveles de detalle (partida: 2000, 450 y 80 triángulos) | Copa por racimos con huecos, no un cono |
| Un arbusto y matas de hierba | Agrupados por zonas, no repartidos por igual |
| 30 m de muro de piedra y el borde de la calzada con sus marcas | `copiloto.jpg` |

Todo por código, con PCG y semilla fija. Sin texturas fotográficas ni dependencias nuevas.

## 3. Provisional y definitivo

| Definitivo, se programa para quedarse | Provisional, se tira |
| --- | --- |
| Luz, sombras, bruma, cielo, tono, suavizado de bordes | El fondo de 6 km: lo sustituye el terreno de E1 |
| Dibujo de vegetación por instancias con niveles de detalle | La colocación a mano de árboles y rocas |
| Paleta en `data/looks/corsica.look` | Los objetos sin colisión junto a la carretera |

Los objetos de la muestra **no tienen colisión ni cuentan para la ceguera**. Ponlos a más de 3 m del arcén y dilo en pantalla con una línea.

No heredes los límites de piezas provisionales: 400 triángulos del interior, 50 del árbol de medida, 600 m de dibujo, siete colores.

## 4. Orden y paradas

1. **Premisas** (§5). Si una es falsa, para.
2. **Luz, sombras, bruma, cielo y fondo.** → **Parada A:** las seis vistas y 20 s en marcha. Lucas dice si va por buen camino antes de modelar nada.
3. **Roca, pino, arbusto, hierba, muro y calzada.** → **Parada B:** las seis vistas junto a las dos referencias, y la tabla de costes. Lucas puntúa con la rejilla de `direccion-artistica.md` §6.

Las vistas se hacen con el encuadre provisional de `direccion-artistica.md` (asiento −8/−6 cm y 13° hacia abajo). La inclinación fija de la mirada es de `maqueta-cabina`; si no está fusionada, añade solo la que necesiten las capturas.

## 5. Premisas

| Premisa | Cómo se comprueba | Si es falsa |
| --- | --- | --- |
| Sombras propias en 3 cascadas caben con raylib 6 sin cambiar la dependencia | Una cascada en `sierra` | Para: hay que decidir el método |
| El suavizado de bordes se puede pedir en el contexto actual | 4× en la ventana y en la captura | Prueba uno en el shader y mide los dos |
| El contador mide el tiempo de GPU por pieza | Una consulta de tiempo por pase | Mide por diferencia, con la pieza apagada y encendida, 300 fotogramas |

## 6. Criterios

| Criterio | Valor | De dónde sale |
| --- | --- | --- |
| Sin la opción, nada cambia | Capturas de `golden.ps1` idénticas; huella y telemetría iguales | Regla del proyecto |
| Coste total de GPU a 1080p en la RX 580, en la peor de las seis vistas | ≤ 14 ms | 60 fps con el margen de `direccion-artistica.md` §4 |
| Coste de cada pieza | Se mide y se da, en ms de GPU y de CPU; no es un aprobado | Convierte los presupuestos en cifras |
| Draw calls | ≤ 2000 | `03` §2 |
| Las seis vistas | Reproducibles con una orden, a carpeta de fecha | `direccion-artistica.md` §6 |
| Variación procedural de la roca | Dos capturas iguales salvo eso, y su coste | Decide la fila provisional de «Estilo visual» |

**Paradas:** las premisas, A y B, y pasar de 14 ms sin saber qué pieza recortar. Lo demás es «Lista con avisos».

## 7. No hagas

- No toques `src/sim`, `src/gen` ni los archivos `.stage`.
- No modeles el interior ni la tablet.
- No simplifiques por estilo: si quitas algo, di qué se gana en pantalla o cuántos ms costaba.
- No des la tarea por cerrada con los tests en verde.
