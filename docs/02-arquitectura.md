# Rally Coop — Arquitectura

Versión final de trabajo · 1 de octubre de 2026

Motor propio en C++ sobre librerías pequeñas enlazadas de forma estática. El motor solo hace lo que este juego usa: un coche, un tramo, dos vistas (luna y tablet) y una conexión entre dos PCs. Todo es código que se puede escribir, compilar y probar sin editor visual.

## 1. Stack

| Pieza | Elección | Notas |
| --- | --- | --- |
| Lenguaje y compilación | C++20, CMake, MSVC | Solo Windows 10/11 de 64 bits |
| Ventana, render, entrada | raylib con backend SDL (OpenGL 3.3) | SDL da vibración, DualSense, mandos genéricos y conexión en caliente |
| Física | Jolt Physics | `JPH_DOUBLE_PRECISION`, `JPH_CROSS_PLATFORM_DETERMINISTIC`, un hilo (`JobSystemSingleThreaded`); instrucciones hasta SSE4.2 (sin AVX, AVX2, LZCNT, TZCNT ni F16C) |
| Red | ENet sobre UDP | Entre casas: Tailscale o puerto abierto |
| Audio | miniaudio (el que usa raylib) | Mezcla por canales propia |
| Voz integrada [post-1.0] | Opus + miniaudio | Supresión de ruido ligera (p. ej. RNNoise) |
| Herramientas | Python 3 | Analizador de tramos reales; prototipos de referencia |

## 2. Módulos

```
Juego
├── Sesión            dos pasadas, puntuación y monedas, resumen
├── Copiloto          tablet, cursor, diales, notas, copiloto bot
├── Conductor         panel del salpicadero, cámara, señales
├── Acciones          máquina de estados con duraciones en datos
└── Red               host autoritativo, mensajes, cambio de host
Simulación (reproducible)
├── Coche             controlador propio sobre VehicleConstraint de Jolt
├── Tramo             primitivas, malla de colisión, microrrelieve h(s,t)
├── Seguimiento       s y t incrementales, atajos, recolocación
└── rmath             toda la matemática de simulación y generación
Generación
├── Generador         terreno primero, trazado por muestreo, ceguera por diseño
├── Validador         geometría, ritmo, visibilidad, piloto IA
└── Perfiles de ritmo datos producidos por el analizador (Python)
Plataforma
├── Bucle             paso fijo 240 Hz, acumulador, interpolación
├── Render            cámara relativa, sombras en cascada, vegetación, shaders de superficie
├── Audio             canales, mezcla, voz
└── Recursos          glTF de arte poligonal, fichas de región, datos
```

**Notas (lotes 7 y 8).** `game/notes`: modelo de nota, órdenes y cola del host (puro, sin red). Peligros (8: cresta, salto, cuidado, no cortes, baches, piedras, se estrecha, contraperalte) y modificadores (se cierra, se abre, larga) como bits de un u16; distancia ninguna o metros de 0 a 990 de 10 en 10, con 0 = «y». La cola es de 256 y de tamaño fijo: llena, una curva o un peligro echa la nota que llegó primero (por llegada, no por ancla); «vaciar» quita todas, también las pasadas por el coche. `net/notes_wire`: protocolo 6 (órdenes de 14 B; estado de notas 26 + 8·n B). `io/notes_log`: registro de notas por pasada (`format=4`; CSV UTF-8 con BOM; columnas `step,order,result,note_id,anchor_s,note,distance,distance_source,real_distance_m,car_s,erased,old_note_id,old_note,origin`; `origin` es `copiloto` o `bot`, y un solo archivo por pasada lleva las dos clases; formato 4: `old_note_id` y `old_note` (la nota que había, con su distancia) van entre `erased` y `origin`, que sigue siendo la última; las órdenes `corregir` y `borrar esta` y el resultado `ya pasada`, que también dan el modificador y la distancia sobre una nota que el coche ya ha pasado (ancla < `s`; la fila guarda la nota rechazada, sin `old_note`)). Las notas no entran en el .rrec, en `state_hash()` ni en la telemetría. Iconos de las marcas: `platform/note_icons` da, para cada `NoteMark`, los triángulos 2D antihorarios en la caja unidad; el panel del salpicadero y la rueda de peligros del copiloto los comparten. La forma de la distancia (byte de la orden y columna `distance_source` del registro) ya no tiene el origen de la rueda: un origen mayor que el contador se rechaza (`valid(NoteDistance)` da falso y la red descarta la orden); `notas-2-compat` quitó el bloque de compatibilidad del lote 8.

La simulación no depende del render ni del audio. Lo que se dibuja o suena lee el estado de la simulación, nunca al revés.

**Tablet (lote 6).** La tablet lee solo `SampledState::s`, `t` y `on_road` del host y el `StageTrack` recibido; nunca una proyección propia. La geometría (rumbo suavizado, zoom de 3 niveles con histéresis, polilíneas por superficie sobre una tabla del eje cada 0,5 m, perfil, cinta y cursor) está en `rally_loop` sin raylib (`platform/tablet_view`, `tablet_geometry`, `tablet_cursor`, `pointer_mode`) y `platform/tablet_draw` la pinta.

**Diales del copiloto (lote 7).** Mando, ratón y teclado se reducen a un `DialsInput` por fotograma (`platform/copilot_dial_input`) y una sola máquina (`platform/copilot_dials`, sin raylib) decide qué dial está abierto, qué posición elige el vector del stick o del puntero (`platform/copilot_wheel`: zona muerta 0,50 al entrar y 0,40 al seguir, histéresis de 4°) y qué `game::NoteOrder` sale al soltar. El contador de metros no recibe la `s` del coche ni los cambios de dirección: el juego nunca rellena la distancia. Los diales ocupan dos capas junto a la tablet (`copilot_dials_layout`, `dials_draw`). El cursor (`tablet_cursor`) salta al siguiente cambio sin nota usando `net::NotesState`. Lado host: `platform/notes_host` (`NotesSession`) aplica las órdenes a la `NoteQueue`, las registra (`io::NotesLog`) y publica el estado; todo fuera del paso de simulación. Al confirmar una orden, la posición elegida da un destello de 150 ms (`CopilotDials`, `DialsView::flash*`) y la fila «última: …» se marca 150 ms cuando entra una nota en la cola del host (`ArrivalFlash`). El cursor de la tablet recorre también las curvas con nota. «La nota del cursor» es la última llegada con el ancla en [s_start − 20 m, s_end] del cambio del cursor y no pasada (`ancla >= s` del coche) (`cursor_note_index`). Cantar con el cursor sobre ella manda «corregir» con `notes.anchors[i]` tal como llega; la pulsación corta de borrar manda «borrar esta» con ese ancla; sin nota del cursor, «curva» y «borrar la última». Tras corregir el cursor vuelve al valor por defecto (`use_default`, no `note_sent`). Su texto va en la columna de los diales; el mapa solo cambia la forma del cursor (anillo doble).

**Panel de notas del salpicadero (lote 7).** `platform/note_panel` (sin raylib) deduce de `NoteQueue::view(s)` qué va en cada hueco (curva · distancia · curva), tacha 0,5 s la nota borrada y cuenta los sucesos de sonido: una nota viva que entra en el hueco izquierdo da un pitido por su lado, un peligro sin curva uno por los dos con otro tono, un borrado un tono por fotograma. `platform/panel_geometry` lo dibuja como triángulos del interior (plano de la pantalla de la marcha, 12 cm más arriba y con pie), derivado de `[cockpit]`; sin interior no hay panel. `platform/note_beeps` suena en el hilo de audio con contadores de `AudioSnapshot`, en un stream estéreo (motor mono a los dos canales). La vibración lleva la ganancia `kRumbleGain` (0,6) en la salida de `RumbleMixer`. La tecla U (modo tramo) reconstruye el mundo con `sim::stage_text_without_irregularity`; la selección guarda el texto del archivo y el que se juega.

## 3. Bucle principal

- Paso fijo de física a **240 Hz** con acumulador y tope de pasos por fotograma (evita la espiral de retraso).
- El render dibuja el coche interpolado entre los dos últimos pasos de física.
- **Sincronización vertical a la frecuencia del monitor (60 fps en 60 Hz)** por defecto; modo de 30 fps para equipos justos, sin espera activa.
- La entrada se lee una vez por fotograma y se aplica a todos los pasos de física de ese fotograma.
- **Entrada del conductor.** La plataforma solo da forma, sin depender del tiempo del fotograma: zona muerta del eje X del stick (0,10 interior, 0,95 exterior) y curva |x|^1,5; gatillos con zona muerta de 0,05; acelerador = gatillo derecho y freno = gatillo izquierdo, en ejes separados (frenada con el pie izquierdo); botones por posición: freno de mano = botón de abajo de la cara derecha, recolocar = el de arriba, bajar y subir marcha = hombro izquierdo y derecho. Teclas y botones del mando: cada componente tiene su tabla y su enum de acciones en su archivo (`drive_keys`, `window_keys` y las partes de la demo, `demo_*_keys`; `rally_loop`, sin raylib), y `src/platform/key_tables.cpp` las junta en una sola, de la que salen el mapeo, la ayuda en pantalla (H) y la tabla de `07` §8 (un test las compara; otro falla si una tecla se repite entre tablas en contextos que se cruzan). Teclado y mando se mezclan por eje (gana el de mayor magnitud) y `SimInput` lleva el objetivo de cada eje y un bit por eje si viene de un control digital (teclado o gatillos de 0 o 1, como los de Switch Pro, detectados por gatillo porque nunca dan un valor intermedio). Mando activo = el último que ha movido un eje o pulsado un botón; si se desconecta, sus ejes pasan a 0 en ese fotograma. Con el conductor y el copiloto en el mismo PC (lote 9) hay dos papeles: el conductor usa el primer mando en el orden por ruta de SDL (`SDL_GetGamepadPathForID`, y por id sin ruta) y el copiloto el segundo; con un solo mando, lo usa el conductor. `--mando <n>` elige la posición. Cada proceso lee su mando aunque su ventana no tenga el foco (`SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS`, que solo se enciende con dos papeles); el teclado y el ratón siguen siendo de la ventana con el foco. Sin copiloto conectado, todo como antes (último usado). Los mandos se leen con SDL3 (raylib los abre y cierra al conectar). Freno de mano, subir marcha, bajar marcha y recolocar son bits de `SimInput` (8 bytes: dirección, acelerador y freno en `int16` y un `uint16` de botones); las pulsaciones se detectan en la simulación, por paso, con los botones del paso anterior (`ControlState::pressed`). El mando se lee crudo (`gamepad.cpp`: todos los botones y ejes) y se reparte por la tabla de teclas en código puro (`platform/pad_controls`, `copilot_pad`). `ResetHold` cuenta recolocar en pasos (96). La velocidad del guardián de los ajustes "solo parado" la da `make_key_gate(SimWorld, pausa)` y la regla `key_press_outcome`, ambas en `rally_loop` (lote 9), con test sobre el mundo del tramo.
- **Suavizado en la simulación**, por paso de 240 Hz (`sim/input_smoothing.h`): la dirección aplicada sigue al objetivo con un limitador (teclado: al tope en 0,25 s y de vuelta en 0,12 s; stick: 1/30 s) y el acelerador y el freno digitales igual (0,20 s y 0,10 s); los analógicos se aplican tal cual. El freno de mano aplicado sube y baja en 0,05 s. Con objetivo 0 se usa el modo del último objetivo distinto de 0. Por paso y no por fotograma, la respuesta es igual a 30 y a 60 fps y queda en la grabación de entradas. Los valores aplicados son estado de la simulación fuera del `SaveState` de Jolt y viajan en el cambio de host, como los botones del paso anterior. Velocidades provisionales hasta la fase 2.
- **Vibración por impacto:** tras cada paso, la simulación da el cambio de velocidad del cuerpo controlado que no explican la gravedad, el amortiguamiento ni la entrada (solo se lee). La plataforma toma el pico de los pasos del fotograma y, por encima de 1 m/s, vibra 150 ms con fuerza proporcional. Apoyado son 0,04 m/s y conduciendo o deslizando lo mismo; caer desde 3 m da 4,3, aterrizar del salto 3,1 y chocar contra un muro a 13 m/s, 8,5.
- **Conductor en el coche (tarea 2.7)**, todo en la plataforma y solo leyendo la simulación: por paso, `platform/car_feedback` saca de la telemetría y de la pose del paso la fuerza específica en ejes del coche (aceleración más gravedad, menos la de reposo), la velocidad de la suspensión (diferencia de `compression`; 0 en el paso que recoloca, en el siguiente y en el primero tras reconstruir), el deslizamiento normalizado ρ de cada rueda (`platform/slip`, la definición de §4.3) y los sucesos como contadores (cambio, soplido de la válvula con el pedal y con histéresis, impacto). **Cabeza** (`platform/head_motion`, F9): resorte-amortiguador por eje a 2,5 Hz y ζ 0,6 integrado por paso (igual a 30 y a 60 fps) y dibujado con el alpha de la pose; entrada recortada a ±2 g y límite suave L·tanh(x/L) en ±4 cm lateral, ±3 cm longitudinal, ±2 cm vertical y ±2° de alabeo y cabeceo. **Vibración continua** (`platform/surface_feel`): motor grave = rugosidad de la superficie × velocidad más los baches (|ż| medio con umbral, de 0,10 a 0,40 m/s), motor agudo = deslizamiento por encima del pico (ρ de 1 a 2); a ciegas, rugosidad neutra y sin baches. Se mezcla por máximo con la del impacto y solo se envía al mando si cambia más de un 2 % o cada 100 ms (duración 200 ms). **Sacudida del ojo** (`platform/body_shake`): paso alto 4 Hz + paso bajo 16 Hz sobre la aceleración vertical de la carrocería y la velocidad de la suspensión, por paso, sumada a la cabeza; solo con F9, no a ciegas ni en `--golden`. Desde el lote 9, intensidad 0,5 (la mitad de la del lote 8) y topes de ±1 cm y ±0,4°.
- **Rutas de datos** (`platform/data_path`, en `rally_loop`, sin raylib): `find_upwards` y `resolve_data_path` resuelven los archivos de datos y los de `--tramo` desde el directorio actual o desde la carpeta del exe hacia arriba. `find_data_file` es su envoltorio con `GetApplicationDirectory()`.
- **Texto en pantalla por capas con sitio fijo** (`platform/screen_layout`, en `rally_loop`, probado sin ventana): indicador mínimo, «H: ayuda», mensajes, ayuda de teclas (H), depuración (F3), rendimiento (F1) y gráficas (T). La fuente por defecto de raylib solo se ve limpia en múltiplos de 10 px: texto a 10 × max(1, alto / 540) px; la geometría escala con alto / 1080. El ancho del texto se mide sin raylib con la tabla de glifos de raylib (`platform/ui_text`), que el juego compara con `MeasureText` al arrancar. Un texto que se sale de su capa se avisa en pantalla. F3 es un panel a la medida: su alto y su ancho salen de las líneas que se dibujan en ese fotograma (`plan_debug`, `debug_panel_rect`); si no caben en el área (hasta los mensajes o el anillo de acciones) se reparten en páginas por bloques enteros (F3: 1, 2 y oculto). El ancho solo baja una vez por segundo (`WidthHold`, histéresis de presentación). El rectángulo de la capa `Debug` es el área máxima; el dibujado se fija por fotograma en `Overlay::set_debug_rect`. La ayuda enseña el nombre de cada botón del mando según la familia del mando activo de cada papel (`platform/keys`: `PadFamily`, `pad_family_from_type`; Xbox si no hay mando); el ancho de su columna cabe en las tres.
- **Ajustes del jugador** en `ajustes.txt` junto al exe (`platform/player_settings`): `clave = valor` con `std::from_chars`; una línea mal escrita avisa en pantalla con su número y usa el valor por defecto (no aborta: es un archivo del jugador). Se guarda tras 0,5 s sin cambios y al salir, con escritura atómica (`io/atomic_file`: temporal y `MoveFileExW`). Desde la 2.4b, el asiento: desplazamiento del ojo del conductor en cm (± 15), solo para la cámara del ojo.
- Ventana o pantalla completa sin bordes a la resolución nativa del monitor (F11 o Alt+Intro; pantalla completa de escritorio de SDL, sin cambiar el modo de pantalla). La sincronización vertical y el ajuste del dt valen en los dos. El juego se juega en pantalla completa sin bordes: en ventana, con AMD en Windows 10, hay tearing y mucho más ruido de presentación, y eso queda fuera de alcance.

### 3.1 Ajuste del dt al refresco del monitor

Con sincronización vertical, los fotogramas duran un número entero de refrescos, pero el dt se mide al volver de la presentación y no en el refresco: lleva ruido. En ventana con la RX 580 a 60 Hz, un 16 % de los dt se alejan más de 1 ms del periodo y algunos hasta 2,3 ms, en parejas (+x, −x): instantes que llegan tarde. En pantalla completa sin bordes, solo un 0,3 % pasan de 1,5 ms. Con el acumulador a pelo, un fotograma de 16,2 ms da 3 pasos y el siguiente, de 17,1 ms, da 5. Lo que se ve en pantalla avanza `pasos hechos + alpha`, es decir, el dt usado; si ese dt varía un ±5 %, la velocidad aparente también, y en primera persona se nota como tirones. `FixedStepClock` (en `rally_loop`) lo corrige así:

- **Ajuste.** Con sincronización vertical, `FramePacer` le pasa el periodo de un refresco, con la frecuencia exacta como fracción de SDL (60000/1001 en 59,94 Hz). Si el dt medido está dentro de la ventana alrededor de un múltiplo k ≥ 1 del periodo, se usa k × periodo exacto. La ventana es proporcional: el menor de 2,5 ms y el 40 % del periodo (2,5 ms a 60 y 144 Hz; 1,67 ms a 240 Hz, donde 2,5 ms pasaría del medio periodo de 2,08 ms). Así siempre es menos de medio periodo, el múltiplo nunca es ambiguo y queda margen entre ventanas vecinas. Con 2,5 ms, el registro de la RX 580 en ventana (desvíos de hasta 2,36 ms) se ajusta entero; con 1 ms quedaban 295 de 1726 fotogramas sin ajustar, y con 2 ms, 17. Un fotograma perdido (~33 ms a 60 Hz) se ajusta a 2 periodos y da 8 pasos: el ajuste quita el ruido, no esconde los fotogramas perdidos. Fuera de la ventana, el dt pasa tal cual.
- **Deuda.** La diferencia entre lo medido y lo usado se acumula y se devuelve poco a poco: deuda/16 por fotograma, como mucho 0,1 ms, así que el dt usado varía menos de un 0,6 %. Si pasa de 4 ms, se paga entera en ese fotograma. El tiempo de juego no se separa del real más de eso: `tiempo real − deuda − tiempo de juego` es constante. Si un monitor dice 60 Hz y va a 59,95, la deuda se queda estable en ~0,3 ms y cada ~250 fotogramas sale uno de 5 pasos, sin salto visible.
- **Fase centrada.** Al activar el ajuste, la fracción del acumulador se coloca en medio paso, una sola vez. Con fotogramas de un número entero de pasos (60 Hz, 30 fps), alpha se queda cerca de 0,5 y el ruido no cruza el borde entre pasos: siempre 4 pasos a 60 Hz con hasta ±1,5 ms de ruido en el dt. Es un desplazamiento fijo del origen del tiempo de juego (menos de medio paso, 2,1 ms), no deuda: si se devolviera, alpha volvería al borde. Un fotograma fuera de la ventana no vuelve a centrar: suele ser un instante tardío que el siguiente compensa, y centrar sobre él deja alpha cerca del borde (con el registro de la RX 580 y 2 ms de ventana, 39 fotogramas de 3 o 5 pasos en 29 s frente a 19).
- **Qué se nota y qué no.** Lo que mueve la imagen a saltos son los fotogramas sin ajustar, que aplican el dt medido con su ruido. Un fotograma ajustado de 3 o 5 pasos avanza el tiempo de juego igual de suave: solo cambia en qué fotograma cae un paso. Pasa cuando el monitor no va a la frecuencia que dice (la RX 580 da 60 Hz y va a 60,015): alpha deriva, cruza el borde cada ~17 s y en el cruce hay unos fotogramas de 3 y 5 pasos de vaivén. Es lo correcto si el tiempo de juego no debe separarse del real.
- El acumulador y la deuda son enteros (ns × 240; un paso son 10⁹ unidades y 1/60 s, 4 × 10⁹ exactos). El tope de pasos por fotograma descarta también la deuda.
- Es solo del bucle de la plataforma: la simulación sigue viendo solo números de paso.
- Diagnóstico: `FrameHistory` guarda los últimos 240 fotogramas y la gráfica del contador (`frame_graph`) muestra su duración medida, el tiempo aplicado y los pasos, separa los fotogramas con pasos distintos de los previstos en perdidos (≥ 1,5 periodos) y ruido, y cuenta los sin ajustar. `FrameLog` escribe cada fotograma en `fotogramas_NNN.csv` junto al exe (tecla L en la demo, o `--frame-log` al arrancar; `--fullscreen` arranca en pantalla completa). `tests/data/frames_rx580_60hz.txt` es uno de esos registros y el test lo repite.

## 4. Física

### 4.1 Configuración de Jolt

- Doble precisión, con el origen en el centro del tramo y render relativo a la cámara (se resta la posición de la cámara en doble antes de pasar a float). Cuesta un 5–10 % de la física.
- Determinista entre plataformas y en un solo hilo: los callbacks de contacto llegan en orden fijo.
- Compilación sin `/fp:fast` y con `/fp:contract` desactivado.

### 4.2 Reglas de reproducibilidad

Jolt da el mismo resultado si las llamadas que modifican la simulación se hacen exactamente en el mismo orden ([documentación](https://github.com/jrouwe/JoltPhysics/blob/master/Docs/Architecture.md#deterministic-simulation)). Reglas del proyecto:

1. **Nada se añade ni se quita durante una pasada.** El tramo entero entra en Jolt antes de la salida, en lote y en orden fijo.
2. Toda la matemática de simulación y generación pasa por `rmath`. Al principio envuelve `std::`; si en la fase 9 hace falta, se sustituye por implementaciones propias.
3. Números aleatorios solo con PCG propio, nunca con las distribuciones de `<random>`.
4. Las entradas se graban por paso de física. Un test comprueba que la misma secuencia da el mismo tiempo dos veces (desde la fase 2).
5. Nada de la simulación lee el reloj del sistema, el número de fotograma ni datos del render.
6. Los identificadores de los cuerpos se crean en orden fijo; si hace falta, con `CreateBodyWithID`.
7. Idéntica entre PCs solo hace falta para las clasificatorias (fase 9): primero `_set_FMA3_enable(0)`, y si no basta, `rmath` propio.

### 4.3 Coche: controlador propio con neumático de calidad (opción B reforzada)

Se usa `VehicleConstraint` de Jolt (suspensión, contacto por cylinder cast) con un **`VehicleController` propio** que sustituye el neumático y la transmisión.

- **Fuerzas explícitas del neumático** aplicadas al cuerpo. `VehicleConstraint` solo se usa para la suspensión y el contacto (cylinder cast).
- **Neumático:** fórmula de Pacejka simplificada (B, C, D, E) longitudinal y lateral, combinadas por deslizamiento normalizado (elipse de fricción); el módulo sale del deslizamiento normalizado y la dirección pasa de la del vector normalizado (adherencia) a la de la velocidad de deslizamiento (deslizando), con una mezcla suave entre ρ = 1,5 y 3; el agarre baja al crecer la carga; deformación de la huella como estado (modelo transitorio: relajación de primer orden en desplazamiento, con integración exponencial), que vale a cualquier velocidad, parado incluido; resistencia a la rodadura = coeficiente × carga. Un juego de parámetros por superficie: asfalto, grava, tierra, nieve y arena. La carga de cada rueda sale de la suspensión del paso anterior.
- **Ruedas:** la velocidad de giro de cada rueda se integra con 4 subpasos por paso de física (960 Hz). Los subpasos solos no bastan: la rigidez efectiva de la rueda crece como 1/v y por debajo de unos 2–3 m/s oscilaría también a 960 Hz. Por eso el deslizamiento no se calcula dividiendo por la velocidad: sale de la deformación de la huella (κ_r = u/σ_x, α_r = atan(w/σ_y)). El freno y la rodadura son pares de Coulomb: nunca invierten el giro y bloquean la rueda mientras el par que la mueve no los supere. La fuerza que recibe el cuerpo es la media de los subpasos.
- **Implementación del coche base** (tarea 2.4; `sim/car_controller.*`):
  - Todo el trabajo va en `PostCollide`; `SolveLongitudinalAndLateralConstraints` no aplica nada. La fuerza media de los subpasos se aplica con `AddForce` en el punto de contacto y Jolt la integra en el mismo paso.
  - La carga de cada rueda es `GetSuspensionLambda() / dt` del paso anterior: incluye la barra estabilizadora y el tope.
  - Neumático (`sim/tire.*`, `step_tire`; tarea 2.5): por rueda, la deformación de la huella u y w (m) es estado. Con s_x = ω·r − v_x y s_y = −v_y, du/dt = s_x − (|v_x|/σ_x)·u y dw/dt = s_y − (|v_x|/σ_y)·w, integradas de forma exponencial, con σ_x y σ_y de la superficie. Deslizamiento relajado κ_r = u/σ_x y tan α_r = w/σ_y; normalizado ρ_x = κ_r/κ_pico, ρ_y = tan α_r/tan α_pico, ρ = |(ρ_x, ρ_y)|.
  - Curva normalizada única por superficie, la misma en las dos direcciones: f(ρ) = sin(C·atan(Bρ − E·(Bρ − atan Bρ))), con el pico en ρ = 1 y la asíntota en `slide_ratio`. El `.car` guarda μ pico, α pico, κ pico, `slide_ratio`, E, sensibilidad a la carga, σ_y, σ_x y rodadura por superficie; el lector calcula C = 2 − (2/π)·asin(slide_ratio) (la raíz entre 1 y 2) y B con Newton (30 iteraciones fijas); E ≥ 1 es un error al cargar. Fuerza elástica: módulo D·f(ρ), con D = μ(F_z)·F_z y μ(F_z) = μ pico·(1 − k·(F_z/F_z0 − 1)), F_z/F_z0 en [0, 3] y F_z0 = m·g/4; dirección mezclada (viñeta «Neumático»). |F| ≤ D por construcción.
  - Amortiguamiento de la carcasa (histéresis) sobre la velocidad de deformación de la huella: c_x·g·du/dt y c_y·g·dw/dt en el subpaso, con c = 2·ζ·√(k·F_z/g) y la rigidez de la huella en el origen, k = B·C·D/(κ_pico·σ_x) y B·C·D/(tan α_pico·σ_y). Parado es lo mismo que amortiguar el deslizamiento (du/dt = s_x), y en régimen estacionario (du/dt = 0) no cambia la curva ni la rigidez en curva; amortiguar el deslizamiento, c·s, sí la cambiaba a velocidad. g = clamp(1 − v_ref/`carcass_damping_fade`, 0, 1) con v_ref = max(|v| en el contacto, |ω|·r): 1 parado con la rueda quieta y 0 con el coche o la rueda por encima de la rampa, que llega hasta 10 m/s de v_ref (por encima, la relajación sola da ζ ≥ 0,4). Por debajo de la rampa, la fuerza al aterrizar no pasa por la relajación: el primer paso con carga ya lleva el amortiguamiento. Motivo: con la rigidez de la Pacejka, la guiñada del coche sobre la rigidez lateral de la huella (Cα/σ_y) serpenteaba a baja velocidad (4,5 Hz en asfalto, 2,4 Hz en grava, ζ ≈ 0,15 a 10 km/h), con la carcasa apagada a 3 m/s y solo la relajación para amortiguarla.
  - Velocidad del contacto: la del cuerpo en el punto de contacto (v + ω×r), salvo cuando Jolt no va a girar el cuerpo en el paso: `Body::AddRotationStep` no gira si |ω|·dt ≤ 1e-6 rad (|ω| < 0,24 mrad/s a 240 Hz) pero sí integra la traslación. Ahí el neumático usa la velocidad lineal. Si no, un cabeceo residual que nunca gira el coche hacía que v + ω×r diera cero en los contactos mientras el cuerpo se trasladaba (el coche parado se deslizaba ~4 µm/s). La condición es la misma expresión de Jolt (`PhysicsSystem.cpp:1641` y `Body.inl:92-93`), con la ω de antes del paso: apoyado, el paso frena la ω, y entre 1 y ~1,4 veces el umbral el neumático y Jolt pueden no coincidir durante un paso. Depende de Jolt 5.6.0: al actualizar Jolt, revisar esta condición (test de los dos lados del umbral).
  - Recorte de la huella: si ρ > ρ_max, u y w se escalan juntos hasta ρ_max = 1 + (ρ_alto − 1)·(1 − g). Parado y con la rueda quieta, ρ ≤ 1: límite de Coulomb en el pico, la huella desliza y no acumula (parada en rampa, sin «cuerda»). Con el coche o la rueda por encima de la rampa, ρ_alto es el deslizamiento normalizado de una rueda bloqueada que desliza a 75° (|(1/κ_pico, tan 75°/tan α_pico)|): la rueda entra en la rama descendente y una rueda bloqueada por debajo de 75° no llega al recorte, así que su fuerza va contra su velocidad de deslizamiento (con σ_x ≠ σ_y, el recorte desvía la dirección). Una rueda que patina con el coche parado desliza (v_ref = |ω|·r). La fuerza total (elástica y carcasa) se recorta a D. Sin carga (en el aire), u = w = 0.
  - El giro de la rueda es semi-implícito: ω' = ω + h·(T − r·F_x) / (I + h·r·∂F_x/∂ω), con ∂F_x/∂ω = ∂F_x/∂u·r·φ + c_x·r·g; ∂F_x/∂u es la derivada analítica de la curva con la dirección normalizada, nunca negativa (la rama descendente se trata de forma explícita), y 0 con la huella recortada o la fuerza en el límite. El freno y la rodadura (c_rr de la superficie × F_z × r) entran como pares de Coulomb en el mismo esquema: nunca invierten el giro y dejan la rueda en ω = 0 mientras el par que la mueve no los supere; frenando al límite, la rodadura no se suma a la fricción: la fuerza en el suelo está limitada por μ·F_z.
  - El tester de las ruedas hace el cast del cilindro con el radio de la condición de la rueda y pone el contacto bajo su centro, porque el punto más profundo del cilindro de Jolt salta de un borde al otro del ancho. La media de h se toma sobre 3 × 3 muestras de la huella.
  - Muelle y amortiguador de cada rueda con la masa suspendida de su esquina (carga estática / g): k = m·(2πf)² y c = 2·ζ·√(k·m), en modo `StiffnessAndDamping` de Jolt. Así la frecuencia del `.car` es la del coche (compresión de equilibrio g/(2πf)²). Sin masa no suspendida aparte.
  - Los anclajes de la suspensión se colocan en `build()` con esa rigidez para que el coche quede horizontal en equilibrio. Las durezas blanda y dura (`[settings]` del `.car`, tarea 2.8) multiplican frecuencia, ζ y barras con el anclaje de la media: misma altura, actitud y recorrido libre hasta el tope en parado; la blanda con precarga del muelle (`mSuspensionPreloadLength`) y la dura con la extensión máxima más corta (Jolt no admite precarga negativa).
  - Prueba de estabilidad de las ruedas (barrido): los cambios de signo de ω·r − v se cuentan solo con la rueda girando (una rueda bloqueada por fricción estática tiene ω = 0 y no puede oscilar); con el coche parado y las ruedas bloqueadas todo el último segundo, |v| en el contacto < 1 cm/s.
- **Velocidad cero y baja velocidad:** sin casos especiales. A velocidad cero, la deformación de la huella es un muelle (rigidez B·C·D/σ de la superficie) con límite de Coulomb en el pico: sujeta el coche parado en pendiente con freno, y sin freno hasta lo que sujeta la rodadura. Cerca de parado se suma un amortiguamiento de la carcasa que desaparece a `carcass_damping_fade`. Sin ancla ni mezcla de modelos.
- **Motor:** curva de par según las RPM; turbo con presión de primer orden (constante de tiempo, umbral de RPM, válvula de descarga), que da el retardo real. Sin nitro.
- **Transmisión:** sin embrague ni calado; cambio automático (con espera limitada en derrape) y secuencial; diferencial central con reparto de par fijo y viscoacoplador; autoblocantes delantero y trasero. ABS por rueda y control de tracción como ayudas del jugador (2.8): solo recortan el pie del freno y el acelerador del motor, sin estado, en los subpasos de 960 Hz (`sim/car_controller.h`). Caja R – N – 1ª … 5ª en los dos modos: bajar de N a R y, en automático, de 1ª a N, solo con |v| del cuerpo < 6 km/h (`kReverseEngageSpeed`, `sim/drivetrain.h`), hacia delante o hacia atrás; `update_gearbox` recibe ese módulo en `GearboxInput::body_speed` (infinito por defecto: en marcha). Rodando hacia delante, el embrague en arranque patina y frena el coche; al ralentí no muerde y el coche sigue rodando como en N. `kGearStopSpeed` (2 km/h) queda solo para el `car = stopped` de las acciones (`src/game`).
- **Chasis:** frenos con par máximo y reparto por eje; freno de mano en las traseras; barras estabilizadoras (`VehicleAntiRollBar` de Jolt); resistencia aerodinámica (CdA, sin carga aerodinámica); geometría de dirección (ángulo máximo y Ackermann). Disposición por datos: 4×4 con diferencial central o propulsión trasera.
  - Barras estabilizadoras: Jolt aplica la barra como sesgo de la parte blanda del muelle, y la barra efectiva es K·dt·(c + dt·k). `make_car_constraint` le pasa K / (dt·(c + dt·k)) por eje, con el k y el c del ajuste, para que la efectiva sea la K del archivo (manejo-1).
- **Embrague automático interno** para arrancar desde parado: el jugador no tiene embrague ni puede calar, pero entre el motor y las ruedas hay un acoplamiento que patina al arrancar. Con el freno de mano, en los 4×4 se desacoplan el diferencial central y el embrague.
- **Estado del coche dentro de Jolt:** el `VehicleController` propio guarda todo su estado (giro de las ruedas, deslizamientos relajados, motor, turbo, marcha, temporizadores) en su `SaveState`. El ABS y el control de tracción no tienen estado: se calculan en cada subpaso con el estado del controlador. Así entra en el `SaveState` de Jolt, en la huella y en el cambio de host. Fuera de Jolt solo quedan los valores aplicados de la entrada (`ControlState`) y los botones del paso anterior. Se divide en estado dinámico (se pone a cero al recolocar) y condición por rueda y del coche (radio efectivo; después daños, presión, pinchazos): persiste al recolocar y viaja en el cambio de host.
- **Construcción:** el cuerpo del coche, la `VehicleConstraint` y su step listener se añaden en `build()`, antes de `seal()`. Cambiar de configuración o de ajustes reconstruye el mundo (antes de la pasada). Recolocar mueve el cuerpo y pone a cero velocidades y estado de las ruedas; nunca quita ni añade nada. El coche no se duerme. Lo que pueda aparecer durante una pasada (gato, ruedas de repuesto y objetos del inventario, fase 8) se crea en `build()` desactivado o aparcado; aparecer es activar o mover, nunca añadir.
- **Posición del ojo del conductor** en el archivo del coche: la usan la cámara y, en la fase 4, el cálculo de ceguera.
- **El coche se define en un archivo de datos** (`data/cars/`): masas, inercias, geometría, suspensión, neumáticos, motor, turbo, transmisión y diferenciales. Cada configuración de prueba es un archivo. Texto `clave = valor` con unidades en el nombre de la clave cuando no son SI (`max_steer_deg`), leído con un lector propio y `std::from_chars` (no depende del idioma de Windows). Sin dependencias nuevas. Una clave desconocida o que falta es un error al cargar.
- **Microrrelieve:** `VehicleCollisionTester` propio que desplaza el contacto según la media de la altura sobre la huella. En la zona de pruebas de la fase 2, `h(x, z)` en coordenadas del mundo; desde la fase 3, `h(s, t)` sobre el tramo. Siempre la misma función para el render y para la rueda. En el modo a ciegas de la zona de pruebas, el dibujo no aplica h, para no delatar la superficie; la rueda sí.
- **Presupuesto:** ≤ 0,5 ms por paso de simulación (coche y mundo de pruebas) en el equipo de pruebas (i3-8100).
- Referencia de estudio: el SDK de vehículos de PhysX es de código abierto (BSD-3); su neumático y su transmisión se pueden estudiar y adaptar citándolo.
- **Prueba de aceptación (fase 2)**, con mando, con la configuración elegida para el juego, medida con la telemetría por `tools/telemetry/drift_check.py`. Ángulo de deriva β = atan2(v lateral, v longitudinal) del centro de masas en ejes del coche, con media móvil de 0,1 s. Trompo = |β| > 90°.
  - **Sostenido** (círculo de grava de 40 m de radio): una ventana continua con |β| > 15°, freno y freno de mano a 0 y el coche a 40 ± 8 m del centro, en la que la posición barre ≥ 180° alrededor del centro.
  - **Progresivo** (mismo círculo): desde un derrape sostenido ≥ 0,5 s, se suelta el acelerador (aplicado < 10 %). En los 0,5 s siguientes, |β| baja al menos un 25 % y el radio de la trayectoria es menor que al soltar; en los 2 s siguientes, sin trompo.
  - **Recogida** (explanada de grava): con ≥ 95 km/h y |β| ≥ 20° en su máximo (t0), y contravolante (dirección hacia el exterior del giro durante ≥ 0,2 s), |β| < 5° durante 0,5 s seguidos antes de t0 + 2 s, sin trompo.
  - **Implementación en `drift_check.py`** (2026-10-04, tarea 2.3, aprobada por Lucas). Valores aplicados de la telemetría (`columns.md`); posición y velocidad del centro de masas.
    - **β y radio:** con velocidad horizontal < 3 m/s, β no está definido. Esos pasos cortan las ventanas, no cuentan para trompo y no entran en la media móvil. El CSV escribe el β calculado y las gráficas en pantalla lo muestran como 0.
      - La media móvil va hacia atrás, de 24 pasos (0,1 s), sobre β desenrollado y solo con los pasos definidos seguidos.
      - El radio de la trayectoria es |v|³ / |v × a| en el plano (x, z), con v y a suavizados con la misma media.
    - **Sostenido:** freno y freno de mano aplicados exactamente a 0. El barrido es el valor absoluto del ángulo neto desenrollado de la posición alrededor del centro dentro de la ventana. Una ventana se informa (PASA o NO PASA) si dura ≥ 0,5 s.
    - **Progresivo:**
      - Soltar (t_r) es el primer paso con el acelerador aplicado < 10 %. Los 0,5 s anteriores cumplen las condiciones del sostenido salvo el barrido, con el acelerador ≥ 10 %.
      - La caída de |β| y el radio se miden en el mismo instante, t_r + 0,5 s, con los valores suavizados: |β(t_r + 0,5)| ≤ 0,75·|β(t_r)| y r(t_r + 0,5) < r(t_r).
      - Sin trompo en [t_r, t_r + 2 s].
    - **Recogida:**
      - t0 es el paso de |β| máximo de cada intervalo seguido con |β| ≥ 20°. Los 95 km/h se exigen al empezar el intervalo (primer paso con |β| ≥ 20°), no en t0.
      - Contravolante: dirección aplicada con el signo de β y |dirección| ≥ 5 % durante ≥ 0,2 s seguidos, entre el inicio del intervalo y t0 + 2 s.
      - Tiempo de recogida: el primer paso desde t0 a partir del cual |β| < 5° se mantiene 0,5 s seguidos, menos t0. Pasa si es < 2,0 s; la ventana de 0,5 s puede acabar después de t0 + 2 s.
      - Sin trompo desde t0 hasta el final de esa ventana.
    - **Candidatos descartados:** además de PASA y NO PASA, el script lista los candidatos que no llegan a evaluarse, con su motivo: velocidad al empezar < 95 km/h, ventana < 0,5 s, derrape fuera de 40 ± 8 m del centro o derrape previo < 0,5 s al soltar.

  Si no pasa tras el ajuste (tarea 2.10), se reconsidera cambiar de motor de física. Referencia: el paso límite por un radio de 40 m en grava es de ~60 km/h (√(μ·g·r), μ ≈ 0,7).
- **Carretera de prueba de la zona (tarea 2.6b, `sim/test_road`)**: el manejo se ajusta y se juzga también en una carretera estrecha, no solo en la zona abierta. Va desde constantes, en el mismo `HeightFieldShape` de la zona: sin piezas de colisión aparte bajo la calzada, por la junta de la 2.5.
  - **Trazado:** 992,5 m de punto a punto al oeste de la zona, con la salida en (−390, 300) hacia el norte. Antes de la salida, una entrada de 20 m, y tras la meta, una frenada de 100 m, sin cronometrar. Piezas: recta de 150 m, derecha R 150 · 40°, recta de 80 m, izquierda que se cierra (R 50 · 60° + R 35 · 30°), S de R 40 · 45° + 45°, cresta, izquierda R 60 · 50°, bajada del 7 %, horquilla a la derecha R 12 · 180°, subida del 5 % con izquierda R 90 · 60° y recta de 100 m.
  - **Sección:**
    - calzada de 6 m, de grava o de asfalto (elegible al construir; U en la demo);
    - arcén de arena de 1,6 m;
    - cuneta de tierra en U de 3,25 m y 0,4 m de fondo (0,75 m de fondo plano y laderas en coseno);
    - berma de 1 m;
    - talud de tierra (28 m rectos y redondeos de 1 m) hasta la altura 0 de la zona, a 30 m del borde de la cuneta.

    Son los anchos mínimos que la rejilla de 0,75 m deja en cualquier ángulo: al menos una celda de arena en la normal y más del 85 % del fondo de la cuneta. Con 1 m de arcén hay secciones sin arena, y una V de 1,5 m conserva el 32 % de su fondo.
  - **Relieve:**
    - eje a +5,55 m en la salida, para centrar el trazado en el 0 de la zona: +7,05 m en la cresta y −7,05 m en la horquilla;
    - curvas verticales de 20 m dentro de cada tramo con pendiente;
    - cresta de 1,5 m en 40 m, con tres parábolas (vaguadas de 6 m y R 40 m; cumbre de R 93 m). La vaguada comprime la suspensión hasta el tope desde 70 km/h y el rebote hace saltar el coche desde 80 km/h (0,14 s; a 100 km/h, 0,35 s), no a los 109 km/h de √(g·R); a Lucas le gusta el salto y se queda (hallazgos de la 2.6b);
    - peralte del 4 % en las curvas 4 y 6 y del −3 % en la 2, con transiciones de 20 m centradas en los extremos del arco;
    - junto a la horquilla, la bajada y la subida se juntan: en trinchera las dos, gana la más baja (continua, sin más pendiente que cada una).
  - **Árboles:** 226 cilindros estáticos de Jolt (r 0,25 m), creados en `build()` detrás de los muros. Van a 8,6–13,6 m del eje, separados 6–15 m en la fila (4–8 m en el exterior de la horquilla y de la curva 4), con PCG32 de semilla fija; ninguno dentro del círculo de la horquilla. Entran en el hash de la zona.
  - **Cronómetro de punto a punto** (`RoadTimer`): cruzar la salida empieza una pasada; recolocar la marca y cuenta las veces; hacia atrás no cuenta. Va al pie de la grabación (formato 6) y a la telemetría (`road_time`, `road_resets`, `road_runs`).
  - **Recolocación:** puntos en s = −10 y cada 100 m. A menos de 40 m del eje, recolocar lleva al último con s ≤ la del coche: nunca hacia delante.
  - **`tools/telemetry/road_check.py`:** por pasada, el tiempo, las recolocaciones, las salidas (centro de masas a más de 4,6 m del eje), la velocidad mínima en la horquilla y el |β| máximo por curva.

### 4.4 Interior del coche [post-1.0]

Segundo `PhysicsSystem` en coordenadas del coche, al que se le aplican como fuerzas las aceleraciones del coche (lineal, centrífuga y de Coriolis). Menos de 10 objetos, dormidos hasta un golpe fuerte. No afecta al manejo. El host lo simula y envía las posiciones de los objetos sueltos; quien coge un objeto tiene su autoridad mientras lo sujeta.

## 5. Seguimiento del coche en el tramo

Coordenadas del trazado: `s` (distancia a lo largo de la carretera) y `t` (desplazamiento lateral).

- **Incremental en cada paso:** se busca solo en la ventana de `s_prev − 20 m` a `s_prev + d + 20 m` (d, lo que se ha movido el origen del coche en planta). Proyección exacta en rectas y arcos (los de más de π se parten al cargar) y, en clotoides, Newton protegido por bisección desde los mínimos de unas muestras del eje a ≤ 0,5 m (`sim/stage_track.h`, `StageTrack::project`). Así dos lazadas de una horquilla que pasan a pocos metros nunca compiten. Si el mínimo cae en un borde de la ventana que no es un extremo del tramo, se adquiere con el índice.
- **Prolongaciones:** recta de 20 m antes de s = 0 y de 250 m tras la meta (frenada con ABS desde 150 km/h en nieve, ≈ 191 m), con el rumbo, la pendiente, el peralte, los semianchos y la superficie de cada extremo. Fuera de [−20, L + 250], `s` se queda en el extremo y el coche no está en carretera.
- **Índice espacial** (celdas de 10 m en planta, en un vector ordenado, con los intervalos de `s` del eje a menos de 60 m de cada celda y, aparte, los que pasan a menos del núcleo más ancho): para adquirir la posición (al salir de la ventana, tras un vuelo largo) y, fuera de la carretera, para ver en cada paso si el coche ha vuelto a la calzada de cualquier pasada (`on_any_road`, que mira cada mínimo local, no solo el eje más cercano).
- **En carretera** mientras el pie es perpendicular y `|t|` ≤ semiancho de ese lado + 1 m de arcén. La altura no cuenta. El punto de recolocación (`reset_s`) es el máximo de `s` en los pasos en carretera.
- **Atajo:** al volver a la carretera de cualquier pasada en `s_ret`, si `s_ret − exit_s` supera en más de 30 m a lo recorrido fuera desde `exit_s` (la `s` del último paso en carretera), se recoloca en `exit_s` y cuenta un atajo. Si no, sigue desde `s_ret` (cortar por la cuneta, o caer a una pasada anterior, vale).
- **Pasada:** empieza con `reset_s` > 0,10 m; un parcial al pasar cada múltiplo de 1000 m de `reset_s` que quede a ≥ 200 m de la meta, y la meta al llegar a L. Un atajo no cuenta parciales ni meta. La simulación cuenta pasos, recolocaciones y atajos; la penalización la aplica quien enseña el tiempo.
- **Al cargar** (`StageTrack::build`), error «s = …: …» si la malla se plegaría en una curva (|R| ≤ semiancho interior + arcén + 0,5 m) o si los núcleos de dos puntos con |Δs| > 50 m quedan a menos de 1,5 m.
- Todo lo que necesita "dónde está el coche" lee `s` y `t`: giro del mapa, microrrelieve, notas, puntuación por curva, recolocación.
- **Tests** (`tests/sim/test_stage_track.cpp`): `lazadas.stage` recorrido a 10, 50 y 120 km/h por el eje y a ±2 m, sin saltos ni retrocesos de `s`; la línea recta de una lazada a la siguiente es un atajo y la vuelta a una pasada anterior no; un corte de curva 0,5 m por debajo del margen vale y 0,5 m por encima no.

## 6. Tramos

### 6.1 Formato

Un tramo es una lista de primitivas (recta, clotoide, arco) con superficies y parámetros de entorno. El primer tramo se escribe a mano en ese formato como archivo de texto; el generador produce el mismo formato. Un tramo se guarda como semilla + parámetros + versión del generador (pocos KB).

**Esqueleto e irregularidad.** Las primitivas son el esqueleto: sobre ellas se calculan `s`, `t`, las notas, el ritmo y la tablet. La malla visible y la de colisión se construyen con una capa de irregularidad: desplazamiento lateral del eje d(s), semianchos w_izq(s) y w_der(s), peralte θ(s) y ondulación vertical z(s). Son sumas de pocas ondas sembradas con PCG desde la semilla del tramo, con amplitudes y longitudes de onda en datos por entorno. Se calcula al cargar, nunca en el paso. El borde y la salida de pista usan d(s), w_izq(s) y w_der(s). Las curvas del generador son perfiles de curvatura κ(s) con entrada y salida asimétricas, no solo un arco con clotoides simétricas.

**Formato 1 (`.stage`, lote 3).** Lo lee `sim/stage_axis.h` (`StageAxis::parse`; `kStageFormatVersion = 1`). Es solo el esqueleto: la irregularidad, los arcenes, el terreno y los objetos son del formato 2 y siguientes, y el número de versión es el gancho (no se reservan claves). Texto `clave = valor` y secciones `[nombre]`, comentarios con `#`, claves en inglés, unidades SI, números con `std::from_chars`:

```text
format = 1                 # la primera clave del archivo
name = <texto>
start_x = <m>              # mundo: x al este, z al sur (zone_axis.h)
start_z = <m>
start_heading_deg = <°>    # rumbo de salida: 0 = norte (−z), + a la derecha
start_height = <m>         # altura del eje en s = 0 (igual a la del primer pvi)

[plan]                     # planta, en orden; s empieza en 0
straight <L>
arc <L> <R>                # R con signo: + derecha, − izquierda
spiral <L> <R0> <R1>       # curvatura lineal de 1/R0 a 1/R1; inf = recta

[profile]                  # alzado: puntos de intersección vertical
pvi <s> <altura> <L_curva> # rasante recta entre PIV; parábola de L_curva centrada en cada PIV

[bank]                     # peralte, lineal entre puntos
bank <s> <%>               # dy/dt de la calzada en %, + sube hacia la derecha (como RoadPoint::bank)

[width]                    # semianchos de la calzada, lineales entre puntos
width <s> <izquierda> <derecha>

[surface]                  # superficie de la calzada desde s hasta la línea siguiente
surface <s> asphalt|gravel|dirt|snow|sand
```

Reglas (cada una que no se cumple es un error «línea N: …» y el tramo no se carga):
- `format` es la primera clave y vale 1. Las cinco secciones están, una vez cada una y no vacías; las cinco claves de la cabecera también. Una clave, sección o primitiva desconocida, que falta o repetida es un error, y también un número de valores distinto del de su primitiva.
- L > 0. |R| ≥ 5 m; R = 0 no vale. `inf` solo vale como R0 o R1 de `spiral`; `nan` e `inf` en otro sitio son números mal escritos.
- El primer `pvi` va en s = 0, con la altura de `start_height`, y el último en s = longitud (±1·10⁻⁶ m: la longitud es la suma de las L), los dos con L_curva = 0. L_curva ≥ 0. Las s crecen y ninguna curva vertical se solapa con la anterior (tocarse vale).
- En `[bank]`, `[width]` y `[surface]`, la primera línea va en s = 0, las s crecen y ninguna pasa de la longitud (±1·10⁻⁶ m). El último valor sigue hasta el final. Los semianchos son > 0.

Geometría (`StageAxis::pose(s)`, con s acotada a [0, longitud]; se calcula todo al cargar y `pose` no reserva memoria):
- Rumbo θ(u) = θ₀ + κ₀·u + (κ₁ − κ₀)·u²/(2L) en cada primitiva, continuo en todo el tramo y sin envolver a [0, 2π). Rectas y arcos, exactos con las fórmulas de `zone_axis.h`; clotoides, por Gauss–Legendre de 5 puntos desde nodos de posición cada metro como mucho.
- Intervalos semiabiertos: en una junta vale ya la primitiva nueva; la curva vertical de un PIV ocupa [s − L_curva/2, s + L_curva/2); con L_curva = 0, la pendiente nueva vale desde la s del PIV; una superficie nueva vale justo en su s.
- El peralte del archivo va en %; el de la pose, en tanto por uno (dy/dt).
- `hash()`: FNV-1a de los datos leídos, campo a campo (todo menos `name`), para comprobar que los dos PC tienen el mismo tramo.

**Formato 2 (lote 7): la capa de irregularidad.** `format = 2` admite la sección opcional `[irregularity]`; en un `format = 1` es un error. Sin ella, un formato 2 es el formato 1. `kStageFormatVersion = 2` es el mayor que se lee. `StageAxis::hash()` empieza por el formato del archivo, así que un formato 1 da el hash de siempre; en el formato 2, acaba con la sección. Una línea por palabra, cada componente opcional (sin ella no hay ondas) y como mucho una vez:

```text
[irregularity]
seed <entero de 64 bits>      # obligatoria si hay sección
axis   <A m> <λmin> <λmax>    # d(s): el centro de la calzada se aparta del eje
width  <A m> <λmin> <λmax>    # ω(s): onda larga de cada semiancho (ancho variable)
edge   <A m> <λmin> <λmax>    # ε(s): onda corta del borde exterior de cada arcén
bank   <A %> <λmin> <λmax>    # β(s): peralte añadido
height <A m> <λmin> <λmax>    # z(s): ondulación vertical
scale  <s> <factor ≥ 0>       # escala de todas las amplitudes; primera en s = 0, s crecientes
```

A ≥ 0 y 1 m ≤ λmin ≤ λmax. Hay siete canales (d, ω y ε de cada lado, β y z), cada uno `σ(s)·G(s)·W(s)` (`sim/stage_irregularity.h`):
- **W:** 4 ondas `a·sin(k·s + φ)` con `Pcg32(seed, canal)`. λ log-uniforme, una por cada cuarto de [log λmin, log λmax]; φ uniforme; a ∝ λ con Σa = A. El pico nunca pasa de A, y las ondas cortas, que son las que curvan, llevan menos (presupuesto de curvatura; no es el espectro de ISO 8608).
- **σ, la escala:** entre dos puntos, un paso suave (3u² − 2u³), no lineal, para que d', z' y β' no salten en los puntos. Cada tramo entre dos puntos es su propia rampa (una rampa son dos puntos); antes del primero y tras el último, constante.
- **G, el apagado en curvas** (d, ω y ε): un paso suave de 45 m sobre la distancia en s al conjunto donde \|κ del esqueleto\| > 1/30 m⁻¹. En las curvas de radio menor de 30 m no se desvía el eje, no cambia el ancho y no se rompen los bordes; el peralte y la ondulación no se apagan.

Se calcula al cargar; evaluar no reserva memoria.

El esqueleto no cambia (`s`, `t`, `pose`, `project`, la tablet y las notas). La calzada real va sobre la normal del esqueleto (`StageTrack::road`, `road_edges`):
- centro en t = d;
- calzada de d − (w_izq + ω_izq) a d + (w_der + ω_der);
- arcenes de 1 + ε;
- plano Y = y0 + (peralte + β)·t, con y0 = y + z − β·d (el centro queda a y + z + peralte·d).

La usan la malla, «en carretera», el microrrelieve, `e(s)`, la salida y la recolocación (en el centro real, con el rumbo de la línea central).

**Validación al cargar.** Cada canal se muestrea a ≤ λmin/16, y lo medido × 1,02 (lo que ese paso puede subestimar) se compara con su límite:
- \|d''\| ≤ 0,01 m⁻¹;
- \|z''\| ≤ 0,0033 m⁻¹;
- \|β'\| ≤ 1,5 %/m.

Además, el eje del esqueleto queda dentro de la calzada y los arcenes miden ≥ 0,5 m. El error dice la s, lo medido, el límite y qué bajar («s = …: la desviación del eje curva 0.0112 m⁻¹ y el límite es 0.0100 m⁻¹: baja 'axis' o alarga su onda»). No se usa la cota analítica, que supone las ondas en fase y es hasta 3 veces lo medido. Las validaciones de siempre usan el núcleo real.

`stage_text_without_irregularity(texto)` da el mismo tramo sin la sección (la tecla de comparar): su suelo es el del esqueleto.

**Parte B (lote 8): lo que nota la rueda.** Cuatro líneas más, opcionales y como mucho una vez cada una, en `[irregularity]`:

```text
band      <A m> <λmin> <λmax>   # banda media (8–20 m), por h
washboard <A m> <λmin> <λmax>   # tabla de lavar (0,3 ≤ λmin ≤ λmax ≤ 2 m), en las frenadas
bumps     <hmin> <hmax> <n>     # baches sueltos: hondo o alto (m, ≤ 0,15) y cuántos por 100 m (≤ 30)
ruts      <hmin> <hmax>         # roderas: hondo (m, ≤ 0,10)
```

Un tramo sin ninguna se lee, se valida y se construye como antes, bit a bit; `StageAxis::hash()` solo las añade si están. Todo va por h, como el microrrelieve (`sim/stage_roughness.h`): la malla no cambia. Flujos de `Pcg32`: 7 la banda, 8 los baches, 9 las roderas, 10 la tabla de lavar. Las tablas por s van en la rejilla de 1 m de la velocidad de referencia (§6.7), que el tramo solo construye si hay parte B.
- **Banda media:** 4 ondas como las de §6.1 (a ∝ λ), por σ(s) y por una ganancia local g(s) en una rejilla de 10 m con paso suave: en cada muestra, g ≤ (L − z_o''·signo(b))/\|b\| con L = 0,92·a_eff/v_ref², b la banda sin ganancia y a_eff = min(0,5 g, 0,95 g − κ_v·v_ref²); el menor en ±10 m, pendiente ≤ 0,01/m y, como g' y g'' también curvan, se bajan los puntos donde la suma pasa del 98 % del límite. En todo el núcleo, con la franja de mezcla en el borde exterior del arcén.
- **Baches:** proceso de Poisson de n·σ_max por 100 m aceptado con σ(s)/σ_max, en [0, L]; ninguno en [s_inicio − 10, s_fin + 40] de cada salto. Forma d·(1 − u²)²·(1 − w²)², ℓ de 0,6 a 2 m, ancho de 0,5 a 1,5 m. Hondo U[hmin, hmax]·σ, 60 % hoyos, con tope 0,083 − 0,0039·a_ref − (σ·g·A_banda + tabla de lavar) m: el recorrido que queda en equilibrio menos 2 cm de margen, menos lo que baja el morro con la aceleración de la referencia en el sitio (√(a_lat² + a_long²) del perfil) y lo que sube debajo a la vez. El 70 % en una rodada (centro real ± 0,715 m ± 0,25 m), los demás en cualquier sitio de la calzada.
- **Roderas:** −D·c((\|w\| − 0,715)/0,30) + 0,3·D·c(w/0,35), w = t − centro real, c(x) = (1 − x²)². D = (hmin + (hmax − hmin)·q(s))·σ·G·S, con q de dos ondas lentas (40–120 m), G el apagado de las curvas de R < 30 y S = 0 en asfalto (rampa de ±5 m en cada cambio de superficie).
- **Tabla de lavar:** dos ondas iguales, una en cada mitad de [λmin, λmax], uniformes a lo ancho de la calzada. Envolvente: donde el límite activo del perfil es la frenada, en grava o tierra, media móvil de ±4 m, por σ; cada onda se apaga entre 45 y 60 Hz de v_ref/λ (a 240 Hz, ≥ 4 muestras por ciclo).
- **Validación:** con la parte B, el límite de la ondulación pasa a ser \|z_o'' + z_b''\|·v_ref² × 1,02 ≤ 0,5 g (`kStageVerticalAccelLimit`), y no 0,0033 m⁻¹: «s = …: la ondulación y la banda media dan … m/s² a v_ref … y el límite es 4.91 m/s²: baja 'height' o 'band', o alarga su onda». Sin parte B, el de siempre.
- **La rueda y el dibujo:** `stage_rough_frame(track, marco del microrrelieve)` una vez por rueda y paso, y `stage_rough_height(track, marco, s, t)` en cada muestra de la huella (`stage_rough_parts` da además la banda, la tabla de lavar, el caballón, las rodadas y los baches por separado, para el dibujo). Sin Jolt ni `SimWorld` en la firma, sin reservas y sin estado. `CarWheelTester` no la llama si el tramo no tiene parte B. `WheelTelemetry::h` lleva la suma.
- **Dibujo de la parte B** (`platform/stage_near_mesh`, `stage_near_lines`, `stage_near_draw`, `stage_draw`): el dibujo lee `sim::stage_rough_parts` (la misma función que la rueda) y no copia nada. El núcleo se parte en la «zona» (calzada, arcenes y 0,34 m de cuneta; las columnas 32 a 54 de cada sección) y el «resto». Hasta `kNearRadius` (60 m) del ojo, la zona la sustituye una malla cercana por trozo de 64 m de s, construida por intervalos de sección con un presupuesto de 1,5 ms de CPU por fotograma (`StageNearCache`, sin ventana; los trozos a ≤ 85 m del ojo, soltados a > 140 m): nodos cada 0,15 m en s y 0,10 m en t sobre los triángulos del núcleo (la altura base es exacta) más un nodo en el centro de cada bache; la subida de la parte B (`band + ridge + rut + bump`; sin la tabla de lavar) se apaga en el shader entre `kNearFadeStart` (45 m) y el radio. Si el trozo cercano no está listo, la zona del núcleo se dibuja entera (nunca hay hueco). Más allá del radio, tiras de color en las rodadas. Las líneas de salida llevan la misma subida. Sin parte B (o con U) no hay zona: los búferes del núcleo son los de antes.

### 6.2 Analizador de tramos reales (herramienta Python, fuera del juego)

Fuentes:

| Fuente | Aporta | Licencia |
| --- | --- | --- |
| OpenStreetMap | Trazado en planta | ODbL, cita obligatoria |
| Mapas de los organizadores de rallies | Qué tramo de carretera es el tramo cronometrado | Solo referencia |
| MDT02 / MDT05 del PNOA-LiDAR (CNIG) | Altura del terreno, malla de 2 y 5 m | CC BY 4.0 |
| EU-DEM de la Comisión Europea y AEMA, vía OpenTopoData | Cotas del banco regional fuera de España, a 25 m, y contraste con MDT05 | Política de datos de Copernicus. Procedencia y transformaciones documentadas en `tools/stages/datos/informe.md` |
| MDS normalizado del PNOA-LiDAR | Altura de vegetación y edificios | CC BY 4.0 |
| Copernicus DEM (30 m) | Paisaje de fondo | Libre con cita |

El banco se compone de carreteras de referencia por región, cronometradas o sin longitud oficial. Las cronometradas llevan fuente y se contrastan con la longitud oficial dentro del 5 %. Cada ficha documenta región, origen, firme y personalidad. El firme desconocido participa en el conjunto de montaña y queda fuera de las distribuciones específicas por superficie. Finlandia se analiza aparte como referencia rápida. Las estadísticas orientan el ritmo del generador y dejan margen para la conducción y la cooperación.

1. Planta. Sobre el eje de OSM se miden cambios de dirección y separaciones. Los umbrales de 12° de giro y 40 m entre curvas del mismo sentido pertenecen al analizador. Las trazas con espaciado insuficiente para estimar radios conservan sus giros. Las distancias entre partes se miden de eje a eje en planta para diferencias de recorrido mayores de 50 m, con ruido de OSM de ±2 m.
2. Alzado. En España se usa MDT05 del IGN/CNIG a través de WCS (`Elevacion4258_5`, EPSG:4258, CC BY 4.0 scne.es) y en el resto del banco europeo, EU-DEM de 25 m. Se toman cotas cada media celda, 2,5 o 12,5 m, se descartan recorridos con datos primarios ausentes y se interpola entre los apoyos de puentes y túneles. La gaussiana vertical usa σ de 3 o 15 m, respectivamente. Para los radios se elige la mejor resolución que recupera los acuerdos críticos de `lazadas` y `sierra`. En el lote 12 solo pasa MDT05. Las pendientes y los radios del terreno requieren contraste con el firme.
3. Distribuciones. Pares y tríos se forman dentro de cada carretera. Se miden densidad, giros, radios, distancias entre curvas, pendientes y radios verticales. Se publican grupos por firme y, cuando se separan las medianas de giro, por personalidad. Los histogramas se identifican por nombre y superficie.
4. Quedan para el desarrollo posterior el ajuste de rectas, arcos y clotoides por mínimos cuadrados y programación dinámica, la visibilidad desde el ojo con terreno y vegetación, la fracción ciega y las combinaciones de cresta y curva. El perfil v1 no infiere la irregularidad, el peralte ni el ancho del firme.

El perfil v1 de montaña está en `tools/stages/datos/montana.pace`. Su sección `[limits]` guarda mediciones y bases de muestra. La pendiente absoluta p99 pondera por longitud las fuentes de montaña. Los radios p1 y las distribuciones verticales proceden de la fuente que pasó la prueba de resolución. El generador leerá el perfil al incorporar los datos a `data/stages/`. Las fichas, las atribuciones y el análisis de las fuentes quedan en `tools/stages/datos/`.

### 6.3 Generador

1. **Terreno primero:** relieve con desagüe y erosión fluvial. La carretera sale de una búsqueda de menor coste que sube a un collado y baja por otra vertiente, con la longitud pedida y sin pisarse.
2. **Ritmo:** lo da el relieve, con el suavizado y el coste de giro como mandos. Se contrasta con el banco usando su mismo analizador; no se muestrean sus distribuciones.
3. **Ceguera por diseño:** crestas, vegetación y muros con la frecuencia que miden los tramos reales.
4. Señales, parciales, peligros y perfiles de velocidad **en los dos sentidos**.

El diseño y los criterios, en `docs/plan/e1-diseno.md`.

Si una semilla no valida, se prueba la siguiente de forma determinista (semilla + 1). Generador con PCG y `rmath`, mismos flags que la física.

### 6.4 Validador en 4 capas

| Capa | Comprueba | Coste |
| --- | --- | --- |
| 1 · Geometría | Sin autointersecciones ni pliegues; hueco entre los arcenes de dos partes con \|Δs\| > 50 m de al menos `min_gap` (3,11 m por defecto: cuneta y talud de `StageTrack::build`, más 1 cm de margen de muestreo; el lote 13 lo sube si el banco de tramos reales lo pide) y de lo que pide el muro de 80° de la banda con el desnivel entre las cabezas de las cunetas (hueco ≤ 20 m); en el interior de las curvas, la cuneta, el talud mínimo y el muro de 80° caben antes del centro de curvatura; pendientes, radios verticales y ritmo del peralte en las juntas dentro de sus límites. Mira el esqueleto con las prolongaciones de entrada y frenada (`gen::validate_geometry`, `src/gen/geometry_validator.h`). | Milisegundos (33 ms en 30 km, Release) |
| 2 · Ritmo | Distribuciones parecidas a las reales, por debajo de un umbral de distancia estadística | Milisegundos |
| 3 · Visibilidad | Fracción ciega dentro del rango real, calculada con los ocluyentes que el render garantiza | Menos de 1 s |
| 4 · Piloto IA | Corre el tramo con la física real al 90 % de la velocidad de referencia en los dos sentidos: vuelos, aterrizajes fuera de la carretera, curvas imposibles. Su tiempo da el tiempo de referencia de cada coche | Segundos |

Para que la capa 4 no haga esperar en equipos modestos: los dos sentidos en dos hilos a la vez, solo en las zonas de riesgo (crestas, saltos, secuencias cerradas) empezando unos cientos de metros antes, mientras se eligen coche y ajustes, y con caché de semillas ya validadas. El piloto IA es una herramienta interna, no un bot jugable.

### 6.5 Ceguera y render

La ceguera se calcula con geometría y el conductor ve el render; las dos cosas deben coincidir.

- **Ocluyentes declarados:** cada objeto que el cálculo cuenta como opaco tiene una forma de ocultación simple (muro, ladera, masa de bosque).
- **Masa de bosque:** borde de tarjetas solapadas sin transparencia hacia la carretera y relleno oscuro detrás, no árboles sueltos con huecos.
- **Distancia garantizada:** ningún ocluyente declarado se quita por LOD ni culling antes de unos 200 m.
- **Calidad mínima:** la ceguera se calcula con el ajuste gráfico más bajo, y ningún ajuste puede ocultar menos.
- **Herramienta:** el visor de semillas puede renderizar la vista del conductor cada 10 m y comparar la carretera visible con la calculada.

### 6.6 Carga

| Qué | Cómo se carga |
| --- | --- |
| Descripción y validación | Enteras, antes de la salida |
| Física: carretera y franja de terreno de unos ±60 m | Entera, antes de la salida, en lote. Más allá no hay colisión: la regla de atajos recoloca el coche |
| Gráficos: mallas, vegetación, terreno cercano | Por ventana alrededor del coche. Las mallas se calculan en un hilo de fondo y se suben a la gráfica en el hilo principal con un límite por fotograma (OpenGL solo admite subir desde el hilo de su contexto) |
| Paisaje lejano | Baja resolución, entero |

**Física del tramo (formato 2, lote 6, `sim/stage_ground.h`).** Un cuerpo estático con un compuesto {malla, compuesto de baldosas}, creado en `build()` antes de los cuerpos de la descripción. Se calcula al cargar, sin hilos, con `rmath`, y lo mismo sirve para el dibujo. Un solo generador de suelo.
- **Malla:** por sección, el núcleo (calzada y arcén en un plano con el peralte) y, a cada lado, la banda de entorno, desde el vértice del borde del arcén y con su dirección y su pendiente (de los vértices, no de los semianchos del eje: la capa de irregularidad los moverá). La banda tiene una cuneta en coseno de 1,5 m × 0,25 m (40 tramos: las caras vecinas a menos de 5°, aristas inactivas en Jolt) y una tira recta de la cabeza de la cuneta a su final F:
  - hasta el eje medio con la otra parte del tramo más cercana, si está a ≤ 10 m del borde, de cabeza a cabeza (talud si ≤ 1:1,5, muro hasta 80° si no);
  - una explanada en el plano del arcén hasta 5 m del borde, sin otra parte a menos de 15 m;
  - una rampa entre las dos, por la longitud del final en planta: L con la curvatura de la altura del final ≤ 0,25 m⁻¹ (≥ √(24·Δh); la mayor, 19,6 m en `lazadas`), llevando el final enfrentado del borde de su tramo; dos lados enfrentados lo son en el mismo pie, y dos tramos enfrentados a menos de sus dos L se unen. La búsqueda del eje medio llega a 15 m del borde.
  - un lado cuyo eje medio es con un extremo del tramo (no hay banda de enfrente) es libre.

  En el interior de un arco cuyo eje medio es su centro, todas sus secciones acaban en un solo vértice (abanico). Si la banda no cabe, se resuelve una segunda vez soldando los finales de secciones seguidas que caen en el mismo punto, que comparten vértice como en un abanico sin mirar de qué arco son: es el caso del centro de un arco a más de `kStageBandMeet` del borde con los brazos cerrados, y el de un arco partido en dos primitivas. Un tramo cuya banda cabe al primer intento no pasa por el segundo, y si el segundo tampoco cabe el error es el del primero (lote 12, `validador-geometria`, arreglo 3). K = 87 vértices por sección (`vertices_per_section()`). Cada triángulo lleva su sección y su aspecto (calzada, arcén, cuneta, talud, muro; el muro es de tierra en la física y de roca en el dibujo). Las secciones, como en el lote 4, más las que pide la cuerda del final de la banda (1 cm en planta, 2 mm en alzado; en un muro, planta × pendiente ≤ 2 mm). Con la irregularidad, las cotas analíticas de sus ondas entran en la cuerda de cada tramo entre marcas. La onda corta del borde exterior del arcén tiene su propia cuerda en planta, 5 cm (`kStageChordEdge`: separa el arcén de la cuneta, fuera de la calzada; es el error de borde que admite el dibujo). Las demás líneas siguen con 1 cm, y el alzado con 2 mm. Con 40 tramos, el ángulo entre caras vecinas de la cuneta queda por debajo del umbral de 5° de Jolt para las aristas activas: la rueda toma la normal de la cara, no la de la arista. Quedan 70 aristas de hasta 5,97° en el abanico de las R 6.
- **Validación** (`StageTrack::build`, que guarda la banda para `StageGround::build`): «s = …: no cabe el talud entre pasadas» si la cuneta y un talud de 5 cm no caben antes del eje medio o del centro de curvatura, si el muro pasaría de 80° o si algún triángulo de la banda queda invertido o sin área. Dos núcleos necesitan ≥ 3,1 m.
- **Rejilla:** baldosas de `HeightFieldShape` de 64 × 64 muestras cada 0,75 m que comparten el borde, solo donde pasa la franja (colisión a menos de 60,5 m del eje).
  - Bajo la banda queda 10 cm por debajo de la menor altura de la banda en ±1,1 m, menos su variación a lo largo de s.
  - Junto a un final libre (explanada, rampa o recortada), en ±1,06 m, a S − 5 mm − e(s), con S la última tira prolongada y e(s) la cota de interpolación en el final de ese lado (½·R²·máx(0, λ_max) de la hessiana de S y, en las juntas, solo el quiebro que sube); en las rampas, más la cota de la curvatura de su final, extendida 1,5 + 1,5 m a lo largo del final en planta; de ahí empalma en 4 m hasta el terreno natural.
  - El terreno natural es la media de las alturas de los finales de la banda con peso (1 − paso suave)/d⁸, como en el formato 1.
  - La rejilla nunca asoma sobre la malla fuera de los casos aviso (margen mínimo 4,2 mm en `lazadas`).
- **Avisos aceptados:**
  - la explanada sigue el plano del arcén hasta 9 m del eje: un cambio de ritmo del peralte de más de 13,2/t_F %/m en una junta (≈ 1,5 %/m) deja un escalón de más de 40 mm (límite del validador del generador, fase 4);
  - entre pasadas lejanas (más de 15 m), el terreno natural deja paredes en la rejilla (3,68 en `lazadas`, a 40 m del eje en s 463);
  - la costura banda–rejilla ≤ 40 mm y la rejilla nunca sobre la malla (barrido de toda la costura y puntos al azar), salvo en dos casos aviso:
    - (a) el hueco entre dos rampas enfrentadas con algún final a más de 1 m de su plano del arcén. En `lazadas`, 154 lados marcados; no pasan 23: hasta 523 mm de escalón (s 633–635, 747 y 946), y la rejilla al ras de la malla en s 841,6–842,6;
    - (b) junto a un extremo del tramo. En `hairpin_flat`, 2 lados de hasta 68 mm (s 457,7).

    En los 30 km es diagnóstico: fuera de los avisos, 697 escalones de más de 40 mm, casi todos de la explanada en espirales cortas (677, hasta 161 mm);
  - por fuera de las curvas, la rejilla junto al final mezcla finales a otra altura (≤ 1,5 mm);
  - el muro dice «tierra» al rozarlo (vibración, sonido y telemetría).
- **Cifras (i3-8100, Release):** `lazadas.stage` (1150 m), 1199 secciones, 205 902 triángulos, carga de 0,58 s (`StageTrack::build` 0,31 s) y 3,8 MB; muro más empinado, 77,9°. 30 km sintéticos, 11,7 s y 71 MB. Paso: ×0,90 la carretera de la 2.6b en la media y ×1,38 en el p99 en `lazadas` (0,044 / 0,092 ms); 0,066 / 0,210 ms en el de 30 km. Cuantización de la malla con un solo origen: 0,35 mm en `lazadas` y 10,9 mm en 30 km (los trozos con origen propio son de la fase 4). `lazadas_irregular.stage` (el mismo esqueleto con la irregularidad, apagada entre los brazos de las lazadas): 1565 secciones, 268 858 triángulos, carga de 0,69 s y 4,8 MB; muro más empinado, 77,9°. Paso de 0,047 ms de media y 0,096 ms de p99, frente a 0,045 / 0,099 ms en `lazadas`. Validación: \|d''\| = 0,0043, \|z''\| = 0,0026 m⁻¹ y \|β'\| = 0,12 %/m medidos. `sierra.stage` (3836 m, el tramo de montaña del lote 8, con la capa también en sus lazadas, que no se apilan): 4687 secciones, 805 992 triángulos, 325 baldosas, carga del mundo de 1,43 s (`StageTrack::build` 0,19 s, `StageGround::build` 0,32 s) y 14,6 MB de Jolt; sin la capa, 2559 secciones y 0,85 s. Costura: 9364 lados, 10 en casos aviso (b), escalón máximo 28,9 mm fuera de ellos. Validación: \|d''\| = 0,0050, \|z''\| = 0,0031 m⁻¹ (en el ×1,5 del asfalto) y \|β'\| = 0,19 %/m.

**Dibujo del tramo (lote 5, `platform/stage_draw`; bordes en el lote 7).** `StageDraw` dibuja el tramo con la `StageGround` que calcula con la misma función que la física y comprueba su hash. El terreno (una malla por baldosa) y el núcleo (una malla por tramo de ~64 m de `s`) se dibujan a cualquier distancia, también junto al ojo: el color es el del triángulo (superficie y aspecto: muro, roca; cuneta y talud, tierra x 0,82; el resto, el de su superficie) y los bordes entre superficies están donde están en la geometría, sin costura. El núcleo gana al terreno con desplazamiento de polígonos (el terreno queda 5 mm bajo su borde). Hasta el lote 6 cerca del ojo (30 m) se dibujaba la rejilla en anillo de `ZoneDraw` con un color por celda de 0,25 m y salían dientes en los bordes; `StageDraw` ya no la usa (la zona de pruebas sí). El microrrelieve h de la rueda (rms 2–8 mm) ya no se dibuja en el tramo; las líneas de salida, parciales y meta siguen con h. Solo se dibuja la franja de ±60 m del terreno; trozos a menos de 600 m del ojo. La colisión de las baldosas es por triángulo (tres esquinas con colisión), no por celda con cuatro. El trozo de cada triángulo sale de su `section` y el aspecto (`StageTriangle::look`) decide el color (`platform/stage_look.h`). Desde el lote 9, las mallas subidas no guardan copia en RAM de sus vértices, colores ni coordenadas (`upload_without_cpu_copy`): quien necesite la geometría parte de `StageGround`. Solo quedan los índices de las mallas indexadas, porque `DrawMesh` de raylib mira ese puntero para dibujar con índices.

**El tramo en el juego y en el copiloto (lote 5, `platform/stage_mode`, `stage_scene`, `stage_hud`, `stage_overview`).** K recorre zona → tramo → recinto. El modo tramo construye un mundo solo con `stage_text` y el coche parado en `stage_spawn(track, -5)`; `StageScene` dibuja con `StageDraw` (un solo dibujo para el juego y para el copiloto). El reloj del tramo cuenta pasos de la simulación entre 240 y se trunca a la centésima. El copiloto construye el mundo con `build_copilot_world`, compara `stage_ground_hash` y dibuja el recibido.

**Sentido contrario:** el mundo es el mismo y no se recarga. Los datos que dependen del sentido ya se calcularon al validar; la pasada 2 empieza al instante.

### 6.7 Velocidad de referencia (lote 8)

`sim/reference_speed.h`: un perfil `v_ref(s)` por tramo en grava seca de referencia, sacado del esqueleto (`StageAxis`, sin la irregularidad: la irregularidad no cambia las notas). Puro y determinista (por `rmath`), se calcula una vez al cargar y se guarda en una rejilla de 1 m (`kReferenceStep`) de −20 m a L + 250 m (las prolongaciones de `StageTrack`). No entra en el paso ni en `SimWorld`. Lo usan los límites de la irregularidad, el copiloto bot (la nota) y, en la fase 4, el piloto IA (al 90 %, §6.4).

- **Coche de referencia** (`ReferenceCar`, constantes): μ = 0,72 (`[tire.gravel] mu_peak` de `mid_awd_turbo.car`, a F_z0), tope 58,37 m/s (210 km/h), aceleración 4·(1 − v/v_tope) m/s² (1,5 a 130 km/h), frenada 7 m/s², suelo 1 m/s, salida parada en s = −5. No se lee de `data/cars/`: v_ref, y con ella el suelo de un tramo con irregularidad, no depende del coche elegido ni de sus ajustes.
- **Límite local** v_lim(s), uno solo para el giro y la cresta: v_lim² = g·f/(\|κ\| + κ_v·f), f = (μ + tan θ)/(1 − μ·tan θ), tan θ = −bank·signo(κ) (a favor de la curva > 0), κ_v = max(0, −y''). Con κ_v = 0 es la fórmula lateral; con κ = 0, v² = g/κ_v (no despegar). Guardas: 1 − μ·tan θ ≤ 0, sin término lateral; μ + tan θ ≤ 0, el suelo. Acotado a [1 m/s, v_tope]; en las prolongaciones, v_tope. No depende del sentido: es el que deben usar los límites que valen en las dos pasadas.
- **Pasadas:** hacia delante desde la salida parada y hacia atrás desde 0 en L + 250; lo longitudinal se multiplica por √(1 − u²), con u = v²·(\|κ\| + κ_v·f)/(g·f), evaluado en la muestra de la que parte cada paso. En un arco a tope u = 1: ni se acelera ni se frena. v_ref = el menor de las dos. Cada muestra lleva su límite activo (salida, aceleración, frenada, lateral o cresta). No cuenta la pendiente (g·sen: ±0,78 m/s² al 8 %).
- **Saltos:** el tope de cresta vale siempre. La lista de saltos son los tramos donde el perfil sin el término de cresta despegaría (v²·κ_v > g); el formato no marca saltos.
- **Cambio de dirección:** `corner_speed(s0, s1)` da el mínimo de v_lim (en la rejilla y en los `breaks()` del eje) y el mínimo de v_ref. La nota sale del primero con `reference_grade(v, ángulo)`: 6 desde 130 km/h, 5 desde 105, 4 desde 85, 3 desde 65, 2 desde 45, si no 1; H con \|ángulo\| ≥ 135° y menos de 45 km/h (`01` §5.1). Su enum tiene los valores de `game::NoteGrade`.
- **Tiempo de referencia:** ∫ ds/v_ref de 0 a L. En `lazadas`, 58,46 s.
- **Coste:** `lazadas` 0,34 ms y 24 KiB; un tramo de 30 km, 8,3 ms y 0,5 MiB.

**Para el depurador (F3), más adelante (plataforma):** en la s del coche, v_ref, v_lim y el límite activo, y su velocidad frente a v_ref; la nota de referencia del próximo cambio de dirección con sus dos mínimas; los saltos que vienen, con su s.

## 7. Red

- **Host autoritativo:** el PC de quien conduce simula el coche y envía el estado. El copiloto interpola por número de paso con un búfer de 60–150 ms ajustado a la variación de latencia.
- Posición en enteros de 32 bits en milímetros respecto al origen del tramo; rotación en cuaternión comprimido. Paquete de estado < 100 bytes.

| Mensaje | Sentido | Canal | Frecuencia |
| --- | --- | --- | --- |
| Estado del coche (paso, posición, rotación, velocidad, suspensiones, superficies, marcha, RPM, dirección aplicada, presión del turbo, contador de recolocaciones) | Host → otro | No fiable | 30 Hz |
| Orden de nota (14 B: tipo, generación, clase, ancla `s` en mm, grado, lado, marca, clase de distancia, metros, forma de la distancia). Clases: curva, peligro solo, modificador, distancia, borrar la última, vaciar todas | Copiloto → host | Fiable | Evento |
| Estado de las notas (25 + 4·n B: generación, revisión, resultado de la última orden, la última nota, anclas de todas las notas en mm) | Host → copiloto | Fiable | Cuando cambia la cola |
| Pedir acción / confirmar acción (paso de inicio y fin) | Ambos | Fiable | Evento |
| Cambio de host | Ambos | Fiable | Evento |
| Control de sesión (semilla, parámetros, versión, hash, ajustes, listo) | Ambos | Fiable | Evento |
| Estado de la luna [post-1.0] | Host → otro | No fiable | 10 Hz |
| Voz [post-1.0] | Ambos | No fiable | 50 paquetes/s |

**Ancho de banda (lote 10, `red-casas`).** Medido por 127.0.0.1 con 30 Hz y 21 órdenes de notas en 10 s: host → copiloto 3,3 KB/s y copiloto → host 0,2 KB/s con IPv4/UDP (los contadores de ENet más 28 B por datagrama).

**Mismo tramo en los dos PCs:** los dos generan desde la semilla; el host envía además la descripción del tramo (pocos KB) y se comparan hashes al conectar. Si no coinciden, se avisa y se juega con la del host.

**Vibración del copiloto:** se reconstruye en local desde la superficie y las suspensiones recibidas.

**Sincronía.** Todo lo que se mueve en la pantalla del copiloto llega en el estado del host: el copiloto nunca simula. En la 1.0 son dinámicos el coche y los objetos que se rompen de la fase 6 (vallas, postes, conos). Se crean al construir el mundo, ya en su sitio: un poste quieto que al romperse pasa a cuerpo dinámico, sin añadir nada durante la pasada. Cada uno viaja con su propio estado desde el host, con su mensaje en el protocolo. Protocolo 2 (lote 5): el mensaje del mundo lleva `u64 stage_ground_hash` tras `zone_hash`; un copiloto del protocolo 1 se rechaza con «protocolo 1, este juego usa el 2». Protocolo 3 (lote 6): el estado del coche son 57 B: detrás del contador de recolocaciones lleva `s` (i32, mm, redondeado), `t` (i16, cm, redondeado y acotado a ±32 767) y un u8 de indicadores (bit 0 = en carretera; los demás, reservados a 0, y `decode` los rechaza: usarlos exige subir el protocolo). Salen de `SimWorld::stage_run()` del host, nunca de una proyección del copiloto: las notas se anclan a esta `s`. Sin tramo valen 0. Un copiloto del protocolo 2 se rechaza con «protocolo 2, este juego usa el 3». Protocolo 4 (lote 7): dos mensajes de notas por el canal fiable (`net/notes_wire.h`, tipos 5 y 6). El copiloto manda órdenes (14 B, con la generación del mundo que tiene: el host descarta y cuenta las de otro mundo y las de un copiloto que no es el aceptado) y el host le devuelve el estado de las notas cuando cambia la cola: qué anclas tienen nota, la última y cuántas hay por delante (`notes_ahead`). El copiloto no lleva su propia cuenta. Las anclas viajan en mm (i32): quien compare un ancla con otra `s` usa al menos `kNoteAnchorStepM` = 1 mm. La cola (`game::NoteQueue`, 256 notas) no vive en `net::Host`: la aplica quien consume `take_note_order`, que es quien conoce el paso y la `s` del coche para el registro. Un copiloto del protocolo 3 se rechaza con «protocolo 3, este juego usa el 4». El estado del coche (57 B) no cambia. Con 256 notas el estado de notas son 1049 B, y solo sale cuando cambia la cola. A 30 Hz son 1,7 KB/s de carga útil (~2,9 KB/s con las cabeceras IPv4/UDP y ENet), dentro de los < 5 KB/s de `03`. Protocolo 6 (lote 10): órdenes de notas 7 (corregir: ancla en mm, grado, lado) y 8 (borrar esta: ancla en mm), de 14 B; resultado 3 «ya pasada»; el estado de las notas lleva, por nota, ancla (i32 mm), grado y lado (un byte), marcas (u16) y distancia (u8): 26 + 8·n B, 2074 B con 256 notas. Con `lazadas` el mensaje del mundo son 13 474 B (el coche, 10 511). Las cajas sueltas del recinto de la fase 1 son de depuración y no se sincronizan, así que en el copiloto se quedan donde se construyeron. Los objetos con física de la fase 8 (inventario, personajes a pie) llegan con su propio estado, con la autoridad por entidad de `04`. Una entidad dinámica nueva que el copiloto vea lleva su mensaje en el protocolo.

**Tablet (lote 8).** `net/tablet_wire`: dos mensajes más del protocolo 5, por el canal fiable. Tipo 7, copiloto → host, 2 B (tipo y generación): «guardar o sacar la tablet», un conmutador, no un evento de acción. El host decide la acción y el paso con `game::tablet_toggle` (cancela si hay una acción de la tablet activa; si no, saca o guarda según donde esté) y `ActionDriver::submit`, y lo que se graba en el `.rrec` es el `ActionEvent` resultante. Tipo 8, host → copiloto, 20 B: tablet guardada o fuera, acción activa con su fase y sus pasos de inicio y fin (el mismo origen que `CarState::step`), y el contador de órdenes aplicadas con el tipo y el resultado de la última; se manda al cambiar. Una orden de otro mundo, de un par que no es el copiloto aceptado, mal formada o con el buzón lleno (8) se descarta y se cuenta en `LinkStats::tablet_orders_dropped`.

**La tablet en el host (lote 8, `conexiones-tablet`).** `platform/tablet_host` (en `rally_loop`, sin raylib): por cada `take_tablet_order()` aplica `game::tablet_toggle` sobre el estado de la máquina después de aplicar la orden anterior y, si es válida, `ActionDriver::submit(recorder, Copilot, …)`; anota el resultado en `TabletState::record` (una orden que no puede pedirse, como `Request` con `UnknownAction`), observa la máquina y publica el estado. Se llama desde `DemoWorld::update_network`, después de `notes_.pump`; el `TabletState` es un miembro de `DemoWorld` que no se reinicia con el mundo. En la ventana del copiloto, con la tablet guardada o en movimiento no hay mapa, perfil, cinta ni diales: solo el anillo de la acción, con el paso estimado del host acotado a 24 pasos por delante del último estado.

**Implementación (`src/net`, lote 3):** `rally_net` (ENet, sin raylib ni SDL). Host en 127.0.0.1:29470, un solo copiloto; mundo por el canal fiable y estado del coche de 57 B (50 B hasta el protocolo 2) a 30 Hz por el no fiable sin secuencia. `StateBuffer::sample` interpola `s` y `t` por paso y, al extrapolar, las sigue con la pendiente de la pareja anterior del mismo recolocado (a 8 pasos o más; sin ella, quietas); el contador de recolocaciones sube también con un atajo del tramo. El recolocado viaja como contador (u8, módulo 256) en todos los estados: el copiloto no mezcla nunca dos estados con contadores distintos, así que perder un paquete no deja ver el coche cruzando el mapa. `StateBuffer::sample` da además la dirección (interpolada) y marcha, rpm, turbo, superficies y compresión del estado más cercano. El copiloto interpola por número de paso con un retardo de 60 a 150 ms (100 ms si el host es local y no hay red simulada; `net/buffer_policy`: 4σ + 33,3 ms, con σ la desviación típica de la llegada de los estados en 5 s, y un limitador de 5 ms por segundo en todo cambio; un valor fijo del jugador lo sustituye) (paso estimado = mínimo de llegada·240 − paso en 2 s, con salvaguarda de 0,5 s tras una pausa del host), extrapola 100 ms y después se queda quieto. Red simulada (`LinkSimulator`, PCG32) para probar sin red mala. Lote 10 (`red-casas`): `Host::start(puerto, error, abierto)` escucha en 127.0.0.1 o, con `abierto`, en todas las interfaces; `Copilot::connect` acepta una IPv4, `localhost` o un nombre (resuelto una sola vez) y se ata a 127.0.0.1 solo si el host es de bucle local (`net/address`: 127.0.0.0/8; cualquier otra dirección, también una del propio PC, es remota). `Host::copilot_local()` lo dice. MTU de ENet de 1200 B (Tailscale lleva 1280). `StateBuffer::quality` mide sobre el mismo anillo (256 estados) la σ, el retraso medio sobre el paquete más rápido (no es latencia: sin reloj compartido no se mide la de ida) y la pérdida de los últimos 5 s. El RTT y su variación son los de ENet tal cual (la variación es una desviación media suavizada, no σ). Protocolo sin cambios (6).

**Host y copiloto en la plataforma (lote 3):** la plataforma aloja el host en `DemoWorld` (publica el mundo en `reset()`, y `service()` y `after_steps` tras los pasos de cada fotograma) y `rally.exe --copiloto [IP[:puerto]]` abre la segunda instancia (640 × 360, siempre encima): construye el mundo con el mismo código, sin `step`, y dibuja la pose de `StateBuffer::sample`. No escribe `ajustes.txt`. **Cámara del asiento (lote 3):** la ventana arranca en el asiento derecho: el ojo del conductor del `.car` reflejado en el eje lateral (+0,37 m), sin asiento del jugador ni movimiento de cabeza, con el interior del conductor (volante con la dirección recibida, pantalla con marcha, rpm y presión recibidas). La cabeza se gira con el stick derecho o con el ratón (`platform/head_look`, lote 4): ±90° de guiñada, +15° y −25° de cabeceo, seguimiento de primer orden de τ = 0,05 s, sin cambiar el campo de visión; el ojo gira alrededor de un pivote 0,10 m detrás de él. El salpicadero queda a unos 50° a la izquierda. Con el foco, y el stick derecho también sin él cuando el conductor está en el mismo PC (dos papeles). Tab: asiento, persecución, toda la zona.

### 7.1 Cambio de host

No necesita física idéntica entre PCs: tras el cambio, el PC nuevo es la autoridad. Es un relevo, no una simulación en paralelo: en cada momento solo un PC simula el coche y nadie compara resultados. La física idéntica entre PCs solo hace falta para verificar clasificatorias (fase 9).

1. Coche parado (entre pasadas en la 1.0; a mitad de tramo [post-1.0], con los dos jugadores fuera).
2. El host congela la simulación en el paso `N` y envía por canal fiable el `SaveState` de Jolt y el estado del juego (daños, notas, puntuación, acciones, inventario) y el estado de la simulación que Jolt no guarda (botones del paso anterior, dirección y acelerador aplicados).
3. El otro PC restaura (su mundo es el mismo porque nada se añade ni se quita) y responde que está listo.
4. Se intercambian los papeles y la simulación sigue desde el paso `N + 1`. El registro de entradas marca el cambio.

## 8. Render (objetivo: GTX 1060)

- Render relativo a la cámara.
- Sombras del sol en 3 cascadas con textura de profundidad propia (raylib no trae cascadas).
- **Arte poligonal (`docs/agentes/direccion-artistica.md`):** color por vértice desde la paleta de la región, con variación por cara, altura, pendiente y humedad. El suelo lleva ruido procedural en el shader para que se note la velocidad y se distinga cada superficie (triplanar completo solo cerca de la cámara); la roca, los muros y la vegetación pueden llevar variación procedural. Texturas dibujadas solo en piezas pequeñas (señales, marcas viales, instrumentos).
- **La malla de dibujo no es la de física:** coinciden cerca del coche; a partir de unos 60–80 m, el dibujo se simplifica por su cuenta (en `sierra`, el 93 % de los triángulos del núcleo son de la cuneta, que solo necesita la rueda).
- **Dónde va el margen de la GTX 1060:** iluminación y sombras, densidad de vegetación y distancia de dibujado, partículas de polvo y grava, bruma de profundidad y el interior del coche. No en texturas fotográficas.
- **Origen de los modelos:** interior del coche en Blender; exterior a partir de assets CC0 (Kenney, Quaternius) adaptados; árboles, rocas, postes y vallas generados por código con variación por semilla; objetos sueltos con herramientas de IA de imagen a 3D, limpiados y reducidos en Blender.
- Vegetación por instancias, con ocluyentes declarados y con VBO de transformaciones persistente (`DrawMeshInstanced` de raylib reserva memoria y crea un VBO en cada llamada: descartado).
- Interior del coche modelado en Blender, con siluetas y detalles cuidados desde el asiento: es lo que más se ve en primera persona. Antes de modelarlo se cierra el encuadre (asiento e inclinación de la vista, con los 55° de siempre). Hasta entonces (fase 2, tarea 2.7), un interior provisional con primitivas en código (`platform/cockpit`): techo, salpicadero, montantes, puertas, volante que gira con la dirección aplicada (× `steering_ratio`) y pantalla con marcha, rpm y presión, con las medidas de `[cockpit]` del archivo del coche relativas al ojo nominal (el asiento y la cabeza solo mueven la cámara). Un lote de rlgl: añade 1 draw call. El ojo final (asiento, cuello y F9) se recorta al volumen seguro de la cabina (`platform/cabin_volume`): puerta, techo inclinado, final del techo y parabrisas de `[cockpit]`, 8 cm hacia dentro. Dentro no cambia y es continuo.
- Niebla y lluvia como clima [post-1.0] (la bruma de profundidad es de la 1.0); de noche solo los faros proyectan sombra [post-1.0].
- Desenfoque ligero en los bordes, sin cambiar el campo de visión.
- Contador en pantalla desde el primer día: ms por fotograma, draw calls y memoria.

## 9. Audio y voz

- **1.0:** motor con capas en bucle según RPM y carga (sonidos grabados permitidos), rodadura por superficie, sonido de cada nota por su lado, mezcla por canales.
- **Provisional (fase 2, tarea 2.7):** sonido sintético (`platform/car_synth`) en el hilo de audio de raylib (miniaudio): un `AudioStream` mono a 48 kHz con callback, que raylib 6.0 llama desde el callback del dispositivo (latencia = periodo del dispositivo, 10 ms). El bucle publica una instantánea por fotograma con un triple búfer de índice atómico (`platform/audio_snapshot`); el callback no reserva ni espera, y los parámetros se suavizan por muestra (15 ms). Capas: motor (órdenes de 0,5 del cigüeñal según `cylinders`; carga = 0,3·acelerador efectivo + 0,7·par / par pleno, así que la presión se oye en el motor; rebote del limitador), soplido de la válvula (sin silbido del turbo hasta la fase 6: el sintético «no está muy conseguido»), rodadura y deslizamiento por superficie, piedras en grava, viento y sucesos (cambio e impacto). A ciegas, rodadura y deslizamiento con un perfil neutro y sin piedras. Volumen con F4 (ganancia atómica, sin llamar a raylib).
- **Voz integrada [post-1.0]:** Opus mono a unos 24 kbit/s (unos 3 KB/s por sentido) en paquetes de 20 ms por un canal no fiable de ENet con búfer de reproducción; captura con miniaudio; supresión de ruido ligera; auriculares recomendados para no necesitar cancelación de eco. El juego baja el motor mientras alguien habla y aplica un filtro de intercomunicador de casco.

## 10. Herramientas y tests

- **Tests sin pantalla** (CTest) desde la fase 1: reproducibilidad (mismas entradas, mismo tiempo), seguimiento de `s`, generador y validador, cambio de host, puntuación.
- **Visor de semillas:** el tramo entero con el render de la tablet, perfil de altura, métricas del validador y la comprobación por render de la ceguera.
- **Analizador** en Python en `tools/analyzer`.
- **Copiloto bot de desarrollo** desde la fase 3: coloca notas correctas a partir de la velocidad de referencia, para probar sin depender de otra persona. El bot (`game/copilot_bot`, lote 8) es un objeto puro: construye el plan de notas al cargar (grado de la velocidad límite local de cada curva, lado, «se cierra/abre» por el cociente de giros de las dos mitades, «cresta» por visibilidad o por el límite del perfil, «salto» de `jumps()`, distancia de 10 en 10) y `update(step, s, v, out)` da como mucho una orden por llamada, una cada 0,4 s, a 5 s del ancla y nunca a menos de 60 m. El host lo llama en cada paso de la simulación (`DemoWorld::step`, justo tras `SimWorld::step`) con el paso, la `s` y la velocidad de ese paso, nunca con los del fotograma: así las filas del bot del registro salen iguales dos veces. Corre siempre en el modo tramo y solo su salida se condiciona (tecla encendida y sin copiloto conectado), para que al encenderlo a media pasada no cante lo que ya pasó. Sus órdenes pasan por un buzón de tamaño fijo y entran en la `NoteQueue` por el mismo camino que las del copiloto; el registro de la pasada es uno solo (`pasada-notas.csv`); cada fila lleva en `origin` si la orden fue de una persona (`copiloto`) o del bot (`bot`). El vaciado del bot (al encenderlo, al llegar o al irse un copiloto) lleva origen `bot` y el paso del fotograma; en `pump` el buzón del bot se aplica antes que las órdenes de la persona, para que el paso del registro no decrezca al alternar orígenes. No canta piedras, baches, se estrecha, contraperalte, no cortes, cuidado ni «larga».
- **Grabación de entradas** desde la fase 2 (`.rrec`, biblioteca `rally_io` en `src/io`, sin raylib ni SDL): cabecera con versión de formato, versión de la simulación (`kSimVersion`), commit (con «-dirty» si había cambios sin commit, calculado en cada build), el archivo del coche y los ajustes completos (no solo su hash: así una grabación antigua se puede repetir después de ajustar el coche) y la descripción del mundo; un `SimInput` por paso, comprimido por repetición (RLE, tramos de `u32` repeticiones + `SimInput`, 12 B, sin dependencias); al final, el número de pasos, el tiempo del recorrido, el hash del estado final (FNV-1a del SaveState más `ControlState`) y si está completa. Todo en little-endian, campo a campo. La partida graba desde que construye el mundo hasta que lo reinicia o sale, en `grabaciones/AAAAMMDD-HHMMSS.rrec` junto al exe. Si salta un `RALLY_CHECK`, el manejador guarda antes de mostrar el error lo grabado hasta el último paso terminado, marcado como incompleto (sin hash). Sirve para "mismo tiempo dos veces" y como test de regresión del manejo. **Formato 7** (lote 1, tareas 2.8 y 2.9): cabecera con el texto de `data/game/actions.txt` tras el hash de la zona (u32 longitud + bytes; vacío = sin acciones); descripción del mundo con u8 ABS, u8 control de tracción y u8 suspensión tras la calzada (en los formatos 1–6: sin ABS, sin control, suspensión media); cuerpo con los tramos y, detrás, u32 número de eventos de acción y por evento u64 paso, u8 jugador, u8 tipo (0 petición, 1 cancelación) y u8 acción (índice en el texto de la cabecera); pie con u64 hash de la línea de tiempo (`ActionMachine::timeline_hash`) antes de `REND` (56 bytes). Se leen los formatos 1–6. La repetición construye la máquina con la tabla de la cabecera y `MachineSetup{}` con el coche tal como sale del `build()`, aplica los eventos de cada paso antes de simularlo y avanza la máquina después; «hash OK» pide que coincidan el hash del estado y el de las acciones (sin acciones, solo el del estado). `rally_io` enlaza `rally_game` (la repetición de las acciones). **Formato 8** (lote 5): la descripción del mundo lleva al final u32 longitud + bytes del texto del tramo (0 = sin tramo; el suelo es el de diseño y con microrrelieve, que no se graban), la cabecera u64 `stage_ground_hash` tras el texto de las acciones y el pie el resultado de la pasada (i64 pasos de la salida a la meta, −1 sin meta; u32 recolocaciones; u32 atajos) antes de `REND` (72 bytes); una grabación se repite sin el archivo `.stage`. Se leen los formatos 1–7 sin tramo. Si el hash del suelo no es el del mundo repetido, la repetición avisa («el tramo ha cambiado») y no compara el hash final.
- **`rally_replay`** (`tools/replay`): programa de consola que solo enlaza la simulación y `rally_io`. `info` (cabecera y pie), `run` (repite y dice «hash OK» o el primer problema; con otra `kSimVersion` o incompleta, repite sin comparar el hash y avisa), `run --bench N` (ms por paso: media, p99 y máximo) y `rewrite` (pie con la versión actual, solo para grabaciones sintéticas de tests); desde la 2.3, también la telemetría. En git se guardan las grabaciones (KB) y la telemetría se regenera. Con `run <archivo> --car <coche.car>` se puede repetir la misma secuencia con el coche indicado. La sustitución se hace en memoria y vale también para la telemetría y la medida de coste. Se muestra el hash calculado con un aviso de que la comparación con el original no procede.
- **Telemetría** desde la fase 2: CSV por paso escrito por `rally_replay` (cargas, deslizamientos, fuerzas y giro por rueda, β, velocidad de guiñada, RPM, presión del turbo, marcha, entradas y valores aplicados), gráficas en pantalla durante la partida y scripts de Python en `tools/telemetry` (curvas, comparación de dos grabaciones y la prueba de derrape).
- **Máquina de acciones** desde la tarea 2.9 (`src/game/actions.*`, biblioteca `rally_game`, enlaza `rally_sim` y nunca raylib ni SDL): máquina de acciones de `01` §8. Estado del juego fuera del SaveState de Jolt y de `SimWorld::state_hash`; su propio `save()` / `restore()` y `timeline_hash()` (FNV-1a de los eventos aplicados y de los cambios de fase, con su paso). El tiempo de la máquina es el paso que se va a simular: los eventos de ese paso se aplican antes de `SimWorld::step` y `advance(CarState)` va después. Las acciones se cargan de `data/game/actions.txt` (milisegundos, pasados a pasos al cargar).
- **Tests por carril** (desde la tarea P1a): `tests/sim`, `tests/platform`, `tests/io` y `tests/tools`, cada carpeta con su `CMakeLists.txt` y un ejecutable doctest por carril (`rally_tests_sim`, `rally_tests_platform`, `rally_tests_io`); lo común (main de doctest y contador de `operator new`) en `tests/common`, y los mundos de prueba del coche en `tests/sim/common`. Un test que mezcla carriles va con el de lo que mide.
- **Demo por partes** (desde la tarea P1a): `DriveDemo` es un compositor fino que llama a cada fase (teclas, paso, fotograma, dibujo 3D y 2D, final) de sus partes (`demo_world`, `demo_zone_modes`, `demo_measure`, `demo_driver_feel`, `demo_camera`, `demo_screen`) en un orden fijo; lo compartido va en `DemoContext` y una parte no llama a otra. Una función nueva de la demo es una parte nueva: sus archivos, su tabla de teclas y una línea en el compositor y en `key_tables.cpp`. `rally.exe --golden` saca un fotograma de una grabación para comprobar byte a byte que una reestructuración no cambia el dibujo (`tools/ci/golden.ps1`).
- **Comprobación de una copia** (`tools/ci/comprobar.ps1`): formato, configurar, compilar y ctest con como mucho dos compilaciones a la vez en el PC; las fuentes de las dependencias se descargan una vez para todas las copias (`tools/ci/deps.ps1`, `RALLY_DEPS_SRC`). Detalle en `07` §4.
- **Test de huella con un coche congelado** (`tests/data/cars/reference.car`), nunca con los de `data/cars/`: ajustar el coche no mueve la huella. La huella solo cambia cuando cambia el código de la simulación.

## 11. Estructura del repositorio (propuesta)

```
rally-coop/
├── CLAUDE.md
├── .claude/rules/simulacion.md
├── CMakeLists.txt  CMakePresets.json
├── docs/            diseño, arquitectura, requisitos, plan, decisiones, progreso
├── external/        raylib, jolt, enet (submódulos o FetchContent)
├── src/
│   ├── platform/    bucle, render, audio, entrada
│   ├── sim/         coche, tramo, seguimiento, rmath
│   ├── gen/         generador y validador
│   ├── game/        sesión, copiloto, conductor, acciones, puntuación
│   └── net/         red y cambio de host
├── tests/          sim, platform, io, tools (un carril cada una), common
├── tools/           analizador (Python), visor de semillas; ci/ (comprobar, deps, golden)
└── data/            perfiles de ritmo, duraciones de acciones, tramos a mano
```
