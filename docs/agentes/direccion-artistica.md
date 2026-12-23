# Rally Coop: dirección artística

Aprobada por Lucas el 2026-12-22. Las dos imágenes están en `docs/agentes/arte/`. La leen `revisor-diseno`, los carriles y Codex antes de cualquier tarea que se vea. Manda `05` si hay contradicción.

## 1. Definición

**Arte 3D poligonal, estilizado y expresivo.** Geometría facetada con intención, siluetas cuidadas, color con variación natural, luz y atmósfera que dan profundidad, e identidad propia en cada región. **El detalle se decide por lo que aporta en pantalla y por el presupuesto medido, nunca por la etiqueta del estilo.**

La prueba: parar el coche en cualquier punto, mirar alrededor y que apetezca quedarse. Y, en marcha, que se siga leyendo la carretera.

No es fotorrealismo (sin texturas fotográficas). Tampoco es minimalismo: «es que el estilo es sencillo» no justifica quitar nada.

## 2. Referencias

| Imagen | Qué se toma | Qué no se toma |
| --- | --- | --- |
| `arte/piloto.jpg` | Paleta cálida de roca frente a verdes y mar; copas por racimos con hueco; facetas grandes en la roca; bruma por capas; acabado del interior | Los textos y la distribución del panel |
| `arte/copiloto.jpg` | La carretera tallada en la ladera; grupos de vegetación de edades distintas; muro de piedra con irregularidad; costa y montaña al fondo | Las notas y los controles de la tablet: son decisiones de E4 |

Marcan la **ambición**, no un calco. Las maquetas de Codex, los conos de `forest_layout`, el interior provisional y las capturas de `tests/platform/golden` **no** son referencia de acabado.

## 3. Principios

1. **Silueta antes que color.** Una roca, un pino y un arbusto se distinguen en negro.
2. **La faceta es una decisión.** Planos grandes en roca y taludes; curva suave donde la silueta lo pide (volante, neumático, borde del asfalto).
3. **Nada se repite a la vista.** Dos ejemplares iguales no aparecen juntos: varían la forma, la escala, el giro y el tono.
4. **El color nunca es uno solo.** Cada material varía por cara, altura, pendiente y humedad. Las sombras tiran a frío.
5. **Tres planos.** Cerca, detalle; a media distancia, masas; lejos, siluetas con bruma. Un tramo sin fondo está sin terminar.
6. **La carretera nace del terreno.** Se ven el desmonte, el terraplén, el muro o la cuneta que la explican.
7. **El detalle se concentra** donde se mira despacio: horquillas, salida, meta, pueblos, miradores, interior. También hacen falta zonas de descanso.
8. **Cada región tiene su ficha:** geología, especies, muros, firme, luz y paleta. La primera es mediterránea de montaña, tipo Córcega, con mar visible en parte de los tramos; la segunda, Canarias.
9. **Primero se conduce.** El límite de la calzada, la superficie y las notas se leen en un vistazo. Un paisaje abierto puede esconder la curva siguiente, y es lo que se busca.

## 4. Límites técnicos (son estos, no el estilo)

- 1080p a 60 fps en el equipo mínimo (`03`). Lo que cuesta se **mide** en la escena completa.
- **Encuadre del conductor, provisional.** Referencia de composición: asiento 8 cm más bajo y 6 cm atrás, vista unos 13° hacia abajo, 55° de siempre: horizonte en la fila 200 de 720 y centro del volante hacia la 520. Las vistas se hacen con él. Antes de modelar el interior, el cuadro pasa a leerse dentro del aro y las notas dejan de tapar la carretera (`docs/prompts/fase-4/maqueta-cabina.md`). Lo decide Lucas conduciendo.
- La ceguera se calcula con el ajuste más bajo: ningún nivel de detalle quita un ocluyente declarado a menos de unos 200 m.
- La forma que pisa la rueda y la que se ve coinciden cerca del coche. Lejos, el dibujo puede simplificarse por su cuenta.
- Lo que tiene colisión u oculta la carretera es de la simulación y sale igual en los dos PC. Lo decorativo es de la plataforma.

### Presupuesto de partida (se corrige con la muestra de arte)

| Partida | GPU en la RX 580 | De dónde sale |
| --- | --- | --- |
| Geometría visible | ≤ 6 ms, unos 3,5 M de triángulos | 1,65 ms por millón, medido en la fase 1 sin sombras |
| Sombras, 3 cascadas | ≤ 4 ms | Por medir |
| Cielo, bruma, suavizado de bordes, tono | ≤ 3 ms | Por medir |
| Partículas | ≤ 1 ms | Por medir |
| Margen | 2,7 ms | |

Árboles, a modo de ejemplo: 60 cercanos de 2000 triángulos, 800 medios de 450 y 8000 lejanos de 80 son 1,1 M: **unos 1,9 ms**. Un pino como el de la referencia cabe si hay niveles de detalle.

## 5. Provisional o definitivo

Todo encargo visual dice cuál de los dos es. Un límite escrito para una pieza provisional caduca con ella y no se hereda.

| Pieza | Límite | Caduca cuando |
| --- | --- | --- |
| Interior provisional | < 400 triángulos (`test_cockpit.cpp`) | Entre el interior definitivo |
| Árbol del banco de medida | 50 triángulos (`test_forest_layout.cpp`) | Nunca: es un patrón de medida, no un árbol del juego |
| Distancia de dibujo del tramo | 600 m (`stage_chunks.h`) | Exista el terreno lejano (E1) |
| Siete colores para todo el mundo | `stage_look.h` | Existan los materiales por región (muestra de arte) |

## 6. Cómo se juzga

**Los tests dicen que no se ha roto nada. No dicen que sea bonito.** Una tarea visual se cierra con las dos cosas.

1. **Seis vistas fijas** por hito, misma semilla, cámara y resolución: curva ciega en ladera, horquilla, bosque, cresta con valle al fondo, **parado mirando a un lado**, y la tablet. Más 20 s en marcha.
2. **Al lado, la referencia y el hito anterior.**
3. **Lucas puntúa de 0 a 4:** silueta, vegetación, terreno y roca, luz y atmósfera, color, integración de la carretera, fondo, interior, lectura en marcha e identidad regional. Un hito visual pasa con una media de 3 y ninguna por debajo de 2.
4. **Pregunta de control:** «¿te pararías aquí a mirar?».
5. **Si se simplifica algo,** el informe dice qué se gana en pantalla o cuántos ms costaba. «Por estilo» no vale.
6. Las capturas de cada hito se guardan en `docs/agentes/arte/hitos/<fecha>/`.
