# E1-9 · `terreno-lejano`: el mundo ya no se acaba a 60 metros

Carril **plataforma**. 8–14 h: el terreno, 5–9; rocas, bosques y muros, 3–5. Riesgo medio. El terreno depende de las tareas 6 y 7; los objetos, de la 8. Dos commits o más, y se cierra con todo. Antes, `e1-comun.md`, `docs/agentes/direccion-artistica.md` con sus dos imágenes, y `docs/02` §8.

**Pieza definitiva.** Sustituye al fondo provisional de `muestra-arte`, y usa su luz, su bruma y su mar si ya están fusionados. Si no, se dibuja con lo que haya y se dice.

## 1. Qué se ve

Desde la carretera: la ladera de enfrente, el valle, las crestas una detrás de otra y el mar hasta el horizonte. Es el **terreno de verdad**, el mismo `TerrainBase` por el que pasa la carretera: si se ve una lazada al otro lado del valle, es la que vas a conducir.

## 2. Cómo

- Malla desde `TerrainBase::height`, con niveles de detalle por distancia, construida en un hilo de fondo y subida con el límite por fotograma de siempre.
- **Junto al suelo del tramo** (±60 m), sin grietas ni escalones visibles y sin parpadeo. El suelo del tramo manda.
- **Más allá del terreno generado:** montañas que se pierden en la bruma o mar. Nunca un borde recto contra el cielo.
- **Color** desde las celdas (geología, suelo, humedad), la altura y la pendiente, con la paleta de `data/looks/corsica.look`. Variación dentro de cada material: una ladera entera de un solo tono no vale.
- **Facetas con intención:** crestas y paredes marcadas, lomas suaves. El tamaño del triángulo lo decide lo que se ve a esa distancia, no una cifra de estilo.
- Las otras partes de la carretera se ven a lo lejos con su firme.

## 2b. Rocas, bosques y muros

La tarea 8 decide dónde están, qué tapan y con qué se choca. **Aquí se ven, y tienen que decir la verdad:** nada invisible para el coche, y nada que se cuente como opaco y deje ver la curva.

- **Rocas:** facetadas, con volumen y varias formas, hundidas en el terreno y con el color de su geología.
- **Bosque:** troncos y copas por instancias, con sotobosque en el borde. Lo que hay detrás no se ve a través. En la línea de choque hay troncos.
- **Muros:** piedra, con el mismo contorno que su choque.
- Usa las piezas de `muestra-arte` si ya están (roca, instancias y niveles de detalle). Si no, una versión digna que luego se sustituya: es lo que Lucas verá en el hito 3.

## 3. Criterios

| Criterio | Valor |
| --- | --- |
| GPU en la RX 580 a 1080p, en la peor de las vistas | ≤ 2 ms; se da el coste por nivel |
| Triángulos en pantalla y memoria | Se dan. Sin techo propio: cuenta el tiempo |
| Tirón al subir mallas | Ningún fotograma > 2 ms de CPU por esto |
| Unión con el suelo del tramo | 0 píxeles de cielo por una grieta, en un barrido de 200 cámaras de las semillas 1 a 4 |
| Lo que un objeto dice tapar, tapado en pantalla | ≥ 98 % de su silueta de ocultación, desde el ojo del conductor, a 20, 60 y 150 m, en 50 objetos de cada tipo |
| Superficie con la que se choca, a la vista | A 0,3 m o menos de algo dibujado, en los mismos objetos |
| GPU de los objetos, aparte | ≤ 1,5 ms en la peor vista; se da por tipo |
| Tramos sin `[terrain]` | Se dibujan igual que hoy, píxel a píxel |
| Tablet del copiloto | Sin cambios de coste |

## 4. Lo que mira Lucas

Seis vistas fijas de las semillas 1, 2 y 3, antes y después, junto a `piloto.jpg` y `copiloto.jpg`, y 30 s en marcha. Se puntúa con la rejilla de `direccion-artistica.md` §6. **Los tests en verde no cierran esta tarea.**

**Paradas:** pasar de 2 ms sin saber qué nivel recortar.

## 5. No hagas

Ni hierba ni árboles sueltos de adorno, ni texturas, ni otra función de alturas. No simplifiques «por estilo»: di qué se gana o cuántos ms costaba.
