# Banco de carreteras de referencia

62 carreteras y 467.897 km. Los puentes y túneles ocupan 1058.91 m (0.226 %). El intervalo continuo mayor mide 87.73 m en canary-1193255211-1918453262.

El [perfil v1](montana.pace) se basa en **56 carreteras de montaña, 420.935 km y 3357 cambios**. Finlandia se describe por separado. El muestreo favorece densidades altas. Es una referencia para el generador y no representa el tráfico ni la red de cada región.

**Aviso sobre las cotas.** La pendiente absoluta de montaña en el percentil 99 alcanza 32.45 %. La malla puede seguir la ladera en lugar del firme. Conviene comprobar sobre el terreno los extremos antes de convertirlos en restricciones de diseño.

Los [resultados agregados](bank.json) y las tablas se regeneran sin red con `python tools/stages/bank.py`. Véase el [procedimiento](../README.md).

## Comparación y sesgo de la muestra


| Grupo | N | km | Cambios | Horquillas ≥150° | Cambios/km¹ | Giro °¹ | Radio m¹ | p99 pendiente abs. % |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Montaña | 56 | 420.935 | 3357 | 268 | 8.29 | 49.80 | 66.90 | 32.45 |
| Gran Canaria | 9 | 83.226 | 728 | 86 | 9.45 | 57.70 | 57.10 | 22.54 |
| Resto de montaña | 47 | 337.709 | 2629 | 182 | 8.28 | 48.10 | 70.70 | 34.00 |
| asfalto | 35 | 266.343 | 2230 | 223 | 9.45 | 53.50 | 61.15 | 35.33 |
| grava | 7 | 60.787 | 358 | 19 | 6.09 | 41.10 | 90.40 | 25.37 |
| tierra | 6 | 30.361 | 227 | 11 | 7.54 | 47.50 | 68.50 | 25.32 |
| sin dato | 8 | 63.444 | 542 | 15 | 8.88 | 42.30 | 94.90 | 29.10 |
| técnica | 31 | 179.598 | 1725 | 169 | 9.60 | 52.50 | 55.75 | 38.78 |
| mixta | 20 | 213.118 | 1524 | 96 | 7.35 | 48.20 | 74.35 | 26.71 |
| rápida | 5 | 28.219 | 108 | 3 | 3.73 | 36.60 | 143.70 | 21.80 |
| Finlandia, aparte | 6 | 46.962 | 249 | 1 | 5.94 | 38.70 | 123.80 | 15.62 |

¹ Medianas por carretera para la densidad y por curva para el giro y el radio. En el radio solo entran las trazas con control de espaciado favorable.

Frente al resto de montaña, Gran Canaria cambia la mediana de densidad en +1.17 cambios/km y el giro mediano en +9.6°. Aporta el 21.7 % de los giros y el 19.8 % de los km de montaña. El cupo canario favorece el asfalto. La diferencia combina firme, región y densidad de dibujo de OSM. No mide un efecto causal de la isla.

Personalidad según cambios/km del analizador redondeados a centésimas. Rápida por debajo de 6, mixta desde 6 hasta menos de 8, técnica desde 8. Se separan perfiles si el mayor giro mediano de los grupos de al menos cinco trazas supera al menor en un 20 % o más. Se cumple.

## Selección reproducible

Se consultan las cajas de la tabla mediante Overpass. Las cuatro esquinas se dan como sur, oeste, norte y este en grados. Cada [ficha](bank/) enumera las vías, los nodos en orden, los extremos, la fecha de OSM y las etiquetas de firme. El enlace del nombre abre una vía de la traza. [survey.json](survey.json) conserva las candidatas en orden de densidad con id, firme, metros, cambios/km y resultado.


| Región y caja | S, O, N, E | Cupo/largas | Vías | 3–25 km | Elegidas | <150 m | Estructuras | Cupo cubierto |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Gales (wales) | 52.19, -3.91, 52.53, -3.48 | grava 9/5 | 2572 | 69 | 9 | 14 | 0 | 46 |
| Peloponeso (peloponnese) | 37.68, 22.3, 37.98, 22.68 | tierra 3/1, grava 3/2, asfalto 4/2 | 2095 | 101 | 10 | 6 | 0 | 85 |
| Córcega (corsica) | 41.98, 8.86, 42.36, 9.3 | asfalto 9/5 | 2615 | 75 | 9 | 1 | 0 | 65 |
| Alpes marítimos (alps) | 43.84, 7.07, 44.12, 7.55 | asfalto 9/5 | 3882 | 114 | 9 | 1 | 0 | 104 |
| Finlandia central (finland) | 61.72, 24.79, 62.08, 25.45 | grava 6/3 | 3572 | 114 | 6 | 0 | 0 | 108 |
| Canarias (canary) | 27.79, -15.79, 28.12, -15.42 | asfalto 9/5 | 12992 | 114 | 9 | 1 | 0 | 104 |
| Sierras de Andalucía (cordoba) | 37.91, -5.08, 38.2, -4.64 | tierra 2/1, asfalto 3/2 | 1112 | 73 | 5 | 4 | 1 | 63 |
| Sierras de Andalucía (sevilla) | 37.76, -6.02, 38.07, -5.57 | tierra 3/1, asfalto 2/1 | 726 | 60 | 5 | 7 | 0 | 48 |


| Región | km | % banco | % montaña |
| --- | --- | --- | --- |
| Alpes marítimos | 46.291 | 9.89 | 11.00 |
| Canarias | 83.226 | 17.79 | 19.77 |
| Córcega | 63.739 | 13.62 | 15.14 |
| Finlandia central | 46.962 | 10.04 | — |
| Gales | 73.006 | 15.60 | 17.34 |
| Peloponeso | 76.140 | 16.27 | 18.09 |
| Sierras de Andalucía | 78.532 | 16.78 | 18.66 |

1. Se admiten `tertiary`, `unclassified`, `service` y `track` con `tracktype` grade1–3. Se excluyen áreas, accesos a viviendas, aparcamientos y autoservicios, además de private o no en access, vehicle, motor_vehicle o motorcar. Se recorta por nodos dentro de caja. Se cuentan las vías de Overpass antes de los filtros locales.
2. Se unen aristas por nodo compartido, sin saltos ni solapes, con firme homogéneo. Se da prioridad a la misma vía, referencia o nombre común, misma clase y menor giro. Un cambio de más de 90° requiere vía, referencia o nombre común. Se recorren cadenas abiertas sin repetir nodo y se dividen las largas en partes similares con objetivo de 24,5 km como máximo. Las cuerdas geodésicas y el eje remuestreado deben medir 3–25 km.
3. Se reserva el número indicado de plazas de al menos 8 km por firme. Después se completa ese firme a cualquier longitud. Las vacantes se cubren con los demás candidatos. En cada paso mandan los cambios/km de map en orden decreciente y el id en empates. Se exige una diferencia entre cota máxima y mínima de 150 m salvo en Finlandia. Se deja de pedir alturas al cubrir el cupo. Un descarte por cupo no prueba falta de desnivel.
4. Se lee `surface` literalmente. asphalt da asfalto, gravel y fine_gravel dan grava, dirt, earth, soil y ground dan tierra. Se deja sin dato lo demás, incluidos unpaved y compacted. Estas trazas solo contribuyen al conjunto de montaña y a su personalidad. No se deduce el firme de la clase de vía.

La selección regional automática sustituye la lista de especiales. En el [itinerario de Canarias 2025](https://rallyislascanarias.com/es/2025/03/17/itinerario-del-49o-rally-islas-canarias-rally-de-espana/) hay ocho pares de extremos. Faltan pasos intermedios verificados para reproducir los recorridos. El ensayo anterior de Valsequillo–Telde daba 14,36 km por el camino mínimo frente a 26,32 oficiales. No se asigna a estas referencias un rally ni una longitud oficial. El margen ±5 % solo se aplica a una aportación cronometrada con URL. El [ejemplo anterior de Medina Azahara](medina_azahara.json), de 3,10 km y 24 cambios con Open-Meteo, se conserva aparte y no se suma.

## Calidad de las medidas

Se asigna cada intervalo de nodos a una curva si su punto medio en s está dentro del cambio. Con p90 > 20 m se ejecuta la misma función que `measure.py 2 40 min max`. Min es la mediana redondeada hacia abajo a la décima y max el p90 redondeado hacia arriba. Hay siete cambios conocidos y ruido uniforme de ±2 m en cada eje. Una sola semilla con un conteo incorrecto basta para excluir esos radios de las distribuciones. Un conteo exacto no garantiza un radio exacto. Los errores y cocientes extremos se conservan en cada ficha.

Se ensayaron 57 de 62 trazas. Los radios de 31 quedan como diagnóstico, 27 de ellas de montaña.

Se toman cotas cada media celda. Un dato ausente de la fuente primaria descarta el recorrido. En puentes y túneles se sustituyen las cotas internas por una recta entre apoyos externos, con apoyo auxiliar en meta si hace falta. Los límites de exclusión son 5 % por carretera, 1 % del total y 150 m continuos. Solo se reconocen estructuras etiquetadas. El cómputo usa longitud de arco sobre Catmull-Rom en proyección equirectangular local, con rumbo y giro según el sentido de recorrido.

## Premisa A1 · recuperación de radios verticales

Se leen los PIV de lazadas y sierra y se integra el plan a paso nominal de 0,5 m. Para cada celda de lado c, el nodo toma la cota del punto más cercano del eje con terreno plano a lo ancho. Se interpola en dos dimensiones cada c/2 a lo largo del eje. Se aplica una gaussiana de σ = 0,6 c, la primera diferencia de cota en c/2 y la segunda diferencia centrada. Cada lóbulo de signo constante que cambia la pendiente en al menos 0,8 puntos porcentuales aporta un pico. R = 1/máx |z″|. Se busca un único pico del signo correcto en el acuerdo con margen de media muestra a cada lado. Se usa el mayor si hay varios. Un pico no se reutiliza.

Referencia parabólica R = L/|Δg|. Para aprobar, todos los R ≤ 300 m deben recuperarse con un cociente medido/real en [0,5, 1,7]. Un guion indica que falta un pico compatible. La malla de 90 m es un ensayo sintético.


| Fuente | c m | σ m | Tramo | Picos | p99 pendiente abs. % | Pasa A1 |
| --- | --- | --- | --- | --- | --- | --- |
| mdt05 | 5 | 3 | lazadas | 6 | 8.060 | sí |
| mdt05 | 5 | 3 | sierra | 23 | 11.018 | sí |
| eudem25m | 25 | 15 | lazadas | 13 | 12.577 | no |
| eudem25m | 25 | 15 | sierra | 29 | 13.416 | no |
| openmeteo | 90 | 54 | lazadas | 7 | 3.908 | no |
| openmeteo | 90 | 54 | sierra | 14 | 14.871 | no |


| Tramo | s m | Clase | L m | R real m | ≤300 | mdt05 m / razón | eudem25m m / razón | openmeteo m / razón |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| lazadas | 200 | badén | 40 | 1333.33 | — | 1292.26 / 0.969 | 1895.05 / 1.421 | — |
| lazadas | 320 | cresta | 60 | 500.00 | — | 498.46 / 0.997 | 578.33 / 1.157 | 1845.03 / 3.690 |
| lazadas | 470 | badén | 40 | 1000.00 | — | 984.71 / 0.985 | — | 2564.30 / 2.564 |
| lazadas | 660 | badén | 40 | 400.00 | — | 398.67 / 0.997 | 188.23 / 0.471 | 2286.53 / 5.716 |
| lazadas | 900 | cresta | 40 | 363.64 | — | 363.13 / 0.999 | 292.94 / 0.806 | — |
| lazadas | 1050 | badén | 40 | 1333.33 | — | 1304.93 / 0.979 | 1846.42 / 1.385 | — |
| sierra | 70 | badén | 40 | 666.67 | — | 665.50 / 0.998 | 920.23 / 1.380 | 2889.45 / 4.334 |
| sierra | 330 | badén | 60 | 2000.00 | — | 1978.85 / 0.989 | 2276.43 / 1.138 | — |
| sierra | 560 | badén | 40 | 2000.00 | — | 1872.04 / 0.936 | 2726.61 / 1.363 | — |
| sierra | 690 | cresta | 40 | 285.71 | sí | 284.00 / 0.994 | 410.20 / 1.436 | — |
| sierra | 770 | badén | 50 | 454.55 | — | 452.10 / 0.995 | 577.10 / 1.270 | 3715.37 / 8.174 |
| sierra | 1000 | badén | 40 | 2000.00 | — | 1893.09 / 0.947 | 3078.32 / 1.539 | — |
| sierra | 1110 | cresta | 30 | 1500.00 | — | 1472.43 / 0.982 | 259.04 / 0.173 | 2063.05 / 1.375 |
| sierra | 1360 | badén | 40 | 1333.33 | — | 1271.22 / 0.953 | 198.94 / 0.149 | 1241.62 / 0.931 |
| sierra | 1520 | cresta | 30 | 3000.00 | — | 2654.85 / 0.885 | — | 1115.80 / 0.372 |
| sierra | 1605 | cresta | 24 | 171.43 | sí | 171.16 / 0.998 | 358.13 / 2.089 | — |
| sierra | 1690 | badén | 40 | 363.64 | — | 352.71 / 0.970 | 519.06 / 1.427 | 3156.46 / 8.680 |
| sierra | 1900 | badén | 40 | 2000.00 | — | 1853.53 / 0.927 | 2577.32 / 1.289 | — |
| sierra | 2145 | cresta | 30 | 214.29 | sí | 214.47 / 1.001 | 393.40 / 1.836 | 1091.51 / 5.094 |
| sierra | 2240 | cresta | 40 | 1333.33 | — | 1262.63 / 0.947 | — | — |
| sierra | 2480 | badén | 30 | 1500.00 | — | 1457.89 / 0.972 | 2363.82 / 1.576 | 1855.62 / 1.237 |
| sierra | 2650 | cresta | 40 | 1333.33 | — | 1320.02 / 0.990 | 427.34 / 0.321 | 2400.63 / 1.800 |
| sierra | 2920 | badén | 30 | 428.57 | — | 428.35 / 0.999 | 757.42 / 1.767 | — |
| sierra | 2975 | cresta | 7 | 70.00 | sí | 107.88 / 1.541 | 560.39 / 8.006 | — |
| sierra | 3025 | badén | 30 | 500.00 | — | 499.63 / 0.999 | 980.80 / 1.962 | 6812.95 / 13.626 |
| sierra | 3200 | cresta | 40 | 1333.33 | — | 1149.89 / 0.862 | 1915.58 / 1.437 | 8217.15 / 6.163 |
| sierra | 3420 | badén | 40 | 1000.00 | — | 974.14 / 0.974 | 1474.26 / 1.474 | — |
| sierra | 3600 | badén | 40 | 1333.33 | — | 1252.04 / 0.939 | 1903.30 / 1.427 | — |
| sierra | 3700 | badén | 40 | 2000.00 | — | 1954.06 / 0.977 | — | — |

## Premisa A2 · discrepancias sobre el mismo eje

Se compara la altura después de interpolar puentes y túneles, antes del filtro. La pendiente se compara después del filtro propio de cada fuente, en el punto medio de su base. Se interpola sobre las posiciones de la serie más gruesa dentro del dominio común. Las diferencias son absolutas. Se informa la s más próxima al p95 y la del máximo. La comparación no dispone de una cota levantada en la calzada.


| Id | Fuentes | Variable | N | Media | p95 | s p95 m | Máx. | s máx. m |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| canary-1139382577-1200682998 | mdt05 / eudem25m | cota m | 492 | 6.301 | 16.146 | 475.00 | 27.278 | 2762.50 |
| canary-1139382577-1200682998 | mdt05 / eudem25m | pendiente pp | 491 | 10.590 | 27.227 | 981.25 | 54.694 | 1068.75 |
| canary-1193255211-1918453262 | mdt05 / eudem25m | cota m | 1567 | 10.531 | 28.018 | 12087.50 | 87.102 | 19575.00 |
| canary-1193255211-1918453262 | mdt05 / eudem25m | pendiente pp | 1566 | 8.305 | 25.666 | 12943.75 | 86.267 | 19543.75 |
| canary-1776418885-3376551409 | mdt05 / eudem25m | cota m | 268 | 9.162 | 22.230 | 737.50 | 25.907 | 2762.50 |
| canary-1776418885-3376551409 | mdt05 / eudem25m | pendiente pp | 267 | 8.756 | 20.751 | 2418.75 | 31.123 | 2743.75 |
| canary-2481724157-11299485157 | mdt05 / eudem25m | cota m | 671 | 8.827 | 27.264 | 7737.50 | 47.576 | 7687.50 |
| canary-2481724157-11299485157 | mdt05 / eudem25m | pendiente pp | 670 | 9.411 | 33.455 | 3356.25 | 85.144 | 6106.25 |
| canary-267389365-301958439 | mdt05 / eudem25m | cota m | 655 | 5.591 | 16.021 | 5187.50 | 26.854 | 2250.00 |
| canary-267389365-301958439 | mdt05 / eudem25m | pendiente pp | 654 | 7.119 | 19.008 | 4943.75 | 51.318 | 3868.75 |
| canary-267972872-3027475127 | mdt05 / eudem25m | cota m | 637 | 8.487 | 19.283 | 850.00 | 27.408 | 887.50 |
| canary-267972872-3027475127 | mdt05 / eudem25m | pendiente pp | 636 | 13.761 | 33.100 | 5143.75 | 48.273 | 1943.75 |
| canary-278254037-1200681452 | mdt05 / eudem25m | cota m | 451 | 9.966 | 23.144 | 737.50 | 39.184 | 5625.00 |
| canary-278254037-1200681452 | mdt05 / eudem25m | pendiente pp | 450 | 12.895 | 32.089 | 4831.25 | 49.682 | 4393.75 |
| canary-411809440-411810942 | mdt05 / eudem25m | cota m | 856 | 8.993 | 23.722 | 3125.00 | 30.910 | 2025.00 |
| canary-411809440-411810942 | mdt05 / eudem25m | pendiente pp | 855 | 12.422 | 33.870 | 818.75 | 48.388 | 3868.75 |
| canary-94256131-13423985006 | mdt05 / eudem25m | cota m | 1066 | 10.048 | 25.538 | 1850.00 | 42.664 | 6975.00 |
| canary-94256131-13423985006 | mdt05 / eudem25m | pendiente pp | 1065 | 11.054 | 29.543 | 3918.75 | 65.894 | 2531.25 |
| cordoba-4103702952-6073828851 | mdt05 / eudem25m | cota m | 646 | 7.114 | 17.444 | 5825.00 | 21.013 | 5725.00 |
| cordoba-4103702952-6073828851 | mdt05 / eudem25m | pendiente pp | 645 | 6.134 | 17.037 | 6818.75 | 30.147 | 5856.25 |
| cordoba-4419053360-4419057416 | mdt05 / eudem25m | cota m | 375 | 7.708 | 21.587 | 112.50 | 26.995 | 1075.00 |
| cordoba-4419053360-4419057416 | mdt05 / eudem25m | pendiente pp | 374 | 9.015 | 24.502 | 781.25 | 35.799 | 2781.25 |
| cordoba-489333740-2536770607 | mdt05 / eudem25m | cota m | 1844 | 3.590 | 10.012 | 21600.00 | 24.785 | 21500.00 |
| cordoba-489333740-2536770607 | mdt05 / eudem25m | pendiente pp | 1843 | 4.833 | 13.948 | 20293.75 | 40.168 | 21218.75 |
| cordoba-9332665596-9332833290 | mdt05 / eudem25m | cota m | 243 | 7.790 | 16.675 | 1125.00 | 20.675 | 2087.50 |
| cordoba-9332665596-9332833290 | mdt05 / eudem25m | pendiente pp | 242 | 8.124 | 20.504 | 2443.75 | 30.697 | 2456.25 |
| cordoba-9332832433-9334054292 | mdt05 / eudem25m | cota m | 475 | 7.268 | 17.284 | 3500.00 | 19.628 | 1512.50 |
| cordoba-9332832433-9334054292 | mdt05 / eudem25m | pendiente pp | 474 | 9.407 | 25.266 | 3556.25 | 37.625 | 168.75 |
| sevilla-1023155320-1401091511 | mdt05 / eudem25m | cota m | 385 | 2.264 | 5.074 | 4662.50 | 8.156 | 0.00 |
| sevilla-1023155320-1401091511 | mdt05 / eudem25m | pendiente pp | 384 | 3.433 | 9.941 | 4268.75 | 19.419 | 1331.25 |
| sevilla-12112517633-12112517841 | mdt05 / eudem25m | cota m | 248 | 5.237 | 10.418 | 1550.00 | 12.881 | 362.50 |
| sevilla-12112517633-12112517841 | mdt05 / eudem25m | pendiente pp | 247 | 5.120 | 12.022 | 1681.25 | 20.061 | 556.25 |
| sevilla-2393725935-2393752061 | mdt05 / eudem25m | cota m | 777 | 5.789 | 13.595 | 3275.00 | 18.736 | 4925.00 |
| sevilla-2393725935-2393752061 | mdt05 / eudem25m | pendiente pp | 776 | 8.617 | 23.321 | 18.75 | 48.237 | 1368.75 |
| sevilla-882673481-2616623242 | mdt05 / eudem25m | cota m | 907 | 4.356 | 11.065 | 7262.50 | 16.283 | 8800.00 |
| sevilla-882673481-2616623242 | mdt05 / eudem25m | pendiente pp | 906 | 6.567 | 16.797 | 5993.75 | 31.652 | 6868.75 |
| sevilla-9516634468-10300784939 | mdt05 / eudem25m | cota m | 385 | 6.422 | 13.350 | 3362.50 | 15.785 | 3600.00 |
| sevilla-9516634468-10300784939 | mdt05 / eudem25m | pendiente pp | 384 | 7.194 | 16.390 | 1318.75 | 28.676 | 3018.75 |

En 19 comparaciones, mediana de los p95 por carretera de 17.28 m de cota. El mayor p95 es 28.02 en canary-1193255211-1918453262.

En 19 comparaciones, mediana de los p95 por carretera de 23.32 puntos porcentuales de pendiente. El mayor p95 es 33.87 en canary-411809440-411810942.

La coincidencia del modelo con el eje de la calzada queda sin demostrar. La resolución, el filtrado, la posición lateral del eje, los desmontes y la vegetación pueden cambiar las medidas. EU-DEM es una superficie. Un pico del terreno puede exagerar pendientes y reducir radios. Estos percentiles no fijan los límites del juego.

## Estadística vertical y separación


| Grupo | Fuente | Tramos | Celda m | Base m | σ m | p99 pendiente abs. % | p1 cresta m | p1 badén m | Uso de los radios |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| montaña | eudem25m | 37 | 25 | 12.5 | 15 | 35.392 | 58.863 | 58.632 | diagnóstico |
| montaña | mdt05 | 19 | 5 | 2.5 | 3 | 24.173 | 27.006 | 27.080 | perfil |
| Finlandia | eudem25m | 6 | 25 | 12.5 | 15 | 15.570 | 247.332 | 261.383 | diagnóstico |

El p99 de pendiente absoluta de [limits] usa la longitud de todas las carreteras de montaña con cotas, en m/m (0.324546). Cada intervalo pesa en proporción a su base. Los histogramas verticales utilizan solo la mejor resolución que supera A1 en montaña. Ninguna clave de radio se escribe si falta una fuente válida.

Sobre 56 mínimos de montaña, el mínimo de eje a eje es 6.842 m y el p5 es 7.672 m. Ruido de OSM ±2 m. El cálculo minimiza entre cuerdas de 1 m del eje remuestreado con Δs ≥ 50,001 m para cumplir la desigualdad estricta. Incluye cruces en proyección, aunque se produzcan a alturas diferentes. No descuenta el ancho del firme.

### Extremos que conviene contrastar

Se localizan sobre cada eje los máximos absolutos de pendiente y los menores radios verticales. La resolución por sí sola no certifica que un extremo esté en el firme. Ninguna de estas medidas describe peralte, ancho ni irregularidad.


| Fuente | Medida | Extremo | Id | s m |
| --- | --- | --- | --- | --- |
| eudem25m | pendiente abs. % | 112.080 | alps-275668395-1616001015 | 2868.75 |
| eudem25m | cresta m | 15.569 | alps-275668395-1616001015 | 2887.50 |
| eudem25m | badén m | 13.529 | alps-275668395-1616001015 | 2850.00 |
| mdt05 | pendiente abs. % | 100.332 | canary-2481724157-11299485157 | 5848.75 |
| mdt05 | cresta m | 6.114 | canary-94256131-13423985006 | 2515.00 |
| mdt05 | badén m | 4.644 | canary-2481724157-11299485157 | 5855.00 |

## Montaña

56 carreteras y 420.935 km. Los puentes y túneles ocupan 1026.21 m (0.244 %). El intervalo continuo mayor mide 87.73 m en canary-1193255211-1918453262.


| Ficha | Vía | Región | Firme | Tipo | Personalidad | km | Rango m | Fuente / m | Cambios | Por km | Excl. m | Excl. % | Mayor m |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| [alps-255754994-1250078601](bank/alps-255754994-1250078601.json) | [D 217](https://www.openstreetmap.org/way/109103206) | Alpes marítimos | asfalto | referencia | técnica | 4.141 | 277.5 | eudem25m / 25 | 42 | 10.14 | 0.00 | 0.00 | 0.00 |
| [alps-260690021-1583310359](bank/alps-260690021-1583310359.json) | [OSM 800149952](https://www.openstreetmap.org/way/800149952) | Alpes marítimos | asfalto | referencia | técnica | 3.410 | 169.4 | eudem25m / 25 | 35 | 10.26 | 0.00 | 0.00 | 0.00 |
| [alps-261723032-261723186](bank/alps-261723032-261723186.json) | [SP75](https://www.openstreetmap.org/way/699424355) | Alpes marítimos | asfalto | referencia | técnica | 4.055 | 210.4 | eudem25m / 25 | 46 | 11.34 | 69.75 | 1.72 | 22.20 |
| [alps-275027126-293182820](bank/alps-275027126-293182820.json) | [M 130](https://www.openstreetmap.org/way/120578671) | Alpes marítimos | asfalto | referencia | técnica | 5.354 | 331.2 | eudem25m / 25 | 50 | 9.35 | 0.00 | 0.00 | 0.00 |
| [alps-275668395-1616001015](bank/alps-275668395-1616001015.json) | [Route Maglia](https://www.openstreetmap.org/way/32441810) | Alpes marítimos | asfalto | referencia | técnica | 4.447 | 341.3 | eudem25m / 25 | 46 | 10.35 | 35.74 | 0.80 | 25.33 |
| [alps-276506572-276840267](bank/alps-276506572-276840267.json) | [M 32](https://www.openstreetmap.org/way/25401858) | Alpes marítimos | asfalto | referencia | técnica | 8.962 | 533.2 | eudem25m / 25 | 80 | 8.93 | 83.55 | 0.93 | 63.92 |
| [alps-283291828-421446309](bank/alps-283291828-421446309.json) | [D 54](https://www.openstreetmap.org/way/699424341) | Alpes marítimos | asfalto | referencia | mixta | 8.654 | 209.0 | eudem25m / 25 | 68 | 7.86 | 0.00 | 0.00 | 0.00 |
| [alps-299489126-5389797965](bank/alps-299489126-5389797965.json) | [M 70](https://www.openstreetmap.org/way/1375101057) | Alpes marítimos | asfalto | referencia | técnica | 4.034 | 347.6 | eudem25m / 25 | 43 | 10.67 | 96.30 | 2.39 | 66.56 |
| [alps-841660077-2524460454](bank/alps-841660077-2524460454.json) | [Route de Berrins](https://www.openstreetmap.org/way/151128329) | Alpes marítimos | asfalto | referencia | técnica | 3.235 | 286.6 | eudem25m / 25 | 31 | 9.58 | 0.00 | 0.00 | 0.00 |
| [canary-1139382577-1200682998](bank/canary-1139382577-1200682998.json) | [GC-217](https://www.openstreetmap.org/way/1483060062) | Canarias | asfalto | referencia | técnica | 6.138 | 222.5 | mdt05 / 5 | 61 | 9.94 | 0.00 | 0.00 | 0.00 |
| [canary-1193255211-1918453262](bank/canary-1193255211-1918453262.json) | [GC-505](https://www.openstreetmap.org/way/338788671) | Canarias | asfalto | referencia | mixta | 19.584 | 607.2 | mdt05 / 5 | 152 | 7.76 | 87.73 | 0.45 | 87.73 |
| [canary-1776418885-3376551409](bank/canary-1776418885-3376551409.json) | [OSM 330663794](https://www.openstreetmap.org/way/330663794) | Canarias | asfalto | referencia | técnica | 3.340 | 242.5 | mdt05 / 5 | 32 | 9.60 | 0.00 | 0.00 | 0.00 |
| [canary-2481724157-11299485157](bank/canary-2481724157-11299485157.json) | [GC-231](https://www.openstreetmap.org/way/240438595) | Canarias | asfalto | referencia | técnica | 8.378 | 454.0 | mdt05 / 5 | 68 | 8.12 | 0.00 | 0.00 | 0.00 |
| [canary-267389365-301958439](bank/canary-267389365-301958439.json) | [GC-604](https://www.openstreetmap.org/way/396717105) | Canarias | asfalto | referencia | mixta | 8.184 | 325.0 | mdt05 / 5 | 60 | 7.33 | 60.34 | 0.74 | 38.64 |
| [canary-267972872-3027475127](bank/canary-267972872-3027475127.json) | [GC-607](https://www.openstreetmap.org/way/396851267) | Canarias | asfalto | referencia | técnica | 7.956 | 594.7 | mdt05 / 5 | 79 | 9.93 | 0.00 | 0.00 | 0.00 |
| [canary-278254037-1200681452](bank/canary-278254037-1200681452.json) | [GC-223](https://www.openstreetmap.org/way/391737760) | Canarias | asfalto | referencia | técnica | 5.635 | 356.9 | mdt05 / 5 | 68 | 12.07 | 7.41 | 0.13 | 7.41 |
| [canary-411809440-411810942](bank/canary-411809440-411810942.json) | [GC-654](https://www.openstreetmap.org/way/35102277) | Canarias | asfalto | referencia | técnica | 10.695 | 486.5 | mdt05 / 5 | 101 | 9.45 | 0.00 | 0.00 | 0.00 |
| [canary-94256131-13423985006](bank/canary-94256131-13423985006.json) | [GC-605](https://www.openstreetmap.org/way/1484167912) | Canarias | asfalto | referencia | técnica | 13.316 | 647.3 | mdt05 / 5 | 107 | 8.04 | 0.00 | 0.00 | 0.00 |
| [cordoba-4103702952-6073828851](bank/cordoba-4103702952-6073828851.json) | [CO-3405](https://www.openstreetmap.org/way/408451856) | Sierras de Andalucía | asfalto | referencia | mixta | 8.065 | 262.6 | mdt05 / 5 | 55 | 6.82 | 0.00 | 0.00 | 0.00 |
| [cordoba-4419053360-4419057416](bank/cordoba-4419053360-4419057416.json) | [OSM 444426645](https://www.openstreetmap.org/way/444426645) | Sierras de Andalucía | sin dato | referencia | técnica | 4.687 | 170.0 | mdt05 / 5 | 50 | 10.67 | 0.00 | 0.00 | 0.00 |
| [cordoba-489333740-2536770607](bank/cordoba-489333740-2536770607.json) | [A-3001](https://www.openstreetmap.org/way/350147333) | Sierras de Andalucía | asfalto | referencia | mixta | 23.047 | 471.3 | mdt05 / 5 | 150 | 6.51 | 0.00 | 0.00 | 0.00 |
| [cordoba-9332665596-9332833290](bank/cordoba-9332665596-9332833290.json) | [OSM 1011528633](https://www.openstreetmap.org/way/1011528633) | Sierras de Andalucía | tierra | referencia | mixta | 3.030 | 239.1 | mdt05 / 5 | 22 | 7.27 | 0.00 | 0.00 | 0.00 |
| [cordoba-9332832433-9334054292](bank/cordoba-9332832433-9334054292.json) | [OSM 1011528631](https://www.openstreetmap.org/way/1011528631) | Sierras de Andalucía | tierra | referencia | mixta | 5.937 | 261.5 | mdt05 / 5 | 46 | 7.75 | 12.05 | 0.20 | 12.05 |
| [corsica-1241369580-7538968238](bank/corsica-1241369580-7538968238.json) | [D 4](https://www.openstreetmap.org/way/1061468367) | Córcega | asfalto | referencia | técnica | 3.665 | 195.4 | eudem25m / 25 | 40 | 10.91 | 36.98 | 1.01 | 12.80 |
| [corsica-1840644433-7895029757](bank/corsica-1840644433-7895029757.json) | [D 27 A](https://www.openstreetmap.org/way/1210582505) | Córcega | asfalto | referencia | técnica | 3.367 | 247.6 | eudem25m / 25 | 30 | 8.92 | 15.11 | 0.45 | 15.11 |
| [corsica-266179344-9244097105](bank/corsica-266179344-9244097105.json) | [D 445](https://www.openstreetmap.org/way/69549437) | Córcega | asfalto | referencia | técnica | 5.065 | 215.3 | eudem25m / 25 | 48 | 9.48 | 51.16 | 1.01 | 31.50 |
| [corsica-294820258-3710548783](bank/corsica-294820258-3710548783.json) | [OSM 996096650](https://www.openstreetmap.org/way/996096650) | Córcega | asfalto | referencia | técnica | 6.248 | 380.7 | eudem25m / 25 | 70 | 11.21 | 0.00 | 0.00 | 0.00 |
| [corsica-294934059-3102090356](bank/corsica-294934059-3102090356.json) | [D 169](https://www.openstreetmap.org/way/1090702887) | Córcega | asfalto | referencia | mixta | 13.087 | 793.1 | eudem25m / 25 | 99 | 7.57 | 32.32 | 0.25 | 20.80 |
| [corsica-300434562-1241368137](bank/corsica-300434562-1241368137.json) | [D 4](https://www.openstreetmap.org/way/806193402) | Córcega | asfalto | referencia | técnica | 4.243 | 223.3 | eudem25m / 25 | 44 | 10.38 | 73.37 | 1.73 | 73.37 |
| [corsica-347456489-832380729](bank/corsica-347456489-832380729.json) | [D 245](https://www.openstreetmap.org/way/37617387) | Córcega | asfalto | referencia | técnica | 4.519 | 218.6 | eudem25m / 25 | 44 | 9.75 | 18.02 | 0.40 | 9.73 |
| [corsica-410793690-410794107](bank/corsica-410793690-410794107.json) | [D 41](https://www.openstreetmap.org/way/211244172) | Córcega | asfalto | referencia | mixta | 19.450 | 393.7 | eudem25m / 25 | 155 | 7.97 | 212.63 | 1.09 | 44.15 |
| [corsica-904481692-3431812575](bank/corsica-904481692-3431812575.json) | [D 339](https://www.openstreetmap.org/way/690819875) | Córcega | asfalto | referencia | técnica | 4.094 | 260.6 | eudem25m / 25 | 39 | 9.54 | 37.46 | 0.91 | 25.30 |
| [peloponnese-2217162033-2217311217](bank/peloponnese-2217162033-2217311217.json) | [Τρίκαλα - Μάννα](https://www.openstreetmap.org/way/211752326) | Peloponeso | asfalto | referencia | técnica | 4.815 | 296.1 | eudem25m / 25 | 46 | 9.56 | 20.59 | 0.43 | 20.59 |
| [peloponnese-2217346612-2225127145](bank/peloponnese-2217346612-2225127145.json) | [Χούνη - Κεφαλάρι](https://www.openstreetmap.org/way/222999152) | Peloponeso | asfalto | referencia | mixta | 8.966 | 204.1 | eudem25m / 25 | 71 | 7.92 | 0.00 | 0.00 | 0.00 |
| [peloponnese-2225264050-2225272328](bank/peloponnese-2225264050-2225272328.json) | [OSM 212708528](https://www.openstreetmap.org/way/212708528) | Peloponeso | asfalto | referencia | rápida | 8.305 | 157.1 | eudem25m / 25 | 31 | 3.73 | 0.00 | 0.00 | 0.00 |
| [peloponnese-2592860291-2592906517](bank/peloponnese-2592860291-2592906517.json) | [OSM 253352258](https://www.openstreetmap.org/way/253352258) | Peloponeso | tierra | referencia | mixta | 6.399 | 159.6 | eudem25m / 25 | 40 | 6.25 | 0.00 | 0.00 | 0.00 |
| [peloponnese-293120065-1651688249](bank/peloponnese-293120065-1651688249.json) | [OSM 26724357](https://www.openstreetmap.org/way/26724357) | Peloponeso | grava | referencia | mixta | 16.261 | 582.0 | eudem25m / 25 | 99 | 6.09 | 0.00 | 0.00 | 0.00 |
| [peloponnese-3999432592-3999435771](bank/peloponnese-3999432592-3999435771.json) | [OSM 397123266](https://www.openstreetmap.org/way/397123266) | Peloponeso | tierra | referencia | mixta | 6.740 | 301.9 | eudem25m / 25 | 52 | 7.72 | 0.00 | 0.00 | 0.00 |
| [peloponnese-4271417673-8746998048](bank/peloponnese-4271417673-8746998048.json) | [OSM 1165232702](https://www.openstreetmap.org/way/1165232702) | Peloponeso | tierra | referencia | mixta | 5.155 | 200.8 | eudem25m / 25 | 38 | 7.37 | 0.00 | 0.00 | 0.00 |
| [peloponnese-5803059206-5803114008](bank/peloponnese-5803059206-5803114008.json) | [OSM 613247712](https://www.openstreetmap.org/way/613247712) | Peloponeso | asfalto | referencia | técnica | 3.744 | 217.6 | eudem25m / 25 | 31 | 8.29 | 0.00 | 0.00 | 0.00 |
| [peloponnese-5803134161-6008887862](bank/peloponnese-5803134161-6008887862.json) | [OSM 1332580804](https://www.openstreetmap.org/way/1332580804) | Peloponeso | grava | referencia | mixta | 8.822 | 311.7 | eudem25m / 25 | 65 | 7.37 | 0.00 | 0.00 | 0.00 |
| [peloponnese-765319835-2776689560](bank/peloponnese-765319835-2776689560.json) | [OSM 965611844](https://www.openstreetmap.org/way/965611844) | Peloponeso | sin dato | referencia | técnica | 6.933 | 619.9 | eudem25m / 25 | 80 | 11.54 | 0.00 | 0.00 | 0.00 |
| [sevilla-1023155320-1401091511](bank/sevilla-1023155320-1401091511.json) | [Camino de Fuente del Arco a Puebla del Maestre](https://www.openstreetmap.org/way/88024982) | Sierras de Andalucía | asfalto | referencia | rápida | 4.807 | 189.1 | mdt05 / 5 | 13 | 2.71 | 0.00 | 0.00 | 0.00 |
| [sevilla-12112517633-12112517841](bank/sevilla-12112517633-12112517841.json) | [OSM 1307950258](https://www.openstreetmap.org/way/1307950258) | Sierras de Andalucía | tierra | referencia | técnica | 3.099 | 167.0 | mdt05 / 5 | 29 | 9.37 | 0.00 | 0.00 | 0.00 |
| [sevilla-2393725935-2393752061](bank/sevilla-2393725935-2393752061.json) | [C-421a](https://www.openstreetmap.org/way/183735081) | Sierras de Andalucía | sin dato | referencia | técnica | 9.711 | 331.0 | mdt05 / 5 | 92 | 9.47 | 0.00 | 0.00 | 0.00 |
| [sevilla-882673481-2616623242](bank/sevilla-882673481-2616623242.json) | [SE-179](https://www.openstreetmap.org/way/126371047) | Sierras de Andalucía | asfalto | referencia | técnica | 11.337 | 362.7 | mdt05 / 5 | 95 | 8.38 | 0.00 | 0.00 | 0.00 |
| [sevilla-9516634468-10300784939](bank/sevilla-9516634468-10300784939.json) | [OSM 1126507856](https://www.openstreetmap.org/way/1126507856) | Sierras de Andalucía | sin dato | referencia | técnica | 4.811 | 234.3 | mdt05 / 5 | 47 | 9.77 | 0.00 | 0.00 | 0.00 |
| [wales-114457194-5066284753](bank/wales-114457194-5066284753.json) | [OSM 519592955](https://www.openstreetmap.org/way/519592955) | Gales | sin dato | referencia | mixta | 7.159 | 156.1 | eudem25m / 25 | 51 | 7.13 | 5.87 | 0.08 | 5.87 |
| [wales-1191203876-1191272346](bank/wales-1191203876-1191272346.json) | [OSM 103165578](https://www.openstreetmap.org/way/103165578) | Gales | grava | referencia | mixta | 3.389 | 172.8 | eudem25m / 25 | 23 | 6.79 | 0.00 | 0.00 | 0.00 |
| [wales-1260034747-1831578080](bank/wales-1260034747-1831578080.json) | [Bwlch Esgair Gelli](https://www.openstreetmap.org/way/133906690) | Gales | sin dato | referencia | mixta | 15.721 | 254.7 | eudem25m / 25 | 107 | 6.81 | 28.04 | 0.18 | 17.34 |
| [wales-264492396-529083760](bank/wales-264492396-529083760.json) | [Strata Florida](https://www.openstreetmap.org/way/37090847) | Gales | sin dato | referencia | mixta | 8.258 | 150.8 | eudem25m / 25 | 64 | 7.75 | 0.00 | 0.00 | 0.00 |
| [wales-529083776-1377867233](bank/wales-529083776-1377867233.json) | [Strata Florida](https://www.openstreetmap.org/way/123625013) | Gales | grava | referencia | mixta | 17.208 | 267.4 | eudem25m / 25 | 107 | 6.22 | 10.01 | 0.06 | 10.01 |
| [wales-584107644-1417931242](bank/wales-584107644-1417931242.json) | [OSM 128273303](https://www.openstreetmap.org/way/128273303) | Gales | grava | referencia | rápida | 3.606 | 184.3 | eudem25m / 25 | 20 | 5.55 | 0.00 | 0.00 | 0.00 |
| [wales-585588896-6238018208](bank/wales-585588896-6238018208.json) | [OSM 103155655](https://www.openstreetmap.org/way/103155655) | Gales | grava | referencia | rápida | 7.154 | 159.9 | eudem25m / 25 | 30 | 4.20 | 15.27 | 0.21 | 15.27 |
| [wales-6249544120-8704734816](bank/wales-6249544120-8704734816.json) | [Wind Farm Service road](https://www.openstreetmap.org/way/939744248) | Gales | grava | referencia | rápida | 4.347 | 162.2 | eudem25m / 25 | 14 | 3.22 | 0.00 | 0.00 | 0.00 |
| [wales-765600749-13908469900](bank/wales-765600749-13908469900.json) | [OSM 1053927504](https://www.openstreetmap.org/way/1053927504) | Gales | sin dato | referencia | técnica | 6.164 | 178.2 | eudem25m / 25 | 51 | 8.28 | 16.53 | 0.27 | 16.53 |

### Separación y fiabilidad de los radios en planta

Distancias eje a eje, ruido de OSM ±2 m. Los dos valores de s y los pasos entre nodos están en metros. Fallos indica semillas con conteo incorrecto de 40.


| Id | Mín. m ±2 | s₁ | s₂ | Paso mediano | p90 | Ensayo min–max | Fallos | Radio |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| alps-255754994-1250078601 | 10.354 | 832.000 | 890.000 | 11.11 | 32.96 | 11.1–33.0 | 1 | diagnóstico |
| alps-260690021-1583310359 | 8.222 | 2720.375 | 2795.000 | 14.86 | 33.13 | 14.8–33.2 | 1 | diagnóstico |
| alps-261723032-261723186 | 7.792 | 1662.949 | 1779.000 | 8.94 | 24.06 | 8.9–24.1 | 1 | diagnóstico |
| alps-275027126-293182820 | 8.772 | 2811.695 | 2880.000 | 13.25 | 31.26 | 13.2–31.3 | 0 | perfil |
| alps-275668395-1616001015 | 11.231 | 428.698 | 478.699 | 14.54 | 34.15 | 14.5–34.2 | 1 | diagnóstico |
| alps-276506572-276840267 | 7.853 | 277.000 | 389.012 | 13.49 | 33.07 | 13.4–33.1 | 1 | diagnóstico |
| alps-283291828-421446309 | 9.978 | 7498.000 | 7575.967 | 11.88 | 45.95 | 11.8–46.0 | 1 | diagnóstico |
| alps-299489126-5389797965 | 6.850 | 242.768 | 332.000 | 5.96 | 16.43 | — | — | perfil |
| alps-841660077-2524460454 | 16.463 | 347.158 | 400.000 | 9.91 | 31.53 | 9.9–31.6 | 1 | diagnóstico |
| canary-1139382577-1200682998 | 19.284 | 5887.000 | 5992.660 | 15.04 | 30.24 | 15.0–30.3 | 0 | perfil |
| canary-1193255211-1918453262 | 9.413 | 13006.000 | 13086.804 | 14.45 | 39.12 | 14.4–39.2 | 0 | perfil |
| canary-1776418885-3376551409 | 9.580 | 1320.610 | 1370.611 | 15.55 | 28.86 | 15.5–28.9 | 0 | perfil |
| canary-2481724157-11299485157 | 9.018 | 4839.000 | 4941.487 | 16.86 | 44.59 | 16.8–44.6 | 3 | diagnóstico |
| canary-267389365-301958439 | 25.707 | 4144.000 | 4350.142 | 16.05 | 50.88 | 16.0–50.9 | 0 | perfil |
| canary-267972872-3027475127 | 8.648 | 7884.938 | 7934.939 | 11.09 | 28.67 | 11.0–28.7 | 1 | diagnóstico |
| canary-278254037-1200681452 | 6.842 | 4712.669 | 4762.670 | 14.54 | 35.57 | 14.5–35.6 | 2 | diagnóstico |
| canary-411809440-411810942 | 15.255 | 7474.029 | 7524.030 | 10.35 | 27.23 | 10.3–27.3 | 1 | diagnóstico |
| canary-94256131-13423985006 | 7.934 | 4865.000 | 4984.387 | 10.09 | 25.71 | 10.0–25.8 | 0 | perfil |
| cordoba-4103702952-6073828851 | 34.020 | 4994.698 | 5044.699 | 11.85 | 32.55 | 11.8–32.6 | 0 | perfil |
| cordoba-4419053360-4419057416 | 24.517 | 2126.617 | 2176.618 | 52.87 | 109.09 | 52.8–109.1 | 4 | diagnóstico |
| cordoba-489333740-2536770607 | 19.393 | 21317.650 | 21367.651 | 22.67 | 47.99 | 22.6–48.0 | 0 | perfil |
| cordoba-9332665596-9332833290 | 18.817 | 2454.640 | 2504.641 | 5.13 | 13.47 | — | — | perfil |
| cordoba-9332832433-9334054292 | 15.652 | 3243.000 | 3293.001 | 3.47 | 9.37 | — | — | perfil |
| corsica-1241369580-7538968238 | 29.695 | 1567.932 | 1617.933 | 12.43 | 29.54 | 12.4–29.6 | 1 | diagnóstico |
| corsica-1840644433-7895029757 | 37.574 | 1492.353 | 1542.354 | 16.93 | 40.62 | 16.9–40.7 | 0 | perfil |
| corsica-266179344-9244097105 | 31.911 | 2789.750 | 2839.751 | 15.11 | 32.83 | 15.1–32.9 | 1 | diagnóstico |
| corsica-294820258-3710548783 | 12.386 | 4591.346 | 4641.347 | 16.04 | 28.00 | 16.0–28.1 | 0 | perfil |
| corsica-294934059-3102090356 | 12.376 | 1599.309 | 1694.000 | 18.45 | 45.99 | 18.4–46.0 | 2 | diagnóstico |
| corsica-300434562-1241368137 | 17.376 | 2548.000 | 2631.803 | 12.62 | 30.53 | 12.6–30.6 | 0 | perfil |
| corsica-347456489-832380729 | 15.337 | 3874.529 | 3927.000 | 14.27 | 28.69 | 14.2–28.7 | 0 | perfil |
| corsica-410793690-410794107 | 7.310 | 15968.534 | 16018.535 | 14.76 | 35.34 | 14.7–35.4 | 2 | diagnóstico |
| corsica-904481692-3431812575 | 28.963 | 2298.314 | 2348.315 | 10.95 | 31.76 | 10.9–31.8 | 0 | perfil |
| peloponnese-2217162033-2217311217 | 20.033 | 4297.267 | 4347.268 | 10.18 | 17.21 | — | — | perfil |
| peloponnese-2217346612-2225127145 | 26.989 | 4463.217 | 4513.218 | 11.85 | 24.47 | 11.8–24.5 | 0 | perfil |
| peloponnese-2225264050-2225272328 | 38.085 | 7411.568 | 7461.569 | 16.46 | 32.25 | 16.4–32.3 | 0 | perfil |
| peloponnese-2592860291-2592906517 | 37.618 | 6235.306 | 6285.307 | 17.74 | 26.79 | 17.7–26.8 | 0 | perfil |
| peloponnese-293120065-1651688249 | 19.263 | 3357.000 | 3439.235 | 18.55 | 36.19 | 18.5–36.2 | 0 | perfil |
| peloponnese-3999432592-3999435771 | 12.005 | 6157.383 | 6207.384 | 18.22 | 37.34 | 18.2–37.4 | 0 | perfil |
| peloponnese-4271417673-8746998048 | 28.691 | 2583.510 | 2633.511 | 10.63 | 24.20 | 10.6–24.3 | 2 | diagnóstico |
| peloponnese-5803059206-5803114008 | 17.448 | 1596.409 | 1646.410 | 13.41 | 27.08 | 13.4–27.1 | 1 | diagnóstico |
| peloponnese-5803134161-6008887862 | 13.039 | 8305.725 | 8381.000 | 16.99 | 43.95 | 16.9–44.0 | 1 | diagnóstico |
| peloponnese-765319835-2776689560 | 13.447 | 2524.595 | 2574.596 | 14.59 | 31.31 | 14.5–31.4 | 2 | diagnóstico |
| sevilla-1023155320-1401091511 | 45.489 | 66.732 | 116.733 | 54.08 | 176.63 | 54.0–176.7 | 19 | diagnóstico |
| sevilla-12112517633-12112517841 | 38.908 | 3049.326 | 3099.327 | 12.17 | 20.94 | 12.1–21.0 | 0 | perfil |
| sevilla-2393725935-2393752061 | 38.119 | 5204.228 | 5254.229 | 22.19 | 46.13 | 22.1–46.2 | 2 | diagnóstico |
| sevilla-882673481-2616623242 | 31.489 | 8775.432 | 8825.433 | 18.91 | 46.44 | 18.9–46.5 | 0 | perfil |
| sevilla-9516634468-10300784939 | 22.601 | 981.570 | 1031.571 | 31.68 | 63.87 | 31.6–63.9 | 3 | diagnóstico |
| wales-114457194-5066284753 | 35.213 | 2347.409 | 2397.410 | 15.07 | 37.38 | 15.0–37.4 | 1 | diagnóstico |
| wales-1191203876-1191272346 | 44.017 | 3168.243 | 3218.244 | 7.03 | 13.96 | — | — | perfil |
| wales-1260034747-1831578080 | 26.212 | 3372.327 | 3422.328 | 20.12 | 55.15 | 20.1–55.2 | 0 | perfil |
| wales-264492396-529083760 | 39.177 | 1581.000 | 1631.001 | 11.15 | 22.18 | 11.1–22.2 | 2 | diagnóstico |
| wales-529083776-1377867233 | 34.129 | 15402.662 | 15452.663 | 19.12 | 46.34 | 19.1–46.4 | 0 | perfil |
| wales-584107644-1417931242 | 47.931 | 2739.806 | 2789.807 | 36.59 | 73.77 | 36.5–73.8 | 0 | perfil |
| wales-585588896-6238018208 | 42.340 | 3153.250 | 3203.251 | 32.30 | 78.94 | 32.3–79.0 | 0 | perfil |
| wales-6249544120-8704734816 | 45.207 | 3194.381 | 3244.382 | 31.28 | 61.86 | 31.2–61.9 | 2 | diagnóstico |
| wales-765600749-13908469900 | 35.739 | 530.186 | 580.187 | 15.76 | 36.77 | 15.7–36.8 | 1 | diagnóstico |

## Finlandia central · fuera de montaña

6 carreteras y 46.962 km. Los puentes y túneles ocupan 32.70 m (0.070 %). El intervalo continuo mayor mide 19.95 m en finland-808641339-808643644.


| Ficha | Vía | Región | Firme | Tipo | Personalidad | km | Rango m | Fuente / m | Cambios | Por km | Excl. m | Excl. % | Mayor m |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| [finland-1630507904-6538302270](bank/finland-1630507904-6538302270.json) | [Köntintie](https://www.openstreetmap.org/way/696250442) | Finlandia central | grava | referencia | mixta | 5.466 | 63.4 | eudem25m / 25 | 35 | 6.40 | 0.00 | 0.00 | 0.00 |
| [finland-1630508532-1630508654](bank/finland-1630508532-1630508654.json) | [Vuorisjärventie](https://www.openstreetmap.org/way/150131818) | Finlandia central | grava | referencia | mixta | 4.815 | 33.2 | eudem25m / 25 | 32 | 6.65 | 0.00 | 0.00 | 0.00 |
| [finland-808636071-1630508868](bank/finland-808636071-1630508868.json) | [Salavamäentie](https://www.openstreetmap.org/way/150131805) | Finlandia central | grava | referencia | mixta | 3.536 | 43.6 | eudem25m / 25 | 22 | 6.22 | 0.00 | 0.00 | 0.00 |
| [finland-808637435-808642408](bank/finland-808637435-808642408.json) | [Ouninpohjantie](https://www.openstreetmap.org/way/77121546) | Finlandia central | grava | referencia | rápida | 13.373 | 79.6 | eudem25m / 25 | 64 | 4.79 | 0.00 | 0.00 | 0.00 |
| [finland-808640064-808640424](bank/finland-808640064-808640424.json) | [Pitkäjärventie](https://www.openstreetmap.org/way/909344113) | Finlandia central | grava | referencia | rápida | 8.499 | 96.9 | eudem25m / 25 | 48 | 5.65 | 12.74 | 0.15 | 12.74 |
| [finland-808641339-808643644](bank/finland-808641339-808643644.json) | [Okskulmantie](https://www.openstreetmap.org/way/66942106) | Finlandia central | grava | referencia | rápida | 11.274 | 92.3 | eudem25m / 25 | 48 | 4.26 | 19.95 | 0.18 | 19.95 |

### Separación y fiabilidad de los radios en planta

Distancias eje a eje, ruido de OSM ±2 m. Los dos valores de s y los pasos entre nodos están en metros. Fallos indica semillas con conteo incorrecto de 40.


| Id | Mín. m ±2 | s₁ | s₂ | Paso mediano | p90 | Ensayo min–max | Fallos | Radio |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| finland-1630507904-6538302270 | 33.607 | 1874.888 | 1924.889 | 40.57 | 120.18 | 40.5–120.2 | 5 | diagnóstico |
| finland-1630508532-1630508654 | 43.579 | 2193.070 | 2243.071 | 22.66 | 48.95 | 22.6–49.0 | 0 | perfil |
| finland-808636071-1630508868 | 45.536 | 2609.530 | 2659.531 | 21.52 | 42.07 | 21.5–42.1 | 1 | diagnóstico |
| finland-808637435-808642408 | 47.064 | 3439.964 | 3489.965 | 34.15 | 57.34 | 34.1–57.4 | 1 | diagnóstico |
| finland-808640064-808640424 | 40.969 | 8443.464 | 8493.465 | 32.27 | 55.85 | 32.2–55.9 | 1 | diagnóstico |
| finland-808641339-808643644 | 46.472 | 10527.339 | 10577.340 | 41.01 | 69.17 | 41.0–69.2 | 0 | perfil |

## Distribuciones

Clases [a,b). Los conteos de las columnas se dividen por N para obtener p. Los intervalos vecinos se unen hasta tener cinco casos. La última arista supera el máximo, también en giros de más de 270°. Un giro inferior a 12° se pierde en el ruido. Dos curvas del mismo sentido separadas por hasta 40 m se unen. Son suelos del analizador map. El radio de la horquilla sintética sale ×1,4–1,6. No trasladar esos sesgos al generador.

Se miden las rectas interiores de cada traza. Los pares se codifican con o = sentido contrario (0) y s = mismo sentido (1). En los tríos se guardan las dos transiciones oo, os, so y ss (0, 1, 2 y 3) y sus dos distancias en orden. turn_radius_from agrupa radios por giro en [12,45), [45,90), [90,150) y [150,+∞). Cada ficha conserva el giro y el radio unidos. Las pendientes se expresan en m/m.

### Montaña · vertical de eudem25m

| Medida | N | Aristas | Conteos | Bajo suelo |
| --- | --- | --- | --- | --- |
| grade | 20715 | -1.04 -0.4 -0.3 -0.25 -0.2 -0.18 -0.16 -0.14 -0.12 -0.1 -0.09 -0.08 -0.07 -0.06 -0.05 -0.04 -0.03 -0.02 -0.01 0 0.01 0.02 0.03 0.04 0.05 0.06 0.07 0.08 0.09 0.1 0.12 0.14 0.16 0.18 0.2 0.25 0.3 0.4 0.5 2 | 53 126 151 315 259 336 438 575 796 459 428 532 581 623 647 661 762 820 821 879 846 799 818 789 702 743 577 604 546 868 733 572 442 353 544 271 185 32 29 | 0 |
| grade_abs | 20715 | 0 0.01 0.02 0.03 0.04 0.05 0.06 0.07 0.08 0.09 0.1 0.12 0.14 0.16 0.18 0.2 0.25 0.3 0.4 0.5 2 | 1699 1667 1561 1479 1436 1325 1324 1109 1032 1005 1664 1308 1010 778 612 859 422 311 60 54 | 0 |
| vertical_radius_convex_m | 1702 | 0 50 75 100 125 150 200 250 300 400 600 800 1000 1500 2000 3000 5000 | 10 24 74 90 61 167 144 129 189 263 151 93 155 68 66 18 | 0 |
| vertical_radius_concave_m | 1689 | 0 50 75 100 125 150 200 250 300 400 600 800 1000 1500 2000 3000 7264 | 10 26 61 96 82 138 130 142 204 266 153 117 145 63 39 17 | 0 |

### Montaña · vertical de mdt05

| Medida | N | Aristas | Conteos | Bajo suelo |
| --- | --- | --- | --- | --- |
| grade | 64692 | -1.01 -0.4 -0.3 -0.25 -0.2 -0.18 -0.16 -0.14 -0.12 -0.1 -0.09 -0.08 -0.07 -0.06 -0.05 -0.04 -0.03 -0.02 -0.01 0 0.01 0.02 0.03 0.04 0.05 0.06 0.07 0.08 0.09 0.1 0.12 0.14 0.16 0.18 0.2 0.25 0.3 0.4 0.5 1 | 37 140 191 480 466 791 1218 1897 2827 1875 2097 2303 2271 2280 2273 2391 2518 2636 3383 4019 3784 3176 2714 2558 2440 2306 2256 1909 1602 2236 1365 837 538 359 318 134 35 10 22 | 0 |
| grade_abs | 64692 | 0 0.01 0.02 0.03 0.04 0.05 0.06 0.07 0.08 0.09 0.1 0.12 0.14 0.16 0.18 0.2 0.25 0.3 0.4 0.5 2 | 7402 6420 5693 5106 4831 4720 4577 4559 4006 3477 5062 3263 2055 1329 825 798 325 175 32 37 | 0 |
| vertical_radius_convex_m | 7264 | 0 25 50 75 100 125 150 200 250 300 400 600 800 5000 | 58 494 1201 1304 938 694 861 544 397 417 301 39 16 | 0 |
| vertical_radius_concave_m | 7274 | 0 25 50 75 100 125 150 200 250 300 400 600 800 5000 | 53 464 1208 1308 973 730 909 531 352 394 295 47 10 | 0 |

### Finlandia, aparte · vertical de eudem25m

| Medida | N | Aristas | Conteos | Bajo suelo |
| --- | --- | --- | --- | --- |
| grade | 3753 | -0.5 -0.18 -0.16 -0.14 -0.12 -0.1 -0.09 -0.08 -0.07 -0.06 -0.05 -0.04 -0.03 -0.02 -0.01 0 0.01 0.02 0.03 0.04 0.05 0.06 0.07 0.08 0.09 0.1 0.12 0.14 0.16 0.5 | 13 6 9 16 39 36 37 53 56 80 103 158 210 283 695 879 345 184 146 94 82 63 44 44 10 29 12 13 14 | 0 |
| grade_abs | 3753 | 0 0.01 0.02 0.03 0.04 0.05 0.06 0.07 0.08 0.09 0.1 0.12 0.14 0.16 0.18 0.2 0.5 | 1574 628 394 304 197 162 119 97 81 46 68 28 22 16 10 7 | 0 |
| vertical_radius_convex_m | 154 | 0 300 400 600 800 1000 1500 2000 3000 5000 6876 | 6 10 14 14 13 26 20 18 22 11 | 0 |
| vertical_radius_concave_m | 164 | 0 400 600 800 1000 1500 2000 3000 5000 7849 | 10 24 14 9 27 13 33 22 12 | 0 |

### Montaña · todos

| Medida | N | Aristas | Conteos | Bajo suelo |
| --- | --- | --- | --- | --- |
| turn_angle_deg | 3357 | 12 20 30 45 60 90 120 150 180 210 270 359 | 465 477 595 437 614 327 174 141 77 44 6 | 0 |
| turn_radius_min_m | 1755 | 0 15 20 25 30 40 50 60 80 100 150 200 300 1000 | 56 28 56 77 180 184 180 284 211 292 126 66 15 | 0 |
| curve_gap_m | 3301 | 0 10 60 80 120 160 250 400 1136 | 2874 122 96 77 53 50 17 12 | 0 |
| curves_per_km | 56 | 0 6 7 8 9 10 16 | 5 7 13 7 13 11 | 0 |
| pair_pattern | 3301 | 0 1 2 | 3100 201 | 0 |
| pair_same_gap_m | 201 | 40 60 80 120 160 250 1000 | 82 41 30 18 16 14 | 0 |
| pair_opposite_gap_m | 3100 | 0 10 60 80 120 160 250 400 1136 | 2874 40 55 47 35 34 6 9 | 0 |
| trio_pattern | 3245 | 0 1 2 3 4 | 2864 184 186 11 | 0 |
| grade | 64692 | -1.01 -0.4 -0.3 -0.25 -0.2 -0.18 -0.16 -0.14 -0.12 -0.1 -0.09 -0.08 -0.07 -0.06 -0.05 -0.04 -0.03 -0.02 -0.01 0 0.01 0.02 0.03 0.04 0.05 0.06 0.07 0.08 0.09 0.1 0.12 0.14 0.16 0.18 0.2 0.25 0.3 0.4 0.5 1 | 37 140 191 480 466 791 1218 1897 2827 1875 2097 2303 2271 2280 2273 2391 2518 2636 3383 4019 3784 3176 2714 2558 2440 2306 2256 1909 1602 2236 1365 837 538 359 318 134 35 10 22 | 0 |
| grade_abs | 64692 | 0 0.01 0.02 0.03 0.04 0.05 0.06 0.07 0.08 0.09 0.1 0.12 0.14 0.16 0.18 0.2 0.25 0.3 0.4 0.5 2 | 7402 6420 5693 5106 4831 4720 4577 4559 4006 3477 5062 3263 2055 1329 825 798 325 175 32 37 | 0 |
| vertical_radius_convex_m | 7264 | 0 25 50 75 100 125 150 200 250 300 400 600 800 5000 | 58 494 1201 1304 938 694 861 544 397 417 301 39 16 | 0 |
| vertical_radius_concave_m | 7274 | 0 25 50 75 100 125 150 200 250 300 400 600 800 5000 | 53 464 1208 1308 973 730 909 531 352 394 295 47 10 | 0 |
| trio_oo_gap1_m | 2864 | 0 10 60 80 120 160 250 1000 | 2665 36 50 43 31 28 11 | 0 |
| trio_oo_gap2_m | 2864 | 0 10 60 80 120 160 250 400 1136 | 2664 36 48 42 32 28 6 8 | 0 |
| trio_os_gap1_m | 184 | 0 10 80 160 1136 | 162 6 7 9 | 0 |
| trio_os_gap2_m | 184 | 40 60 80 120 160 250 1000 | 79 35 28 17 12 13 | 0 |
| trio_so_gap1_m | 186 | 40 60 80 120 160 250 1000 | 77 39 27 16 14 13 | 0 |
| trio_so_gap2_m | 186 | 0 10 80 120 1000 | 164 9 5 8 | 0 |
| trio_ss_gap1_m | 11 | 40 80 1000 | 5 6 | 0 |
| trio_ss_gap2_m | 11 | 40 80 1000 | 6 5 | 0 |
| turn_radius_from_12_m | 794 | 0 50 60 80 100 150 200 300 1000 | 15 54 159 140 235 113 63 15 | 0 |
| turn_radius_from_45_m | 569 | 0 25 30 40 50 60 80 100 150 1000 | 5 23 100 120 100 100 57 50 14 | 0 |
| turn_radius_from_90_m | 269 | 0 20 25 30 40 50 60 80 100 1000 | 17 37 42 63 43 22 24 12 9 | 0 |
| turn_radius_from_150_m | 123 | 0 15 20 25 30 40 50 1000 | 52 14 15 12 15 8 7 | 0 |

### Montaña · asfalto

| Medida | N | Aristas | Conteos | Bajo suelo |
| --- | --- | --- | --- | --- |
| turn_angle_deg | 2230 | 12 20 30 45 60 90 120 150 180 210 270 359 | 283 282 389 277 407 236 133 108 68 41 6 | 0 |
| turn_radius_min_m | 1180 | 0 15 20 25 30 40 50 60 80 100 150 200 300 1000 | 44 20 51 64 142 128 131 197 136 160 64 33 10 | 0 |
| curve_gap_m | 2195 | 0 10 60 80 120 160 250 1136 | 1955 70 65 42 26 23 14 | 0 |
| curves_per_km | 35 | 0 8 9 10 16 | 10 6 10 9 | 0 |
| pair_pattern | 2195 | 0 1 2 | 2084 111 | 0 |
| pair_same_gap_m | 111 | 40 60 80 120 160 250 1000 | 49 21 15 10 7 9 | 0 |
| pair_opposite_gap_m | 2084 | 0 10 60 80 120 160 250 1136 | 1955 21 44 27 16 16 5 | 0 |
| trio_pattern | 2160 | 0 1 2 4 | 1946 105 109 | 0 |
| grade | 52186 | -1.01 -0.4 -0.3 -0.25 -0.2 -0.18 -0.16 -0.14 -0.12 -0.1 -0.09 -0.08 -0.07 -0.06 -0.05 -0.04 -0.03 -0.02 -0.01 0 0.01 0.02 0.03 0.04 0.05 0.06 0.07 0.08 0.09 0.1 0.12 0.14 0.16 0.18 0.2 0.25 0.3 0.4 0.5 1 | 21 34 82 254 285 480 830 1387 2125 1434 1623 1824 1813 1825 1808 1942 2047 2236 2896 3568 3439 2838 2368 2242 2134 2028 1960 1617 1309 1723 912 460 266 159 133 41 16 8 19 | 0 |
| grade_abs | 52186 | 0 0.01 0.02 0.03 0.04 0.05 0.06 0.07 0.08 0.09 0.1 0.12 0.14 0.16 0.18 0.2 0.25 0.3 0.4 0.5 2 | 6464 5675 4884 4311 4050 3959 3841 3784 3240 2743 3847 2300 1290 746 444 387 123 50 15 33 | 0 |
| vertical_radius_convex_m | 5838 | 0 25 50 75 100 125 150 200 250 300 400 600 800 5000 | 52 377 882 997 740 571 714 470 336 368 278 38 15 | 0 |
| vertical_radius_concave_m | 5856 | 0 25 50 75 100 125 150 200 250 300 400 600 800 5000 | 45 367 865 995 777 593 763 462 304 357 275 43 10 | 0 |
| trio_oo_gap1_m | 1946 | 0 10 60 80 120 160 1000 | 1828 19 42 25 14 18 | 0 |
| trio_oo_gap2_m | 1946 | 0 10 60 80 120 160 250 1136 | 1826 19 41 26 15 14 5 | 0 |
| trio_os_gap1_m | 105 | 0 10 1136 | 97 8 | 0 |
| trio_os_gap2_m | 105 | 40 60 80 120 160 250 1000 | 48 19 14 10 6 8 | 0 |
| trio_so_gap1_m | 106 | 40 60 80 120 160 250 1000 | 48 20 15 9 6 8 | 0 |
| trio_so_gap2_m | 106 | 0 10 1000 | 99 7 | 0 |
| turn_radius_from_12_m | 505 | 0 50 60 80 100 150 200 300 1000 | 14 47 115 98 130 60 31 10 | 0 |
| turn_radius_from_45_m | 378 | 0 30 40 50 60 80 100 150 1000 | 23 82 81 68 64 30 25 5 | 0 |
| turn_radius_from_90_m | 200 | 0 20 25 30 40 50 60 80 100 1000 | 10 32 34 50 30 13 18 7 6 | 0 |
| turn_radius_from_150_m | 97 | 0 15 20 25 30 40 1000 | 43 11 15 11 8 9 | 0 |

### Montaña · grava

| Medida | N | Aristas | Conteos | Bajo suelo |
| --- | --- | --- | --- | --- |
| turn_angle_deg | 358 | 12 20 30 45 60 90 120 150 180 270 | 60 71 58 40 68 31 11 13 6 | 0 |
| turn_radius_min_m | 279 | 0 15 30 40 50 60 80 100 150 200 1000 | 6 9 14 26 25 40 34 70 34 21 | 0 |
| curve_gap_m | 351 | 0 10 60 80 120 160 250 1000 | 279 15 10 15 12 12 8 | 0 |
| curves_per_km | 7 | 0 16 | 7 | 0 |
| pair_pattern | 351 | 0 1 2 | 316 35 | 0 |
| pair_same_gap_m | 35 | 40 60 80 120 160 1000 | 11 5 6 5 8 | 0 |
| pair_opposite_gap_m | 316 | 0 10 80 120 160 250 1000 | 279 9 9 7 7 5 | 0 |
| trio_pattern | 344 | 0 1 2 4 | 279 30 35 | 0 |
| trio_oo_gap1_m | 279 | 0 10 80 120 160 1000 | 252 7 7 6 7 | 0 |
| trio_oo_gap2_m | 279 | 0 10 80 120 160 1000 | 251 7 7 6 8 | 0 |
| trio_os_gap1_m | 30 | 0 10 1000 | 21 9 | 0 |
| trio_os_gap2_m | 30 | 40 60 80 120 1000 | 11 5 5 9 | 0 |
| trio_so_gap1_m | 32 | 40 60 80 120 1000 | 10 5 5 12 | 0 |
| trio_so_gap2_m | 32 | 0 10 1000 | 24 8 | 0 |
| turn_radius_from_12_m | 142 | 0 60 80 100 150 200 1000 | 5 17 13 56 30 21 | 0 |
| turn_radius_from_45_m | 89 | 0 40 50 60 80 100 1000 | 8 16 16 18 16 15 | 0 |
| turn_radius_from_90_m | 32 | 0 30 50 80 1000 | 5 12 8 7 | 0 |
| turn_radius_from_150_m | 16 | 0 15 1000 | 6 10 | 0 |

### Montaña · tierra

| Medida | N | Aristas | Conteos | Bajo suelo |
| --- | --- | --- | --- | --- |
| turn_angle_deg | 227 | 12 20 30 45 60 90 120 150 270 | 33 35 38 30 43 25 12 11 | 0 |
| turn_radius_min_m | 189 | 0 15 20 30 40 50 60 80 100 150 200 1000 | 6 5 11 14 21 19 31 20 42 13 7 | 0 |
| curve_gap_m | 221 | 0 10 60 80 160 1000 | 180 12 10 11 8 | 0 |
| curves_per_km | 6 | 0 16 | 6 | 0 |
| pair_pattern | 221 | 0 1 2 | 199 22 | 0 |
| pair_same_gap_m | 22 | 40 60 80 1000 | 7 8 7 | 0 |
| pair_opposite_gap_m | 199 | 0 10 60 1000 | 180 5 14 | 0 |
| trio_pattern | 215 | 0 1 2 4 | 176 18 21 | 0 |
| grade | 4824 | -0.5 -0.3 -0.25 -0.2 -0.18 -0.16 -0.14 -0.12 -0.1 -0.09 -0.08 -0.07 -0.06 -0.05 -0.04 -0.03 -0.02 -0.01 0 0.01 0.02 0.03 0.04 0.05 0.06 0.07 0.08 0.09 0.1 0.12 0.14 0.16 0.18 0.2 0.25 0.5 | 13 17 69 98 171 224 280 342 193 189 179 152 151 170 127 161 123 172 163 109 103 107 86 104 80 86 82 99 177 183 198 164 118 98 36 | 0 |
| grade_abs | 4824 | 0 0.01 0.02 0.03 0.04 0.05 0.06 0.07 0.08 0.09 0.1 0.12 0.14 0.16 0.18 0.2 0.25 0.3 0.5 | 335 232 264 234 256 255 232 265 271 292 519 463 422 335 216 167 51 15 | 0 |
| vertical_radius_convex_m | 547 | 0 50 75 100 125 150 200 250 300 400 5000 | 52 120 122 70 47 61 19 27 21 8 | 0 |
| vertical_radius_concave_m | 551 | 0 50 75 100 125 150 200 250 300 400 5000 | 41 127 125 83 51 53 23 18 18 12 | 0 |
| trio_oo_gap1_m | 176 | 0 10 80 1000 | 159 5 12 | 0 |
| trio_oo_gap2_m | 176 | 0 10 80 1000 | 160 5 11 | 0 |
| trio_os_gap1_m | 18 | 0 1000 | 18 | 0 |
| trio_os_gap2_m | 18 | 40 60 80 1000 | 6 5 7 | 0 |
| trio_so_gap1_m | 18 | 40 60 80 1000 | 5 8 5 | 0 |
| trio_so_gap2_m | 18 | 0 1000 | 18 | 0 |
| turn_radius_from_12_m | 83 | 0 80 100 150 200 1000 | 22 12 31 11 7 | 0 |
| turn_radius_from_45_m | 69 | 0 40 50 60 80 100 1000 | 9 18 12 10 7 13 | 0 |
| turn_radius_from_90_m | 28 | 0 20 30 40 1000 | 6 8 6 8 | 0 |
| turn_radius_from_150_m | 9 | 0 1000 | 9 | 0 |

### técnica · todos

| Medida | N | Aristas | Conteos | Bajo suelo |
| --- | --- | --- | --- | --- |
| technical_turn_angle_deg | 1725 | 12 20 30 45 60 90 120 150 180 210 359 | 228 222 307 235 296 173 95 88 49 32 | 0 |
| technical_turn_radius_min_m | 690 | 0 15 20 25 30 40 50 60 80 100 150 200 1000 | 37 17 32 44 85 73 95 113 72 88 27 7 | 0 |
| technical_curve_gap_m | 1694 | 0 10 60 80 120 160 1000 | 1538 62 46 27 10 11 | 0 |
| technical_curves_per_km | 31 | 0 9 10 16 | 7 13 11 | 0 |
| technical_pair_pattern | 1694 | 0 1 2 | 1623 71 | 0 |
| technical_pair_same_gap_m | 71 | 40 60 80 120 1000 | 37 17 9 8 | 0 |
| technical_pair_opposite_gap_m | 1623 | 0 10 60 80 120 160 1000 | 1538 25 29 18 7 6 | 0 |
| technical_trio_pattern | 1663 | 0 1 2 4 | 1527 68 68 | 0 |
| technical_grade | 35635 | -1.01 -0.4 -0.3 -0.25 -0.2 -0.18 -0.16 -0.14 -0.12 -0.1 -0.09 -0.08 -0.07 -0.06 -0.05 -0.04 -0.03 -0.02 -0.01 0 0.01 0.02 0.03 0.04 0.05 0.06 0.07 0.08 0.09 0.1 0.12 0.14 0.16 0.18 0.2 0.25 0.3 0.4 0.5 1 | 37 127 177 401 345 553 864 1298 1717 1010 1054 1145 1115 1079 1120 1152 1212 1302 1417 1537 1508 1573 1527 1562 1579 1501 1451 1196 1022 1571 966 570 357 222 207 98 31 10 22 | 0 |
| technical_grade_abs | 35635 | 0 0.01 0.02 0.03 0.04 0.05 0.06 0.07 0.08 0.09 0.1 0.12 0.14 0.16 0.18 0.2 0.25 0.3 0.4 0.5 2 | 2954 2810 2784 2680 2682 2658 2616 2596 2250 2032 3288 2264 1434 910 567 608 275 158 32 37 | 0 |
| technical_vertical_radius_convex_m | 4016 | 0 25 50 75 100 125 150 200 250 300 400 600 5000 | 52 361 713 658 547 376 451 315 208 198 124 13 | 0 |
| technical_vertical_radius_concave_m | 4006 | 0 25 50 75 100 125 150 200 250 300 400 600 5000 | 46 342 730 678 523 407 493 302 176 177 120 12 | 0 |
| technical_trio_oo_gap1_m | 1527 | 0 10 60 80 120 1000 | 1451 23 28 16 9 | 0 |
| technical_trio_oo_gap2_m | 1527 | 0 10 60 80 120 160 1000 | 1450 23 27 16 5 6 | 0 |
| technical_trio_os_gap1_m | 68 | 0 10 1000 | 62 6 | 0 |
| technical_trio_os_gap2_m | 68 | 40 60 80 120 1000 | 37 14 9 8 | 0 |
| technical_trio_so_gap1_m | 67 | 40 60 80 120 1000 | 36 16 8 7 | 0 |
| technical_trio_so_gap2_m | 67 | 0 10 1000 | 61 6 | 0 |
| technical_turn_radius_from_12_m | 283 | 0 50 60 80 100 150 200 1000 | 11 37 67 58 77 26 7 | 0 |
| technical_turn_radius_from_45_m | 212 | 0 30 40 50 60 80 100 1000 | 16 45 47 47 38 10 9 | 0 |
| technical_turn_radius_from_90_m | 124 | 0 20 25 30 40 50 60 80 1000 | 8 21 25 33 14 9 8 6 | 0 |
| technical_turn_radius_from_150_m | 71 | 0 15 20 25 30 40 1000 | 36 10 8 6 5 6 | 0 |

### mixta · todos

| Medida | N | Aristas | Conteos | Bajo suelo |
| --- | --- | --- | --- | --- |
| mixed_turn_angle_deg | 1524 | 12 20 30 45 60 90 120 150 180 210 299 | 212 231 272 193 299 148 73 51 27 18 | 0 |
| mixed_turn_radius_min_m | 984 | 0 15 20 25 30 40 50 60 80 100 150 200 300 1000 | 19 11 24 32 91 107 83 164 132 185 82 45 9 | 0 |
| mixed_curve_gap_m | 1504 | 0 10 60 80 120 160 250 400 1000 | 1267 57 42 45 40 31 12 10 | 0 |
| mixed_curves_per_km | 20 | 0 7 16 | 7 13 | 0 |
| mixed_pair_pattern | 1504 | 0 1 2 | 1389 115 | 0 |
| mixed_pair_same_gap_m | 115 | 40 60 80 120 160 250 1000 | 43 21 18 14 8 11 | 0 |
| mixed_pair_opposite_gap_m | 1389 | 0 10 60 80 120 160 250 1000 | 1267 14 21 27 26 23 11 | 0 |
| mixed_trio_pattern | 1484 | 0 1 2 3 4 | 1265 105 106 8 | 0 |
| mixed_grade | 27135 | -0.5 -0.3 -0.25 -0.2 -0.18 -0.16 -0.14 -0.12 -0.1 -0.09 -0.08 -0.07 -0.06 -0.05 -0.04 -0.03 -0.02 -0.01 0 0.01 0.02 0.03 0.04 0.05 0.06 0.07 0.08 0.09 0.1 0.12 0.14 0.16 0.18 0.2 0.25 0.5 | 13 14 79 121 238 342 584 989 749 890 1022 1025 1069 1050 1097 1172 1216 1779 2340 2193 1548 1155 975 844 790 789 702 566 653 395 267 181 137 111 40 | 0 |
| mixed_grade_abs | 27135 | 0 0.01 0.02 0.03 0.04 0.05 0.06 0.07 0.08 0.09 0.1 0.12 0.14 0.16 0.18 0.2 0.25 0.3 0.5 | 4119 3409 2720 2252 2025 1913 1815 1811 1592 1315 1641 980 609 419 258 190 50 17 | 0 |
| mixed_vertical_radius_convex_m | 3012 | 0 25 50 75 100 125 150 200 250 300 400 600 800 5000 | 6 129 440 586 360 295 376 220 178 209 173 28 12 | 0 |
| mixed_vertical_radius_concave_m | 3037 | 0 25 50 75 100 125 150 200 250 300 400 600 800 5000 | 7 121 443 564 405 287 390 220 171 214 170 36 9 | 0 |
| mixed_trio_oo_gap1_m | 1265 | 0 10 60 80 120 160 250 1000 | 1156 12 18 25 23 22 9 | 0 |
| mixed_trio_oo_gap2_m | 1265 | 0 10 60 80 120 160 250 1000 | 1159 13 16 24 25 17 11 | 0 |
| mixed_trio_os_gap1_m | 105 | 0 10 120 1000 | 93 6 6 | 0 |
| mixed_trio_os_gap2_m | 105 | 40 60 80 120 160 250 1000 | 40 19 16 13 6 11 | 0 |
| mixed_trio_so_gap1_m | 106 | 40 60 80 120 160 250 1000 | 39 21 16 12 7 11 | 0 |
| mixed_trio_so_gap2_m | 106 | 0 10 80 1000 | 92 6 8 | 0 |
| mixed_trio_ss_gap1_m | 8 | 40 1000 | 8 | 0 |
| mixed_trio_ss_gap2_m | 8 | 40 1000 | 8 | 0 |
| mixed_turn_radius_from_12_m | 457 | 0 60 80 100 150 200 300 1000 | 21 88 79 145 72 43 9 | 0 |
| mixed_turn_radius_from_45_m | 338 | 0 30 40 50 60 80 100 150 1000 | 11 53 71 52 60 44 37 10 | 0 |
| mixed_turn_radius_from_90_m | 140 | 0 20 25 30 40 50 60 80 100 1000 | 9 16 17 30 27 12 16 8 5 | 0 |
| mixed_turn_radius_from_150_m | 49 | 0 15 25 30 40 1000 | 16 11 6 8 8 | 0 |

### rápida · todos

| Medida | N | Aristas | Conteos | Bajo suelo |
| --- | --- | --- | --- | --- |
| fast_turn_angle_deg | 108 | 12 20 30 45 60 90 120 270 | 25 24 16 9 19 6 9 | 0 |
| fast_turn_radius_min_m | 81 | 0 40 60 80 100 150 200 300 1000 | 5 6 7 7 19 17 15 5 | 0 |
| fast_curve_gap_m | 103 | 0 10 80 120 250 1136 | 69 11 5 12 6 | 0 |
| fast_curves_per_km | 5 | 0 16 | 5 | 0 |
| fast_pair_pattern | 103 | 0 1 2 | 88 15 | 0 |
| fast_pair_same_gap_m | 15 | 40 80 1000 | 5 10 | 0 |
| fast_pair_opposite_gap_m | 88 | 0 10 80 1136 | 69 6 13 | 0 |
| fast_trio_pattern | 98 | 0 1 2 4 | 72 11 15 | 0 |
| fast_grade | 1922 | -0.5 -0.14 -0.12 -0.1 -0.09 -0.08 -0.07 -0.06 -0.05 -0.04 -0.03 -0.02 -0.01 0 0.01 0.02 0.03 0.04 0.05 0.06 0.07 0.08 0.09 0.1 0.5 | 12 15 121 116 153 136 131 132 103 142 134 118 187 142 83 55 32 21 17 15 16 11 14 16 | 0 |
| fast_grade_abs | 1922 | 0 0.01 0.02 0.03 0.04 0.05 0.06 0.07 0.08 0.09 0.1 0.12 0.14 0.5 | 329 201 189 174 124 149 146 152 164 130 133 19 12 | 0 |
| fast_vertical_radius_convex_m | 236 | 0 75 100 125 150 200 250 300 400 5000 | 52 60 31 23 34 9 11 10 6 | 0 |
| fast_vertical_radius_concave_m | 231 | 0 75 100 125 150 200 250 300 5000 | 36 66 45 36 26 9 5 8 | 0 |
| fast_trio_oo_gap1_m | 72 | 0 10 80 1000 | 58 5 9 | 0 |
| fast_trio_oo_gap2_m | 72 | 0 10 80 1136 | 55 5 12 | 0 |
| fast_trio_os_gap1_m | 11 | 0 1136 | 11 | 0 |
| fast_trio_os_gap2_m | 11 | 40 1000 | 11 | 0 |
| fast_trio_so_gap1_m | 13 | 40 120 1000 | 7 6 | 0 |
| fast_trio_so_gap2_m | 13 | 0 1000 | 13 | 0 |
| fast_turn_radius_from_12_m | 54 | 0 100 150 200 300 1000 | 7 13 15 14 5 | 0 |
| fast_turn_radius_from_45_m | 19 | 0 50 100 1000 | 5 6 8 | 0 |
| fast_turn_radius_from_90_m | 5 | 0 1000 | 5 | 0 |

### Finlandia, aparte · grava

| Medida | N | Aristas | Conteos | Bajo suelo |
| --- | --- | --- | --- | --- |
| finland_turn_angle_deg | 249 | 12 20 30 45 60 90 120 270 | 49 46 56 29 41 19 9 | 0 |
| finland_turn_radius_min_m | 80 | 0 50 60 100 150 200 1000 | 6 6 12 27 17 12 | 0 |
| finland_curve_gap_m | 243 | 0 10 60 80 120 250 1000 | 190 9 15 10 11 8 | 0 |
| finland_curves_per_km | 6 | 0 16 | 6 | 0 |
| finland_pair_pattern | 243 | 0 1 2 | 214 29 | 0 |
| finland_pair_same_gap_m | 29 | 40 60 80 120 1000 | 8 7 7 7 | 0 |
| finland_pair_opposite_gap_m | 214 | 0 10 80 160 1000 | 190 9 6 9 | 0 |
| finland_trio_pattern | 237 | 0 1 2 4 | 182 26 29 | 0 |
| finland_trio_oo_gap1_m | 182 | 0 10 80 160 1000 | 161 6 6 9 | 0 |
| finland_trio_oo_gap2_m | 182 | 0 10 80 160 1000 | 162 7 6 7 | 0 |
| finland_trio_os_gap1_m | 26 | 0 1000 | 26 | 0 |
| finland_trio_os_gap2_m | 26 | 40 60 80 120 1000 | 7 7 5 7 | 0 |
| finland_trio_so_gap1_m | 26 | 40 60 80 120 1000 | 7 7 5 7 | 0 |
| finland_trio_so_gap2_m | 26 | 0 1000 | 26 | 0 |
| finland_turn_radius_from_12_m | 51 | 0 100 150 200 1000 | 6 19 14 12 | 0 |
| finland_turn_radius_from_45_m | 23 | 0 60 1000 | 9 14 | 0 |
| finland_turn_radius_from_90_m | 6 | 0 1000 | 6 | 0 |

### Sin muestra suficiente para una clase de cinco


| Firme | Medida | Casos |
| --- | --- | --- |
| asfalto | trio_ss_gap1_m | 3 |
| asfalto | trio_ss_gap2_m | 3 |
| grava | trio_ss_gap1_m | 3 |
| grava | trio_ss_gap2_m | 3 |
| tierra | trio_ss_gap1_m | 3 |
| tierra | trio_ss_gap2_m | 3 |
| todos | technical_trio_ss_gap1_m | 1 |
| todos | technical_trio_ss_gap2_m | 1 |
| todos | fast_trio_ss_gap1_m | 2 |
| todos | fast_trio_ss_gap2_m | 2 |
| todos | fast_turn_radius_from_150_m | 3 |
| grava | finland_trio_ss_gap1_m | 3 |
| grava | finland_trio_ss_gap2_m | 3 |

## Atribuciones y uso comercial

Se distingue la licencia de los datos de las condiciones del servidor. Consulta del 18 de diciembre de 2026. Esta lectura técnica documenta la procedencia del banco y no constituye asesoramiento jurídico.

| Fuente y condiciones | Uso comercial | Lectura para el perfil |
| --- | --- | --- |
| [© colaboradores de OpenStreetMap](https://www.openstreetmap.org/copyright), [ODbL 1.0, §§3.1 y 4.3–4.6](https://opendatacommons.org/licenses/odbl/1-0/), [Overpass](https://wiki.openstreetmap.org/wiki/Overpass_API#Public_Overpass_API_instances) | Sí, con atribución y las obligaciones aplicables al uso público. | El perfil agrega estadísticas sin reconstruir las vías. Encaja como obra producida según la [guía de OSMF](https://osmfoundation.org/wiki/Licence/Community_Guidelines/Produced_Work_-_Guideline). Las fichas conservan ids, secuencias y selecciones. Conviene tratar la parte OSM de esa base como derivada. |
| Obra derivada de [MDT05 del IGN/CNIG](https://centrodedescargas.cnig.es/CentroDescargas/modelo-digital-terreno-mdt05-primera-cobertura), [servicio WCS de 5 m](https://servicios.idee.es/wcs-inspire/mdt?SERVICE=WCS&VERSION=2.0.1&REQUEST=GetCapabilities) consultado el 18-12-2026, CC BY 4.0 scne.es. Instituto Geográfico Nacional, FEGA y comunidades autónomas. | Sí, según las [condiciones del IGN](https://www.ign.es/resources/licencia/Condiciones_licenciaUso_IGN.pdf) compatibles con [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/deed.es). | Estadística derivada de remuestreo, interpolación y filtrado. Citar productores y cambios. Esta licencia no usa la distinción de ODbL ni exige compartir igual. La fecha es la de consulta del servicio, no la del vuelo. |
| [EU-DEM de la Comisión Europea y AEMA](https://www.eea.europa.eu/en/datahub/datahubitem-view/d08852bc-7b5f-4835-a776-08362e2fbf4b), vía [OpenTopoData](https://www.opentopodata.org/datasets/eudem/). Política de datos Copernicus, Reglamento Delegado (UE) 1159/2013 citado por el proveedor. | Sí, [uso comercial de CLMS](https://land.copernicus.eu/en/faq/data-use-terms-and-conditions/can-i-use-clms-data-for-commercial-purpose). | Contiene información de Copernicus modificada mediante muestreo y cálculo de estadísticas. Hay que declarar la fuente y la transformación sin insinuar aval de la UE. No aplica la categoría de base ODbL. |
| [API gratuita de Open-Meteo](https://open-meteo.com/en/terms) | No para uso comercial de ese servicio. Sus datos tienen condiciones diferenciadas, incluida CC BY 4.0. | No alimenta el banco. Se conserva el ejemplo previo aparte y solo se simula la resolución de 90 m. No aporta una base ni una obra al perfil. |

En caso de uso público de una obra producida desde una base derivada de OSM, mantener la atribución y ofrecer a sus destinatarios la base derivada o las modificaciones reproducibles en formato legible por máquina, gratis por Internet y en los términos de la ODbL. Revisar esa oferta, las capas con otras licencias y los créditos antes de distribuir. Los resultados de altura no se presentan como datos de OSM.

Las consultas OSM proceden de [Overpass de VK](https://maps.vk.com/osm/tools/overpass/api/interpreter). El WCS sirve Elevacion4258_5 en EPSG:4258 y ventanas de 0,01° con margen. [OpenTopoData](https://www.opentopodata.org/) se consulta por lotes de hasta 100 puntos, como máximo una llamada por segundo y 1.000 por día. La herramienta limita a 980 por 24 horas en la caché local.
