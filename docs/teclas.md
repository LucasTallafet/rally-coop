# Teclas de la demo

Referencia de teclas y mandos de la demo. La tabla de abajo la genera `keys_markdown` desde las tablas de cada componente (`src/platform/drive_keys.cpp`, `window_keys.cpp` y las de las partes de la demo, `demo_*_keys.cpp`), que `src/platform/key_tables.cpp` junta por bloques y por su `order`: es la misma tabla que usa el juego y la ayuda en pantalla (H).

El test `keys: docs/teclas.md matches the generated table` comprueba que coinciden, y `keys: no key is repeated within a context` que ninguna tecla se repite entre tablas. Para cambiarlas, se cambia la tabla del componente y se copia aquí lo que imprime ese test al fallar; la tabla no se edita a mano. Cada control del mando lleva los nombres de sus tres familias (Xbox, PlayStation y Switch Pro; Back y Start, también el del modelo): la ayuda en pantalla (H) enseña los de la familia del mando activo de cada papel y, sin mando, los de Xbox. El resto de la referencia de la demo (indicadores en pantalla, opciones de arranque) está en `docs/07-entorno-y-portabilidad.md` §8.

<!-- teclas: generado desde las tablas de src/platform/key_tables.cpp (keys_markdown); no editar a mano -->

**Conducir**

| Tecla / mando | Acción |
| --- | --- |
| W o Arriba · gatillo derecho (RT Xbox, R2 PlayStation, ZR Switch Pro) | Acelerador |
| S o Abajo · gatillo izquierdo (LT Xbox, L2 PlayStation, ZL Switch Pro) | Freno |
| A/D o Izquierda/Derecha · stick izquierdo | Girar |
| Espacio · botón de abajo de la cara derecha (A Xbox, Cruz PlayStation, B Switch Pro) | Freno de mano: ruedas traseras; mientras se tira, sin par motor |
| Q · hombro izquierdo (LB Xbox, L1 PlayStation, L Switch Pro) | Bajar marcha: caja R, N, 1 a 5: de 1 a N (en automático, solo muy despacio: menos de 14 km/h) y de N a R por debajo de 14 km/h, hacia delante o hacia atrás; en secuencial, una marcha (no si pasaría del limitador) |
| E · hombro derecho (RB Xbox, R1 PlayStation, R Switch Pro) | Subir marcha: de R a N y de N a 1 (no si pasaría del limitador); en secuencial, una marcha; en automático, desde 1 cambia solo |
| R · botón de arriba de la cara derecha (Y Xbox, Triángulo PlayStation, X Switch Pro) | Recolocar (mantener 0,4 s): mantenida 0,4 s, con un anillo de progreso (soltar antes no hace nada; en pausa no cuenta); en la zona, al punto de recolocación más cercano, parado y con su orientación; en el recinto, a la salida mirando al frente |
| X | Recentrar volante (ratón): también el botón central del ratón; solo con la dirección con ratón |
| F6 | Ayuda de dirección: la activa o la quita; limita las ruedas delanteras al ángulo de máximo agarre desde 30 km/h; reconstruye el mundo y empieza otra grabación; se guarda en ajustes.txt; solo con el coche parado (menos de 2 km/h) o en pausa |
| F2 | Caja: automática / secuencial: reconstruye el mundo y empieza otra grabación; se guarda en ajustes.txt; solo con el coche parado (menos de 2 km/h) o en pausa |
| F7 | Dirección: teclado / ratón: con ratón, el desplazamiento horizontal es el volante (cursor capturado; se suelta en pausa o al perder el foco y el volante vuelve al centro); A/D no giran; no reconstruye el mundo; se guarda en ajustes.txt |
| 4/5 | Sensibilidad del stick: menos / más: 10 % por pulsación, de 50 a 150 % (100 % es la curva de siempre; menos, más fina al centro; más, más lineal); solo el stick (el ratón y el teclado no la usan); no reconstruye el mundo; se guarda en ajustes.txt |
| 1 | ABS: sí / no: frena cada rueda cerca de su máximo agarre y no actúa por debajo de 6 km/h ni con el freno de mano; reconstruye el mundo y empieza otra grabación; se guarda en ajustes.txt; solo con el coche parado (menos de 2 km/h) o en pausa |
| 2 | Control de tracción: no / bajo / alto: limita el deslizamiento de las ruedas motrices quitando par al motor; reconstruye el mundo y empieza otra grabación; se guarda en ajustes.txt; solo con el coche parado (menos de 2 km/h) o en pausa |
| 3 | Suspensión: blanda / media / dura: la misma altura en parado en las tres; reconstruye el mundo y empieza otra grabación; se guarda en ajustes.txt; solo con el coche parado (menos de 2 km/h) o en pausa |

**Cámara y asiento**

| Tecla / mando | Acción |
| --- | --- |
| Tab · botón de atrás (View (Back en el 360) Xbox, Share/Create (Select en el PS3) PlayStation, - Switch Pro) | Cámara: ojo del conductor (el del archivo del coche más el asiento), persecución y fija (recinto) o toda la zona, por turnos |
| Tab · pulsar el stick derecho (RS Xbox, R3 PlayStation, RS Switch Pro) | Cámara del copiloto: asiento / persecución / toda la zona: solo en la ventana del copiloto (la del conductor es Tab o Back): por turnos; en el tramo, también la fija |
| F9 | Movimiento de la cabeza: sí / no: el ojo se mueve con las aceleraciones del coche (solo la cámara del ojo); se guarda en ajustes.txt |
| stick derecho | Mirar con la cabeza: stick derecho, o el ratón (el botón central lo vuelve al frente): el conductor, con la dirección por teclado (F7); el copiloto, siempre; hasta 90° a los lados, 15° arriba y 25° abajo, sin cambiar el campo de visión; solo con la cámara del ojo y con la ventana con el foco; al soltar el stick vuelve al frente |
| Re Pág/Av Pág | Asiento: arriba / abajo: 1 cm por pulsación, se repite al mantener; solo la vista del ojo, no la simulación ni la grabación; límite ± 15 cm en cada eje; se guarda en ajustes.txt junto al exe |
| Inicio/Fin | Asiento: adelante / atrás |
| Insert/Supr | Asiento: a los lados: derecha / izquierda |

**Zona**

| Tecla / mando | Acción |
| --- | --- |
| G | Superficie de la pista ciega: solo en la zona sin el modo a ciegas: la siguiente; reconstruye el mundo; solo con el coche parado (menos de 2 km/h) o en pausa |
| G | A ciegas: siguiente prueba: solo en el modo a ciegas (M): de la serie de 15 (--blind-seed); reconstruye el mundo; solo con el coche parado (menos de 2 km/h) o en pausa |
| M | Modo a ciegas sí / no: todas las superficies del mismo color, sin microrrelieve ni nombres; en pantalla, «Prueba k/15»; cada prueba sale en la pista ciega; solo con el coche parado (menos de 2 km/h) o en pausa |
| U | Superficie de la carretera de prueba: solo en la zona (no en el tramo ni en el recinto): grava / asfalto; reconstruye el mundo con el coche en la salida de la carretera; solo con el coche parado (menos de 2 km/h) o en pausa |
| Y | Salida: recta / carretera: dónde sale el coche (también al reconstruir el mundo con G, F2, F6 o Retroceso); reconstruye el mundo; solo con el coche parado (menos de 2 km/h) o en pausa |
| U | Tramo: irregularidad con / sin: solo en el modo tramo: juega el mismo tramo sin su irregularidad y, otra pulsación, con ella; el coche vuelve a la salida y empieza otra grabación con el texto del tramo usado; el indicador del tramo dice cuál es; en un tramo sin irregularidad no hay nada que quitar; solo con el coche parado (menos de 2 km/h) o en pausa |

**Grabación**

| Tecla / mando | Acción |
| --- | --- |
| C | Captura del fotograma: captura_NNN.png junto al exe |
| L | Registro por fotograma: fotogramas_NNN.csv junto al exe |
| Intro · botón de la derecha de la cara derecha (B Xbox, Círculo PlayStation, A Switch Pro) | Marcar este momento: apunta el paso, la s y la t del tramo, la velocidad y el perfil en una fila de grabaciones/<grabación>-marcas.csv, junto a la grabación, y avisa un segundo con «marca N» y un pitido; vale en marcha, en pausa, en la zona, en el tramo y a ciegas; no entra en la grabación ni en la simulación; sin pasos simulados no marca; con el mando llega unos 4 pasos tarde |

**Depuración**

| Tecla / mando | Acción |
| --- | --- |
| F3 | Panel de depuración: por páginas (F3: página 1, 2... y oculto): mando, entradas, impacto, coche, grabación, zona, cámara, asiento y ritmo de fotogramas; en el modo a ciegas, sin superficie ni configuración |
| F1 | Contador de rendimiento: CPU, GPU, draw calls, memoria y gráfica de fotogramas |
| T | Gráficas de la telemetría: últimos 10 s, por páginas: 1 · manejo (beta, guiñada, velocidad y entradas aplicadas), 2 · tren motriz, 3 · suspensión (carga y compresión por rueda) y ocultas; las páginas sin canales se saltan; en el modo a ciegas no hace nada |
| O | Recinto a 20 km del origen: y de vuelta; solo con el coche parado (menos de 2 km/h) o en pausa |
| Z | Red simulada: no / media / mala: solo en la ventana del copiloto (rally.exe --copiloto): media son 100 ± 30 ms con un 5 % de pérdida y mala, 250 ± 80 ms con un 20 %; solo afecta a los estados que recibe |
| B | Bosque de medida (recinto): escena de medida del bosque, por turnos: apagado, uno a uno, DrawMeshInstanced y persistente |
| J | Dibujar en float del mundo: depuración del render relativo |
| F10 | Monitor / 30 fps: a la frecuencia del monitor o a 30 fps |
| V | Sincronización vertical |
| I | Interpolación |
| N | Ajuste del dt al refresco |
| 6 | Sonido del deslizamiento: nuevo / el de la 2.7: A/B del sonido de la rueda que desliza o va bloqueada; empieza siempre en el nuevo; no se guarda en ajustes.txt ni va en la grabación |
| F | Copiloto bot de las notas: sí / no: solo en el modo tramo: canta las notas del tramo a partir de su geometría, por el mismo camino que un copiloto (rally.exe --bot-copiloto lo enciende al arrancar); al encenderlo se vacía la cola; con un copiloto conectado no canta y la pantalla lo dice; las notas quedan en la carpeta grabaciones, en el registro de la partida (-notas.csv), junto a las de un copiloto: la columna origin dice si cada orden fue del bot o de una persona; no se guarda en ajustes.txt |

**General**

| Tecla / mando | Acción |
| --- | --- |
| H o <> | Ayuda de teclas: por páginas: página siguiente y, tras la última, oculta; «<>» es la tecla ISO de al lado de la Z (los teclados sin ella usan la H); con un dial abierto del copiloto no hace nada |
| P · botón de inicio (Menu (Start en el 360) Xbox, Options (Start en el PS3) PlayStation, + Switch Pro) | Pausa |
| F4 | Volumen: 100, 70, 40 y 0 %, por turnos; se guarda en ajustes.txt |
| F5 | Releer el archivo del coche: reconstruye el mundo con el coche en el punto de recolocación más cercano (en el recinto, en su salida); si el archivo tiene un error, lo muestra con su línea y sigue el coche anterior; solo con el coche parado (menos de 2 km/h) o en pausa |
| F8 | Configuración siguiente: mid_awd_turbo, front_awd_turbo_5cyl, front_rwd_na y front_awd_turbo_groupa, por turnos, de la carpeta del coche; reconstruye el mundo; a ciegas o con --hide-config, la pantalla no dice cuál; solo con el coche parado (menos de 2 km/h) o en pausa |
| Retroceso | Reiniciar el mundo: cierra la grabación y empieza otra; solo con el coche parado (menos de 2 km/h) o en pausa |
| K | Zona de pruebas / tramo / recinto: recorre los tres; el tramo es data/stages/lazadas_irregular.stage (o lazadas.stage si no está) o el de --tramo; el recinto es el de la fase 1; reconstruye el mundo y empieza otra grabación; solo con el coche parado (menos de 2 km/h) o en pausa |
| 8/9 | Perfil de prueba: anterior / siguiente: únicamente con rally.exe --perfiles <carpeta> (la carpeta se busca como --tramo): pasa al perfil anterior o al siguiente, en bucle, y aplica todo lo que fija: ajustes, mundo, coche y tramo, con una sola reconstrucción y una sola grabación; con el coche parado o en pausa; unos segundos en grande el nombre y qué mirar, y después el nombre fijo, con «*» si se ha cambiado algo a mano; cada grabación queda apuntada en grabaciones/perfiles.csv; lo que fija un perfil no se guarda en ajustes.txt; solo con el coche parado (menos de 2 km/h) o en pausa |
| F11 o Alt+Intro | Pantalla completa sin bordes |
| Esc | Salir |

**Tablet del copiloto**

| Tecla / mando | Acción |
| --- | --- |
| O · botón de la derecha de la cara derecha (B Xbox, Círculo PlayStation, A Switch Pro) | Orientación del mapa: carretera / hacia delante: solo en la ventana del copiloto: carretera orienta el mapa por la tangente del eje (no depende del morro ni de la velocidad); hacia delante, por la dirección del coche al punto del eje 40 m por delante (en las horquillas el mapa no da media vuelta) |
| Arriba/Abajo · cruceta arriba / abajo | Cursor: siguiente / anterior cambio de dirección: solo en la ventana del copiloto: salta al cambio de dirección siguiente o al anterior, nunca por detrás del coche, también a las curvas que ya tienen nota; mantenida más de 0,3 s, desliza por la carretera de 20 a 200 m/s en 2 s; por defecto el cursor está en el siguiente cambio de dirección por delante del coche |
| Inicio · pulsar el stick izquierdo (LS Xbox, L3 PlayStation, LS Switch Pro) | Cursor: al valor por defecto: solo en la ventana del copiloto: el cursor vuelve al siguiente cambio de dirección sin nota por delante del coche; con un dial abierto no hace nada |
| T · botón de arriba de la cara derecha (Y Xbox, Triángulo PlayStation, X Switch Pro) | Tablet: guardar / sacar: solo en la ventana del copiloto: guarda la tablet (0,8 s) o la saca si está guardada; otra pulsación durante la acción la cancela. Con la tablet guardada no hay mapa ni diales: solo el anillo de la acción |
| Espacio | Puntero: mantener y pulsar en el mapa: solo en la ventana del copiloto: mientras se mantiene, el ratón deja de mirar (se suelta el cursor y la cabeza se queda quieta) y un clic en la carretera del mapa coloca el cursor en el punto más cercano del eje; al soltar, el ratón vuelve a mirar desde donde estaba la cabeza |
| Izquierda/Derecha · los dos hombros (LB/RB Xbox, L1/R1 PlayStation, L/R Switch Pro) | Dial principal: mantener el lado y elegir la nota: solo en la ventana del copiloto: la curva a la izquierda (Izquierda o LB/L1/L) o a la derecha (Derecha o RB/R1/R); con el teclado se elige con 1-6 o 7 para la horquilla (la última pulsada), con el mando con el stick izquierdo (6 arriba, H abajo; el centro cancela) y con el ratón manteniendo el botón sobre la rueda; al soltar se canta la nota en el cursor; sobre una curva con nota, la corrige |
| S · gatillo derecho (RT Xbox, R2 PlayStation, ZR Switch Pro) | Dial secundario: mantener y elegir: solo en la ventana del copiloto: se cierra, se abre y larga; con el teclado, S mantenida y 1-3 en ese orden; con el mando, el gatillo derecho (RT/R2/ZR) y el stick izquierdo; con el ratón, el botón izquierdo sobre la rueda secundaria; al soltar se canta. Siempre van a la última nota |
| P · botón de abajo de la cara derecha (A Xbox, Cruz PlayStation, B Switch Pro) | Dial de peligros: mantener y elegir: solo en la ventana del copiloto: cresta, salto, cuidado, no cortes, baches, piedras, se estrecha y contraperalte; con el teclado, P mantenida y 1-8 en ese orden; con el mando, el botón de abajo (A/Cruz/B) mantenido y el stick izquierdo; con el ratón, el botón izquierdo sobre la rueda de peligros; al soltar se canta (el centro cancela). Van a la última nota si el cursor no se ha movido a mano desde que se envió; si no, solos en el cursor |
| D · gatillo izquierdo (LT Xbox, L2 PlayStation, ZL Switch Pro) | Distancia: mantener y contar: solo en la ventana del copiloto: la distancia después de la última nota, con el contador: parte de 50 m y cambia de 10 en 10, de 0 a 990; 0 se canta «y» (teclado: D mantenida y Izquierda y Derecha; mando: gatillo izquierdo (LT/L2/ZL) y cruceta izquierda y derecha; ratón: los botones [-], [cantar] y [+]); al soltar se canta, aunque no se haya tocado nada (50 m). Nunca se rellena con la distancia real |
| Retroceso · botón de la izquierda de la cara derecha (X Xbox, Cuadrado PlayStation, Y Switch Pro) | Borrar: la nota del cursor o la última / todas: solo en la ventana del copiloto: una pulsación borra la nota del cursor si está sobre una curva con nota, o la última nota enviada; mantenida 1 s vacía todas las notas, también las que el coche ya ha pasado. Con el ratón, el botón «borrar» |
| 1/2 | Elegir 1 / 2: solo en la ventana del copiloto, con un dial mantenido: la nota 1 o 2 del dial principal; la opción 1 o 2 del secundario o de la rueda de distancias |
| 3/4 | Elegir 3 / 4: solo en la ventana del copiloto, con un dial mantenido: la nota 3 o 4; la opción 3 o 4 |
| 5/6 | Elegir 5 / 6: solo en la ventana del copiloto, con un dial mantenido: la nota 5 o 6; la opción 5 o 6 |
| 7/8 | Elegir 7 / 8: solo en la ventana del copiloto: con los peligros mantenidos, la opción 7 u 8; con el lado del dial principal mantenido, el 7 elige la horquilla (H) y el 8 no hace nada |

<!-- fin de teclas -->
