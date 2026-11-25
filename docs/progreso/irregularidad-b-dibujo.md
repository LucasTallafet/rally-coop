Fragmento de `irregularidad-b-dibujo` (lote 8, carril plataforma). Lo pasa el integrador a `progreso.md`.

## Fila del registro

| Fecha | Fase | Horas | Qué se hizo | Siguiente paso |
| --- | --- | --- | --- | --- |
| 2026-11-25 | 3 · lote 8 `irregularidad-b-dibujo` | | Los baches, las roderas, el caballón y la banda media de la parte B de la capa de irregularidad, dibujados con la misma función que lee la rueda (`sim::stage_rough_parts`). El núcleo se parte en «zona» (calzada, arcenes y 0,34 m de cuneta: columnas 32 a 54 de las 87 de cada sección) y «resto»; hasta 60 m del ojo la zona la sustituye una malla cercana por trozo de 64 m (nodos cada 0,15 × 0,10 m más un nodo en el centro exacto de cada bache: 109 de 109 baches comprobados con un error máximo de 0,087 mm frente a 1 mm), y más lejos se dibuja como siempre. La subida se apaga en el shader entre 45 y 60 m. Colores: hoyo más oscuro, lomo y caballón más claros, rodada más oscura y cálida; más allá de 60 m, tiras de color en las rodadas. Las líneas de salida, parciales y meta llevan la misma subida. La tabla de lavar no se dibuja. U lo quita todo (sin parte B no hay zona ni malla: los búferes del núcleo son los de antes). `--stage-shot` lee `--tramo` (por `resolve_data_arg`) y construye la malla cercana entera antes de capturar. Coste con `--bench-stage` en `sierra`: CPU del dibujo 0,159 → 0,270 ms de media a 60 km/h (p99 0,211 → 1,976, máx. 0,63 → 6,0) y 0,159 → 0,353 a 120 km/h (p99 0,225 → 2,49, máx. 0,60 → 5,8). Sin cambios en sim, huella, reservas, telemetría, `kSimVersion`, `.rrec`, protocolo ni capturas de `golden/`. | `conexiones` (comparte los dos CMakeLists). Soltar las copias en RAM de raylib (hallazgo del lote 9). Decidir si se dibuja la onda larga (λ 0,8 m) de la tabla de lavar. |

## Hallazgos

| Fecha | Dónde | Hallazgo | Consecuencia |
| --- | --- | --- | --- |
| 2026-11-25 | Lote 8, `irregularidad-b-dibujo` | La parte B no vale 0 en el borde de la zona si la zona acaba a 0,25 m del arcén: el borde del arcén de la malla tiene error de cuerda de hasta `kStageChordEdge` (0,05 m) hacia dentro entre dos secciones y quedaría un escalón de ~6 mm | La zona llega 0,34 m más allá del arcén (9 tramos de cuneta de 3,75 cm); el test comprueba los nodos reales del borde |
| 2026-11-25 | Lote 8, `irregularidad-b-dibujo` | Con la malla del núcleo a ≥ 0,1 m entre nodos el pico de un bache de 0,6 × 0,5 m se queda en el 56 % de su hondo; el criterio 1 solo se cumple con un nodo en el centro de cada bache | Cada bache pone una línea en s y un nodo en t en su centro, afinado por punto fijo con `stage_relief_frame` |
| 2026-11-25 | Lote 8, `irregularidad-b-dibujo` | El núcleo cercano con desplazamiento de polígonos tapa los hoyos y las rodadas (h < 0): una malla cercana encima no se vería | Las tiras de la zona salen del núcleo y las sustituye la malla cercana dentro del radio |
| 2026-11-25 | Lote 8, `irregularidad-b-dibujo` | Memoria del proceso en `sierra`: privados 466 MB (sin parte B) → 604 MB (con ella); la malla cercana pesa 33 MB al final y llegó a haber 9 trozos a la vez; el resto es la copia en RAM de raylib de las mallas | Dentro de 1 GB. Soltar las copias de raylib sigue siendo del lote 9 |
| 2026-11-25 | Lote 8, `irregularidad-b-dibujo` | GPU: +1,2 ms de media a 60 km/h (2,03 → 3,26 ms, la gráfica de esta máquina) por 0,5 M triángulos más dibujados | A mirar en la GTX 1060 de `03` |

## Ediciones propuestas

**`docs/02-arquitectura.md`, §6.1 (capa de irregularidad), al final.** Añadir: «**Dibujo de la parte B** (`platform/stage_near_mesh`, `stage_near_lines`, `stage_near_draw`, `stage_draw`): el dibujo lee `sim::stage_rough_parts` (la misma función que la rueda) y no copia nada. El núcleo se parte en la «zona» (calzada, arcenes y 0,34 m de cuneta; las columnas 32 a 54 de cada sección) y el «resto». Hasta `kNearRadius` (60 m) del ojo, la zona la sustituye una malla cercana por trozo de 64 m de s, construida por intervalos de sección con un presupuesto de 1,5 ms de CPU por fotograma (`StageNearCache`, sin ventana; los trozos a ≤ 85 m del ojo, soltados a > 140 m): nodos cada 0,15 m en s y 0,10 m en t sobre los triángulos del núcleo (la altura base es exacta) más un nodo en el centro de cada bache; la subida de la parte B (`band + ridge + rut + bump`; sin la tabla de lavar) se apaga en el shader entre `kNearFadeStart` (45 m) y el radio. Si el trozo cercano no está listo, la zona del núcleo se dibuja entera (nunca hay hueco). Más allá del radio, tiras de color en las rodadas. Las líneas de salida llevan la misma subida. Sin parte B (o con U) no hay zona: los búferes del núcleo son los de antes.»

**`docs/07-entorno-y-portabilidad.md`, fila de `--stage-shot`.** Añadir: «Con `--tramo <archivo>` captura ese tramo (por `resolve_data_arg`); la malla cercana de la parte B se construye entera antes de la captura. El «antes» de una captura se saca con una copia del tramo sin las líneas `band`, `bumps`, `ruts` y `washboard`.»

**`docs/08-bitacora-de-desarrollo.md`, lote 8.** Añadir: «`irregularidad-b-dibujo`: la parte B dibujada con la función de la rueda. Lo que se vio: (1) un bache de 0,6 × 0,5 m solo se resuelve con un nodo en su centro (con pasos de 0,1 m el pico se queda en el 56 %), así que la malla pone uno en cada bache; (2) el núcleo con desplazamiento de polígonos tapa los hoyos: hay que quitar las tiras de la zona del núcleo y no sumar una malla encima; (3) el borde del arcén tiene hasta 5 cm de error de cuerda: la zona va 0,34 m más allá y no 0,25 m; (4) no se dibuja la tabla de lavar: λ 0,4 m son 42 Hz a 60 km/h, más que el Nyquist de un juego a 60 fps (la onda larga, λ 0,8 m, a 60 km/h son 21 Hz y sí se resolvería: queda como idea). Coste en `sierra`: +0,11 ms de media a 60 km/h y +0,19 a 120 km/h en la CPU del dibujo; privados +138 MB.»

## Pide de lo compartido

- `docs/teclas.md` no cambia: U ya existe y quita la parte B entera.
- Nada de `src/sim`, `docs/05` ni de otros carriles.
