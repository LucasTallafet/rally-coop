# Rally Coop — Bitácora de desarrollo

Del 1 al 2 de octubre de 2026: del arranque del proyecto al cierre de la fase 1.

Recoge lo que no cabe en los demás documentos: cómo se llegó a cada decisión, qué problemas aparecieron y cómo se resolvieron, qué problemas se esperan en las fases siguientes y qué ideas quedan para el futuro. Las fuentes de verdad siguen siendo `01` a `05` y `progreso.md`. Esta bitácora explica el porqué y no los sustituye: si hay contradicción, manda `05-decisiones.md`.

---

## 1. Estado al cierre de la fase 1

| Dato | Valor |
| --- | --- |
| Fase actual | 1 · Base del motor: **terminada** el 2026-10-02; la siguiente es la 2 · Coche |
| Horas reales de la fase 1 | 6 h, frente a 60 previstas |
| Tests | 92, en Release y Debug, sin ventana ni mando |
| Huella de la simulación | `0xfb7852dd64be99e5` (igual en Debug y Release) |
| Reservas de Jolt en el test de 1000 pasos | 1864 (exactas) |
| Repositorio | `github.com/LucasTallafet/rally-coop` (privado), rama `master` |
| Equipo de pruebas | Windows 10, i3-8100 (4 núcleos, 3,6 GHz, AVX2), RX 580, Intel UHD 630 integrada, monitor de 1360×768 a 60 Hz |

Lo que funciona hoy: una caja de Jolt que se conduce como un coche simplificado, en primera persona, con teclado o mando, a 240 Hz de física, con interpolación, ritmo de fotogramas estable en pantalla completa sin bordes, render relativo a la cámara válido a 20 km del origen, vibración en los impactos, contador de rendimiento y una escena de medida con 20 000 árboles.

---

## 2. Cronología

| Fecha | Paso | Horas | Resultado |
| --- | --- | --- | --- |
| 01-10 | Fase 0 | 0 | **Omitida.** Sin DiRT Rally 2.0 y con la idea decidida, se pasa directamente al motor; sus mediciones se trasladan a la fase 3 |
| 01-10 | Tarea 1 · Base de compilación | 1,5 | CMake con presets, dependencias fijadas por SHA256, Jolt determinista en doble precisión, SSE4.2, reglas automáticas de compilación, rmath, PCG32, 14 tests |
| 01-10 | Tarea 2 · Bucle de paso fijo | 1 | Reloj de 240 Hz con acumulador entero, interpolación, sincronización vertical a la frecuencia del monitor, modo de 30 sin espera activa |
| 01-10 | Tarea 3 · Mundo de Jolt | 0,5 | `SimWorld` construido en lote y sellado, entrada cuantizada, huella, cero reservas propias por paso |
| 02-10 | Tarea 4 · Primera persona | 0,5 | Render relativo a la cámara (validado a 20 km), caja manejada como un coche simplificado |
| 02-10 | Tarea 4b · Ritmo de fotogramas (añadida) | 1 | Ajuste del dt al refresco del monitor; pantalla completa sin bordes; gráfica de fotogramas |
| 02-10 | Tarea 5 · Mando | 0,5 | Mandos por SDL3, suavizado por paso en la simulación, gatillos digitales, vibración por impacto |
| 02-10 | Tarea 6 · Contador y cierre | ~1 | Contador de CPU, GPU, draw calls y memoria; escena de bosque a 1080p; tabla de cierre de la fase |

Evolución de los tests: 14 → 28 → 39 → 42 → 63 → 82 → 92.

---

## 3. Decisiones tomadas en este periodo

### 3.1 Registradas en `05-decisiones.md`

| Decisión | Qué se decidió | Por qué |
| --- | --- | --- |
| **Fase 0 omitida** | Las pruebas del concepto pasan al corte vertical (fase 3), con un registro de notas y las dos orientaciones del mapa | La idea se va a desarrollar en cualquier caso; la fase 3 ya tenía el criterio de "si no es divertido, se corrige antes del generador". Riesgo asumido: ~60 h de motor antes de comprobar la idea, aunque es infraestructura que se reutiliza en cualquier caso |
| **SSE4.2 como máximo** | Jolt y nuestro código sin AVX, AVX2, LZCNT, TZCNT, F16C ni FMA | No excluir CPUs de los requisitos mínimos (Sandy/Ivy Bridge, AMD FX). LZCNT es el caso peligroso: en una CPU antigua se ejecuta como otra instrucción y da resultados erróneos sin avisar |
| **Fotogramas** | Sincronización vertical a la frecuencia del monitor (no limitar a 60) y modo de 30 sin espera activa | En 144/165 Hz, limitar a 60 no tiene divisor entero y da más tirones que no limitar. El requisito de 60 fps se mide en un monitor de 60 Hz |
| **Entrada** (provisional hasta la fase 2) | Zona muerta y curva en la plataforma; suavizado de dirección y acelerador digital en la simulación, por paso; botones por posición; mando activo = último usado | Si el suavizado fuera por fotograma, la dirección respondería distinto a 30 y a 60 fps, y no quedaría en las repeticiones |

### 3.2 Decisiones técnicas de implementación (en el código y en `CLAUDE.md`)

- **Generador de Visual Studio**, no Ninja: compila desde cualquier terminal, sin Developer PowerShell.
- **Runtime estático `/MT`**: un único `.exe` sin DLL, cómodo para pasárselo al compañero.
- **Dependencias por URL + SHA256** con FetchContent: inmutables, igual que un commit.
- **doctest** como framework de tests: una cabecera, rápido de compilar.
- **Biblioteca de simulación sin raylib**: `rally_sim` y `rally_loop` no pueden enlazar raylib ni SDL, y el configure falla si lo hacen. Los tests corren sin ventana.
- **Reglas convertidas en comprobaciones automáticas**, no en promesas:
  - `CheckBuildRules.cmake`: definiciones `JPH_*` solo desde Jolt; sin `/fp:fast`, `/fp:contract` ni `/arch:AVX*`; simulación sin raylib.
  - `fp_guard.h`: los mismos flags vigilados con `#error`.
  - `CheckSimRules.cmake`: nada de matemática fuera de `rmath`, `<random>`, `rand()`, `unordered_*`, ni reloj en sim y gen. Excepción por línea con `// rmath-allow: <motivo>`.
  - `VerifyJoltVersionID()` en un test y al arrancar.
  - **Test de huella** (FNV-1a del SaveState tras 60 s de entradas pseudoaleatorias): si cambia sin querer, falla; si el cambio es intencionado, se actualiza y se dice en el commit.
  - **Reservas de memoria**: 0 propias por paso, contando `operator new`; las de Jolt, con su total exacto.
  - **Test de muerte**: añadir un cuerpo después de `seal()` aborta, también en Release.
- **Mundo sellado**: `build()` en lote y en orden fijo, `seal()`, y después ningún cuerpo nuevo.
- **Entrada cuantizada**: `SimInput` de 6 bytes con enteros (`int16` en los ejes y bits para los botones). La grabación de entradas de la fase 2 será exacta byte a byte.
- **Caja controlada como coche simplificado**: solo gira en el eje vertical; acelerador y dirección relativos a la caja. Con controles en ejes del mundo, la primera persona desorientaba.
- **El exe pide la gráfica dedicada** (exportaciones `AmdPowerXpressRequestHighPerformance` y `NvOptimusEnablement`, que tienen que estar en el `.exe`).
- **Errores fatales en un cuadro de mensaje**: en Release no hay consola.
- **Pantalla completa sin bordes** como modo de juego: en ventana, el tearing y el ruido de presentación con AMD en Windows 10 quedan fuera de nuestro control. *Pendiente de pasar a `05-decisiones.md`* (§7).
- **Mandos leídos directamente con SDL3**: raylib los abre (conexión en caliente), pero sus datos se leen con SDL para que ejes, botones, vibración, nombre y tipo salgan siempre del mismo mando.
- **Draw calls contadas interceptando los punteros de glad** de raylib: es la única forma de contar tanto los lotes de rlgl como las llamadas directas.
- **Vegetación con VBO persistente**, no `DrawMeshInstanced` de raylib (§4).
- **2.9, máquina de acciones**: el tiempo es «al principio del paso», para que «cancelada en N» y «termina en N» sean el mismo número; el fin y la liberación de manos van antes de los eventos del paso del fin (se puede volver a pedir en el paso del fin); posiciones y presentes son datos de construcción, no eventos; el hash de la línea de tiempo está congelado en un test porque irá en el pie de las grabaciones de formato 7.

---

## 4. Problemas encontrados y cómo se resolvieron

| Problema | Causa | Solución |
| --- | --- | --- |
| Un núcleo de la CPU al 99 % con sincronización vertical | La ventana iba en la Intel UHD 630, cuyo controlador OpenGL espera dando vueltas en SwapBuffers | Monitor conectado a la RX 580 y el exe pidiendo la gráfica dedicada: 3–5 % |
| OpenGL elegía la Intel aunque el monitor estuviera en la RX 580 | Windows tenía activas las dos gráficas | Exportaciones de AMD/NVIDIA en el `.exe` y el nombre de la gráfica en pantalla |
| Las dos gráficas ignoran el intervalo de sincronización 2 en ventana | Controladores | El modo de 30 detecta el caso y pasa a un temporizador de alta resolución |
| Tearing intermitente en la demo 2D | De presentación, no de dibujo: las capturas del búfer salían limpias | Diagnóstico con pausa (P) y captura (C); se dejó en observación |
| Tearing fuerte en primera persona | Windows duplicaba la pantalla entre la Intel y la RX 580 | Una sola pantalla activa |
| Tirones de 2–3 fotogramas con sincronización vertical | Ruido al medir el tiempo de fotograma: con ±1–2 ms, a veces salían 3 o 5 pasos en lugar de 4 | Ajuste del dt al periodo del monitor (ventana = el menor de 2,5 ms y el 40 % del periodo), con la diferencia devuelta poco a poco y fase centrada |
| Más ruido y tearing en ventana que en pantalla completa | Composición de Windows con AMD en ventana: 276 fotogramas desviados frente a 5 | Pantalla completa sin bordes como modo de juego |
| El monitor dice 60 Hz pero va a 60,015 | Hardware | Fotogramas de 5 pasos ocasionales en los cruces de borde; no se ven, porque se dibuja según el tiempo aplicado |
| Un toque corto de Espacio se perdía a más de 240 fps | Fotogramas sin ningún paso de física | `ButtonLatch`: las pulsaciones se guardan hasta el primer fotograma con pasos |
| El salto dependería de los fps si se detectara por fotograma | La misma entrada se aplica a 4 u 8 pasos | Flanco de pulsación detectado en la simulación, paso a paso |
| Jolt reserva 2 bloques por paso | Reconstrucción del árbol de la broad phase al moverse un cuerpo | Aceptado: tamaño constante y sin efecto en el resultado. Total exacto vigilado por un test |
| Jolt reordena el array de `AddBodiesPrepare` | Comportamiento interno de Jolt | Se le pasa una copia; los BodyID siguen el orden de la descripción |
| raylib pone los gatillos a −1 al conectar el mando | Valor inicial de raylib | Los valores negativos se recortan; si no, el mando frenaría a fondo al conectarlo |
| `GetGamepadName` de raylib daba el nombre de otro mando tras reconectar | Sus huecos no coinciden con la lista de SDL | Lectura directa con SDL3 |
| `DrawMeshInstanced` de raylib reserva 1,28 MB y crea un VBO en cada llamada | Implementación de raylib 6.0 | VBO persistente: 0,50 ms de CPU frente a 1,6 ms sin sincronización vertical (0,93 frente a 2,9 con ella; picos de hasta 13,9) |
| Los nombres de test con `[` o `;` rompían el descubrimiento de doctest | Listas de CMake | Regla en `CLAUDE.md` |
| "Dubious ownership" al usar git | El repositorio se creó desde un PowerShell de administrador | `safe.directory`; usar siempre PowerShell normal |
| Copias de trabajo bloqueadas al borrarlas | Sesiones de Claude Code o procesos de compilación aún abiertos | Cerrar sesiones y procesos y forzar (ver `07-entorno-y-portabilidad.md` §7) |
| Prompts largos cortados al pegarlos en la terminal | Consola de Windows | Pegar en dos partes |
| Se borraron las capturas del diagnóstico del tearing | Un `Remove-Item captura_*.png` sin mirar la carpeta | Regla en la memoria de Claude Code: *pendiente de pasar a `CLAUDE.md`* |
| Toda la fase 1 estaba solo en el disco local | No había remoto configurado | Repositorio privado en GitHub y push al cerrar cada tarea |
| Dos compilaciones a la vez comparten `mspdbsrv` y los nodos de MSBuild aunque sean de copias distintas (P1a) | El primer `cl.exe` arranca el servidor de PDB y los demás del usuario se enganchan; MSBuild deja nodos para reutilizar | `comprobar.ps1`: `_MSPDBSRV_ENDPOINT_` propio por llamada y `MSBUILDDISABLENODEREUSE=1` / `/nodeReuse:false`; así el Job Object de una copia no mata nada de otra (medido: la otra acaba en verde, sin errores de PDB) |
| `FETCHCONTENT_SOURCE_DIR_*` se quedaba pegado en la caché al quitar `RALLY_DEPS_SRC` (P1a) | FetchContent copia a la caché la variable normal | `unset(... CACHE)` en cada configuración antes de decidir |
| `ctest --output-log` no guarda la salida de los tests que pasan (P1a) | ctest | La línea de resumen sale del JUnit (`--output-junit`), que sí la guarda |
| Un mutex de un proceso muerto no siempre se ve como abandonado (P1a) | Si nadie más lo tenía abierto, Windows lo destruye con su último handle | Da igual: la plaza queda libre y la siguiente llamada entra; si otra esperaba, lo recibe como abandonado (`WaitForMultipleObjects`) y entra también |
| La CPU de render de `--bench-forest` varía ± 25 % entre pasadas del mismo exe (P1a) | La primera pasada de cada tanda sale más baja | Comparar antes y después con pasadas intercaladas, no una contra una |
| Control de tracción y embrague de arranque (2.8) | El corte del motor solo llega a las ruedas a través de las vueltas y de la capacidad del embrague de arranque; un corte proporcional daba un ciclo de relé de ~34 Hz al salir | Sin estado, con un adelanto τ·q' calculado con dos resoluciones de prueba del LCP del subpaso |
| Formato 7 de las grabaciones (2.8 y 2.9) | Un solo salto de formato para las ayudas y las acciones | El estado de la máquina no se guarda: la repetición lo reconstruye con los eventos y el hash de la línea de tiempo detecta cualquier diferencia. El paso de un evento es el que se va a simular, así que `Recorder::append_event` exige `step == steps()` y un desfase de la plataforma salta en el acto. La repetición arranca la máquina con el estado del coche tal como sale del `build()`, porque el formato no guarda `MachineSetup`. Las columnas nuevas del CSV se añaden sin subir `kTelemetryFormatVersion` |
| Ajustes y acciones en el juego (2.8 y 2.9, lote 1) | El pegamento entre la máquina, el `Recorder` y las teclas | Va en `ActionDriver` (`rally_loop`, sin raylib) para probarlo con la repetición real: el valor del test es la paridad entre lo que graba la plataforma y lo que repite `io::replay` (eventos en el mismo paso, tras el último paso, el coche cancelando solo). Se graban también los rechazos, porque el hash de la línea de tiempo los incluye; un `ApplyResult` por defecto es «aceptado», así que `submit` sin acciones devuelve un rechazo explícito. Ciclos de los ajustes: no > bajo > alto y blanda > media > dura. El anillo se dibuja siempre, encima de la ayuda y con fondo propio (`layers_overdraw`). ABS activado por defecto en `ajustes.txt` pero desactivado en `DriverAids{}` (tests y grabaciones antiguas), así que la grabación de los tests no cambia |
| Sonido de la rueda bloqueada (lote 3, 2026-10-22) | En la prueba del lote 1, la rueda bloqueada en asfalto sonaba como un turbo: un tono de 850 Hz ~3 veces más fuerte que el motor, al máximo de 149 a 11 km/h | Modelo nuevo: nivel con la raíz de la velocidad de deslizamiento hasta 20 m/s; en asfalto, tono cerca del pico y ruido con la rueda bloqueada; tono de 0,12 a 0,05. Medido: rueda bloqueada ×1,23 el motor (antes ×3,28). Los valores son de partida y se juzgan con el A/B de la tecla 6; en la fase 6 todo el sonido se sustituye por sonido grabado |
| Red local (`red-local`, lote 3, 2026-10-22) | Que el copiloto interpole sin que ENet distorsione la prueba: con el control de flujo normal tira estados por un RTT alto momentáneo y la red simulada y la real se comportarían distinto. El mínimo de 2 s del paso del host se queda atrás si el host se para (pausa, ventana arrastrada) | Estados con `ENET_PACKET_FLAG_UNSEQUENCED` y regulación (`throttle`) del par desactivada; salvaguarda: si el mínimo de los últimos 0,5 s supera al de 2 s en más de 24 pasos, se usa ese. ENet reserva con `malloc`: `net::enet_allocation_count()` las cuenta (host: ~91 reservas por segundo a 30 Hz). Si se pierde el estado con el bit de recolocado (5 % con la red media), el copiloto interpola sobre el salto durante 33 ms: para la fase 5, reenviarlo un par de veces. En los primeros ~2 s y tras cada mundo nuevo el objetivo solo puede avanzar (sin retrocesos) |
| Copiloto en ventana (`copiloto-ventana`, lote 3, 2026-10-22) | Ver la red de punta a punta sin tablet, y medir su coste en el host | A ciegas (M) el host no manda nada: la zona a ciegas no viaja en el mundo, así que el copiloto se queda con el último mundo y el coche se para (si debe ver la pista a ciegas hace falta un campo en `WorldDesc`). La F1 del copiloto es el mismo contador que la del juego. Coste de la red en el host: media ~0,10 ms, rango 0,07–0,23 ms por fotograma (0,03 ms de `service`; el resto, el `sendto` de ENet, igual por loopback que por red real y no se abarata con un hilo); criterio corregido a media ≤ 0,15 ms y máx. ≤ 0,5 ms (el 0,05 ms inicial estaba estimado sin medir). Con el copiloto abierto en el mismo monitor el host baja a 51–56 fps: pendiente de las medidas con el copiloto minimizado y cerrado; en el juego real el copiloto va en otro PC |
| Panel de depuración F3 a la medida (`f3-panel`, lote 3, 2026-10-24) | Que el panel no tape la vista con líneas vacías ni se salga con muchas líneas | Alto y ancho salen de las líneas dibujadas; si no caben, páginas por bloques enteros. El ancho tiene histéresis de presentación (`WidthHold`, baja una vez por segundo) porque las líneas cambian de ancho cada fotograma (pasos, ms, ojo). El límite de abajo depende de si el anillo de acciones cae bajo el área: si cae, el panel llega hasta encima del anillo; si no, hasta los mensajes |
| Recolocado como contador (`red-recolocado`, lote 3, 2026-10-23) | Un bit de recolocado en un solo estado no fiable se pierde con el paquete: 1 de cada 20 recolocados con 5 % de pérdida, y el copiloto veía el coche cruzar el mapa | Contador u8 en todos los estados; `StateBuffer` compara el par de estados que interpola (no el último recibido) y no mezcla nunca contadores distintos: muestra el anterior hasta el paso del nuevo. Con red media y recolocado cada segundo durante 60 s, ninguna muestra a más de 0,000 m de las dos posiciones |
| Mirada del copiloto al salpicadero con una tecla (`copiloto-asiento`, lote 3, 2026-10-24) | Que el copiloto vea el volante y la pantalla sin perder la carretera | Con el ojo al frente el interior queda 0,74 m a la izquierda (pantalla a 47,7°–63,8° frente a ±42,8° de campo). Un ángulo fijo pierde campo de carretera a la derecha (solo ~22° con 21°) y el campo de visión no se cambia (decisión «Render»); por eso B mantenida gira 25°. B porque no queda ninguna letra libre en la zona; es de contexto solo copiloto, como Z. Elegido por Lucas (opción C). |
| Seguimiento: la cota de «s no salta» por dentro de una curva (lote 4, `tramo-seguimiento`) | Un punto paralelo al eje a una distancia t avanza en planta Δs·(1 − κ·t): por dentro de la horquilla de R 6 a 2 m, 2/3 de lo que avanza s. La cota «Δs ≤ lo que avanza el punto + 1 mm» fallaba siempre | Cota Δs ≤ d/(1 − κ·t) + 1 mm con la κ mayor de los dos extremos del paso (en una clotoide, la del inicio sola se queda corta 0,09 mm a 120 km/h) |
| Seguimiento: el eje más cercano no es siempre el de la calzada que se pisa (lote 4) | Con anchos distintos (núcleos de 4 y 1,5 m a 1,5 m de separación), un punto a 3,8 m del eje ancho está más cerca del estrecho | on_any_road mira cada mínimo local de la distancia, no solo el más cercano |
| Ancho del panel F3 (`f3-ancho`, lote 4, 2026-10-27) | Que el panel F3 no se mueva al cambiar las cifras | El ancho se mide con un «8» en cada cifra y tiene un mínimo de 56 caracteres (`kDebugMinChars`). Solo actúa donde las líneas son cortas (copiloto); en el juego mandaban las líneas de motor y ejes, que ahora tienen campos de longitud fija (signo, rpm con 4 cifras, estados rellenados con espacios duros) y el «-» se mide como «+» |
| Mirar con la cabeza (`mirar-cabeza`, lote 4, 2026-10-28) | Que la cabeza no dependa de los fps y que la tecla B del copiloto, que nunca funcionó, se arregle de raíz | Seguimiento exacto en el tiempo del fotograma (1 − e^(−dt/τ)); el stick va en posición, el ratón acumula un objetivo propio y el stick manda mientras está fuera de su zona muerta. B se leía en `kContextAll`; ahora las cuatro consultas de teclas piden el contexto y la comprobación es `action_valid_in` (criterio de revisión: toda consulta de teclas pasa su contexto) |
| Terreno del tramo: una integral a lo largo de `s` no es llana en lateral (lote 4, `tramo-fisica`) | Con un peso que solo depende de la distancia, la media mezcla un trozo de eje de largo ~d y en una curva vertical se aparta y''·d²/4 de la altura del borde (45 cm a 30 m en la cresta de `lazadas`) | Pies perpendiculares (abanicos del eje) con pesos que se anulan donde un pie nace o muere, para que sea continuo |
| Terreno del tramo: el peso del otro brazo (lote 4) | Con 1/d⁴ y 1/d⁶, el brazo alto de las lazadas (13 m más arriba a 6 m) apartaba la altura del borde 5 mm y 1,3 mm a una celda; sin φ, una pasada a 30–60 m movía 2–3 cm el terreno llano | Peso 1/d⁸ y anular el borde que está 16 m más lejos que el más cercano (0,05 mm); en la versión final, combinación continua con (1 − paso suave)/d⁸ |
| Jolt: un `HeightFieldShape` sin índices de material ignora la lista de materiales (lote 4) | La rueda leía un `PhysicsMaterial` por defecto como `SurfaceMaterial` y el coche acababa en NaN | Poner `mMaterials` a mano |
| Jolt: 32 bits de `SubShapeID` (lote 4) | Una malla de 145 000 triángulos y 2362 baldosas en un solo compuesto no caben | Anidar las baldosas: cuenta 1 + el máximo, no la suma |
| Rasterizado de los abanicos: un lado casi horizontal (lote 4) | Con rumbo 180°, sin θ ≈ 1·10⁻¹⁶ y la fila de la rejilla que toca el lado quedaba fuera por 10⁻¹⁴ m: una franja de muestras sin pie | Cortar la fila con holgura y que decidan las pruebas exactas |
| El salto de carga entre pasos y las ruedas sin carga (lote 4) | En grava y tierra con el microrrelieve de las losas, el 205 ya pierde la carga de alguna rueda a 90 km/h en una losa; una malla llana añade picos de un paso de ~25 N sin relación con las secciones; al salir del arcén, el microrrelieve sin mezclar entre superficies y la bajada del terreno hacen perder la carga | Microrrelieve del tramo mezclado en bandas de ±0,25 m en los cambios de superficie; la rejilla 10 cm bajo el núcleo y, en la banda de ±1,06 m junto a cada borde, a 5 mm + e(s) bajo la superficie; criterios 3 y 4 relativos a la referencia densa y a la losa |
| Nada del terreno por celdas (lote 4) | La rejilla no va alineada con la carretera: cualquier regla «por celdas» (las que cruzan el borde, las de debajo del núcleo) deja una escalera a lo largo de `s` de hasta 4,5 cm, y la rueda exterior perdía la carga | El terreno se define en función de la distancia al borde, con empalmes continuos |
| Volumen de la cabina (`cabina-volumen`, lote 5) | El ojo atravesaba la puerta y el techo con el asiento y el cuello extremos | El techo del volumen es el plano inclinado que se dibuja, no `roof_above` plano (con el plano holgura 0,05–0,06 m). Recorte en x y proyección exacta sobre tres semiplanos en (y, z): 1-Lipschitz, sin saltos. Un coche sin `[cockpit]` da un volumen abierto. |
| Línea de ejes de F3 (`f3-ejes`, lote 5) | La línea de ejes no cabía a 1280×720 (606 px frente a 563); «Δω» se dibujaba como «??» porque la fuente no lleva letras griegas | La línea se parte en dos (ejes / autoblocantes y LCP); «Δω» pasa a «dw». |
| Centro de curvatura de un arco (lote 5, `tramo-ajustes`) | Una muestra justo en el centro tiene un pie en cada abanico del arco y desborda los que guarda; salió en `hairpin_flat` al alargar la frenada a 250 m | Punto singular del terreno del formato 1: el desborde se cuenta aparte (`center_overflows()`, a < 1 cm del vértice) y no cambia ninguna altura; lo arregla el formato 2 |
| Reloj del tramo (`tramo-modo`, lote 5) | Redondear enseñaría una centésima que aún no ha llegado | El reloj trunca a la centésima, como el cronometraje (decisión del consultor, 2026-11-06): 21345 pasos = 88,9375 s = `1:28,93` en el juego y en `rally_replay` |
| Indicador y F3 del tramo (`tramo-modo`, lote 5) | A 1280×720 el indicador con el coche, el reloj y el volante pasaba de 1430 px (cabe 1148); la línea del tramo en F3 (744 px) no cabe en 694 px a 1920×1080 | El indicador no dice el coche (F8 lo dice al cambiarlo) y recorta el nombre del tramo; F3 usa dos líneas para el tramo |
| Mundo sin cuerpos (`tramo-modo`, lote 5) | Seis sitios leían `desc.bodies[0]` en la rama «no zona»; el tramo no tiene cuerpos | Todo código que lea `desc.bodies[0]` comprueba antes que el mundo es el recinto (`kind() == Arena`) |
| Línea «motor» de F3 (`tramo-modo`, lote 5) | También se cortaba (566 px frente a 563 a 1280×720) | Se parte en dos (`motor` y `embrague`), con `interior_f3_t.png` regenerada una sola vez |
| Cambiar el tramo de una grabación (lote 5, `grabacion-v8`) | El `start_height` del texto no se puede tocar sin que el perfil deje de ser válido | Para probar «el tramo ha cambiado» se cambia un dígito de `start_x`; el nombre no entra en el hash del suelo |
| Núcleo y terreno solapados (lote 5, `tramo-dibujo`) | Se solapan 5 mm en el borde del arcén y parpadean | Se resuelve con desplazamiento de polígonos (el núcleo gana), no recortando el terreno, para que «mismo número de triángulos que la física» se cumpla |
| Orientación B del mapa (`tablet`, lote 6) | `01` §4 pide el punto del eje a 30–50 m por delante | Queda en 40 m y la A (tangente del eje) es la de partida; se decide con la prueba del lote 6 |
| F1 y la tablet (`tablet`, lote 6) | A 640×360 F1 mide ~270 px de alto y no cabe junto a una tablet útil | F1 se dibuja encima, con su fondo; alternativa: un F1 compacto en el copiloto (~1 h). A decidir con la prueba |
| Rumbo del mapa en una horquilla (`tablet`, lote 6) | El filtro del rumbo (τ 0,08 s) retrasa ~6° en una horquilla de R 6 al límite de adherencia | A probar jugando |
| Formato 2 (`formato-2`, lote 6) | La banda de entorno cosida al núcleo quitó el escalón arcén–terreno (vértices compartidos), pero la cuneta de 25 cm hace botar: el criterio 1b, que comparaba 4–15 m con el formato 1, no se cumple por el bote de la cuneta, no por la costura. La rejilla junto a un final libre necesitó e(s) en el final (5 m más allá del arcén) y sin el lado interior de las curvas cerradas, donde la hessiana crece sin límite. Con 18 tramos, las aristas de la cuneta (hasta 10,4° entre caras) eran activas en Jolt y la rueda, un cilindro, tomaba su normal | 40 tramos de cuneta las dejan bajo 5°. La rejilla de 0,75 m no puede seguir un final de banda que cambia de altura en menos de una celda (rampas comprimidas por dentro de las horquillas) ni los quiebros del peralte amplificados a 9 m del eje: son geometría de la banda, no de la regla de la rejilla. Hallazgos para la fase 4: límite de la explanada ≈ 1,5 %/m de cambio de ritmo del peralte; 30 km, 70,7 MB y 8,5 s (el fragmento daba 71 MB y 11,7 s tras la rampa por longitud) |
| Roca del muro y coste de la rejilla (`tramo-dibujo-2`, lote 6) | Un gris casi neutro para el muro se confunde con el asfalto con el sombreado del muro (a 80° (94, 99, 107) frente a (96, 99, 106)); `core_at` de la rejilla cercana recorre linealmente los triángulos de su celda, que con 87 vértices por sección son muchos más | Roca (100, 112, 138), con B - R = 38 frente a 10 del asfalto; el color lo juzga Lucas con la prueba. Si el coste molesta, un índice por sección o una rejilla de 1 m |
| Dientes de sierra en los bordes entre superficies cerca del ojo (lote 6, prueba de Lucas; lote 7, `bordes-dibujo`) | Un índice de color por celda de 0,25 m y una altura por vértice cada 0,25 m dibujan un borde curvo en dientes; no hay resolución de rejilla que lo arregle sin llegar a la del píxel | Cerca se dibuja la malla del núcleo, que ya tiene los bordes exactos; se pierde el microrrelieve h (mm). Si algún día h se quiere ver (baches de la capa de irregularidad), va como textura de relieve en el sombreado, no como rejilla de color |
| Cola de notas fuera de `net::Host` (`notas`, lote 7) | La cola vive fuera para que el registro conozca el paso y la `s` en el momento de aplicar, y para que el copiloto bot del lote 8 cante sin red. Una nota no se gasta: pasada es `s_nota < s_coche`, y por eso reaparece al recolocarse | Los sucesos (nota nueva, nota borrada) son identificadores y contadores, no avisos. Los metros son un entero de 0 a 990 para servir a las dos formas de elegir la distancia; la forma va en el registro. `ClearPending` solo quita las de por delante del coche |
| Analizador de tramos reales: suavizado frente a recuento de curvas (`analizador`, lote 7) | Con puntos de mapa, el suavizado de la posición fija un compromiso; los giros de menos de 12° no se distinguen del ruido, y la pendiente de un modelo de alturas de ~90 m solo vale como orden de magnitud | Con 14 m el recuento de curvas es exacto pero las curvas cerradas salen más abiertas; el criterio de 5° del juego se aplica solo con puntos limpios (`lazadas` convertido: seis cambios) |
| Una sola lógica para tres entradas en los diales del copiloto (`diales`, lote 7) | Lo que cambia entre mando, ratón y teclado es cómo se produce el `DialsInput`. La horquilla es el 7 (antes H, que chocaba con la ayuda) | Se resuelve por modo: con el lado mantenido gana la nota. El cursor salta tras enviar sin esperar al estado del host y olvida el salto cuando llega una revisión nueva. Un peligro va a la última nota si el cursor no se ha movido a mano desde que se envió; si no, solo, en el cursor |
| Panel del salpicadero 12 cm más arriba y A/B de la irregularidad con reconstrucción (`panel`, lote 7) | Al ras de la pantalla de la marcha el aro del volante tapa el panel con el asiento en varios extremos del ajuste y, arriba, el salpicadero sale de la imagen; se subió 12 cm con un pie | Los pitidos suenan al mostrarse una nota viva en el hueco izquierdo (no al llegar a la cola), y una nota tachada retrasa la entrada de la siguiente hasta que acaba la tachadura. El A/B de la irregularidad (tecla U) reconstruye mundo y mallas (segundos): no es instantáneo |
| Teclas de los diales y test de choques con la ventana del copiloto (`dial-teclas`, lote 7) | El test de choques no veía la ventana del copiloto porque las filas del juego no llevaban su contexto: un choque real (H de la ayuda frente a H de la horquilla) pasó los tests. Ahora las seis filas que la ventana lee llevan `kContextCopilot` y la ventana se lee solo con él | La horquilla pasó al 7 y H quedó solo para la ayuda (decisión de Lucas, 2026-11-16): con el 1–6 y el 7 la mano no cambia de fila. Una tecla «tomada» hasta soltarla resuelve dos casos con el mismo patrón: la flecha que estaba pulsada al cerrar otro dial y la dirección del cursor que estaba pulsada con un dial abierto |

**Lote 7, prueba de la irregularidad (2026-11-17).** La capa se notaba poco, y la telemetría dice por qué. Sus ondas de 20 m o más dan menos de 1,2 Hz a 90 km/h, y el límite de curvatura vertical la deja en 0,2 g como mucho. La banda que se siente (1–20 Hz) era solo el microrrelieve, igual con la capa que sin ella. Además, con la cámara fija a la carrocería, la vibración real mueve el ojo milímetros: un juego de rally la exagera en el dibujo. Lección: una capa de «realismo» se valida midiendo lo que llega al jugador (aceleración y ojo), no lo que se pone en la geometría.

**Tramo largo a mano (lote 8).** Con horquillas de R 15–20 m (las que dan una H con la grava de referencia y un p10 de radios como el de Medina Azahara), una lazada no puede apilar los brazos como `lazadas` (R 6, 13 m): quedan a ~33 m y la banda no llega al eje medio, así que la capa de irregularidad se queda encendida. El tramo se escribió con un script fuera del repositorio (lista de curvas clotoide–arco–clotoide y alzado por pendientes) y se midió con el modo `sierra` de `rally_stage_measure`; el formato 2 bastó para todo.

**Camara-sacudida (lote 8).** A 30 fps el techo útil de la banda es 15 Hz; se eligió 16 Hz. Con 25 Hz el 20 Hz se vería como 10 Hz.

**Controles (lote 8).** La cámara se parte en dos filas (Tab · Back del conductor, Tab · R3 del copiloto) porque Back ya es la forma de la distancia en el copiloto. `<>` no la tiene raylib 6.0: se lee con `SDL_AddEventWatch` sobre `SDL_SCANCODE_NONUSBACKSLASH`.

**Diales-2 (lote 8).** La fila de iconos del panel medía 9 px a 1280×720 con el asiento peor y se subió a 14 px; el número bajó de 44 a 33 px (mínimo 28). Si Lucas pide más tamaño, el siguiente paso es subir `kPanelHeightScale`.

**Limpieza (lote 8).** Se quitó la rejilla cercana del tramo en los tests (`StageNearSampler`, 7 tests); `NearRing` se quedó porque la usa la zona, y tiene sus propios tests. `--tramo` ya no depende del directorio actual.

**Conexiones, parte 1 (lote 8).** El bot se llama por paso y no por fotograma porque, con varios pasos por fotograma (hasta 24), el paso de cada nota dependería de cómo se agrupen los pasos; la salida del bot se condiciona, pero el bot corre siempre (su índice solo avanza al emitir). El registro del bot va en un archivo aparte porque `NotesLog::open` trunca.

**Origen-registro (lote 9).** El registro del bot dejó de ser otro archivo: el formato 3 añade la columna `origin` (`copiloto` o `bot`) y el 2 sigue siendo válido (un archivo del 2 es todo de personas). Con un solo archivo se abre una vez por tramo y solo se cierra en `close()`, así que ya no hay que evitar que una reapertura lo trunque. En `pump` el buzón del bot se aplica antes que las órdenes de la persona porque, si no, un copiloto que se conecta, manda y se va entre dos `pump` dejaba una fila de la persona con el paso N y después otra del bot con un paso menor (hasta 23 pasos): el paso del registro no debe decrecer.

**Conexiones-tablet (lote 8).** Las teclas de depuración 7, 8 y 9 (2.9) se retiran: la tablet se guarda y se saca desde la ventana del copiloto. El anillo del copiloto usa `ring_state` con los pasos que manda el host; con el host en pausa se acota a 0,1 s del último estado y a ciegas no es fiable.

**2026-11-18, `irregularidad-b`.** La carretera de tierra que «se siente» sale casi entera de la banda media de 8–20 m: en este modelo la carretera solo empuja por el muelle (sin masa no suspendida y con el amortiguador sobre la carrocería), así que lo corto —baches, tabla de lavar, roderas— llega a la rueda y al neumático pero casi no mueve la carrocería por encima de 1 Hz. Y el límite por la aceleración vertical a v_ref pone un tope a esa banda que no depende de la velocidad: el mal estado, más rápido, no puede vibrar el doble que la grava. Si se quiere, hay dos caminos: un a_v propio del mal estado, o masa no suspendida (2.10), que haría que lo corto sí se notara.

**2026-11-25, `irregularidad-b-dibujo`.** La parte B dibujada con la función de la rueda. Lo que se vio: (1) un bache de 0,6 × 0,5 m solo se resuelve con un nodo en su centro (con pasos de 0,1 m el pico se queda en el 56 %), así que la malla pone uno en cada bache; (2) el núcleo con desplazamiento de polígonos tapa los hoyos: hay que quitar las tiras de la zona del núcleo y no sumar una malla encima; (3) el borde del arcén tiene hasta 5 cm de error de cuerda: la zona va 0,34 m más allá y no 0,25 m; (4) no se dibuja la tabla de lavar: λ 0,4 m son 42 Hz a 60 km/h, más que el Nyquist de un juego a 60 fps (la onda larga, λ 0,8 m, a 60 km/h son 21 Hz y sí se resolvería: queda como idea). Coste en `sierra`: +0,11 ms de media a 60 km/h y +0,19 a 120 km/h en la CPU del dibujo; privados +138 MB.

**`marcha-atras` (2026-11-24).** El test de coste del seguimiento fallaba con otra copia compilando: pasó a un cociente frente a la carga del propio test, pero la primera versión (bloques largos alternos) también fallaba con los núcleos ocupados, porque la referencia, de 8 ms, cabía en un turno del planificador y el paso, de 100–300 ms, no. Lección: la referencia se mide a la misma escala de tiempo que lo medido (trozos de 1000 pasos emparejados, con el mínimo de 3). La marcha atrás a 6 km/h cambió una sola de las 6 sesiones de Lucas, justo por el gesto que la motivó (1ª → N a 5,7 km/h): se aceptó con `kSimVersion` 7 y la grabación no se reescribe. Al medir el control de tracción en R salió un fallo de antes: con el control encendido y el motor arriba, soltar el embrague a baja velocidad deja el coche casi quieto (lote 9, `tc-baja-velocidad`).

**Lote 9, `ajustes-plataforma`.** La sacudida se bajó a la mitad por la prueba del lote 8 (`05`, 2026-11-27); no se cortó ninguna banda porque el carril no puede medir qué marea. La «N» parpadeante avisa de que bajar en 1.ª rodando deja la caja en N (diagnóstico del manejo); la regla se cambia en la 2.10.

**Lote 9, `mallas-ram`.** Soltar las copias de CPU de las mallas del tramo ahorra unos 120 MB en `sierra` y unos 480 MB en 30 km. Se sube desde nuestros búferes sin copiar en lugar de copiar y liberar. Los índices se quedan; se descartó un puntero de pega de 2 bytes porque depende de detalles internos de raylib. Las mallas de la zona de pruebas y del bosque no se tocan.

**Lote 10, `manejo-medida`.** Las premisas de `manejo-1` medidas antes de construir. El prototipo A de la carcasa sigue quitando las trampas con el código de hoy (pasos nulos 3535 → 0 a 5,9 y 13,9 km/h). El alabeo es 4,5 veces menor que la cuenta porque Jolt mete el impulso de la barra en la parte blanda del muelle, y la barra efectiva sale multiplicada por 7,7 delante y 10,7 detrás (depende de k y de c); sin barras, la cuenta cuadra con un 2 %. Los episodios largos de embrague débil de Lucas eran trompos (el coche hacia atrás con una marcha adelante), no el embrague tras el freno de mano. Cerrar el embrague por la velocidad de las ruedas no cala, pero tampoco acelera la salida tras bloquearlas, y hace saltar el control de tracción desde parado en nieve y arena. Los instrumentos se quedan en `tests/sim` y solo informan.

**Lote 10, `perfiles-prueba`.** Los perfiles de prueba comparan configuraciones sin teclear: el estado de cada perfil se compara con la foto tomada al aplicarlo (también G, O y F8), no con las pulsaciones; el «*» no sale si se pulsa 2 tres veces. Hallazgo sin arreglar: `GetApplicationDirectory` de raylib y el `argv` llegan en la página de códigos ANSI; la lectura de datos y los argumentos de ruta ya salen de `GetModuleFileNameW`/`GetCommandLineW`, pero las escrituras (grabaciones, `ajustes.txt`, notas) siguen con raylib y pueden fallar con una tilde en la carpeta del exe.

**Lote 10, `manejo-1`: las barras de Jolt.** Las barras estabilizadoras llevaban desde la 2.4 una rigidez 7–11 veces mayor que la del archivo, porque Jolt aplica el impulso de la barra como sesgo de la velocidad del muelle. El coche apenas balanceaba (0,54 °/g) y, en lazadas lisa, vibraba hasta despegar ruedas. Con la corrección, 2,42 °/g; `mid_awd_turbo_alabeo_antes.car` guarda el alabeo de antes para el A/B.

**Lote 11, `manejo-2`. La mediana ocultó un fallo de la horquilla.** Con el primer ensayo, a 54 km/h, el coche con ayuda tardó 10,92 s frente a 7,04 s sin ella. La mediana de la rejilla daba el criterio por cumplido. El ensayo corregido fija los pedales, corta a los 8 s y compara cada entrada con su referencia sin ayuda. De 18 combinaciones, 7 tienen referencia válida. Tanto la ganancia 4 como la 2 fallan en 3 de ellas. Se conservó la 2. Para evaluar el control de tracción se separó el primer cruce de 30 km/h de la ventana completa de 480 pasos. La restricción del motor por la rueda que más desliza sigue penalizando la marcha atrás.

**18 de diciembre de 2026. Repositorios temporales de pruebas.** Una ejecución de Release del banco de carreteras iniciada desde Git heredó el directorio del repositorio real. Los ensayos destinados a carpetas temporales alcanzaron la configuración compartida, activaron `core.bare`, dejaron tres ramas con sus registros de copia y añadieron dos commits de prueba al banco. La protección de envío rechazó el intento de la prueba. Se conservó la evidencia, se recuperaron la configuración y la rama y se confirmó que la principal seguía en `862cfca`. En la repetición desde PowerShell pasaron las 1.172 pruebas. La lección es comprobar el entorno antes y después de cada tanda y comprobar además, dentro de cada test, que los repositorios de ensayo quedan aislados. Desde el 2026-12-22, los tests limpian su entorno de git y `comprobar.ps1` se niega a arrancar si lo hereda (`09` §6).

**Lote 12, `banco-tramos`.** Los puntos de salida y meta de una especial admitían varios recorridos por carretera. El banco pasó a seleccionar referencias regionales con trazabilidad de la fuente y el firme. Las 56 de montaña favorecen trazados densos. Gran Canaria aporta el 19,8 % de la distancia y el 21,7 % de los giros. Finlandia queda aparte. Las fichas versionadas permiten reconstruir las tablas sin volver a consultar servicios externos.

**El terreno y el firme.** En el salto de radio 70 m de `sierra`, el ensayo con malla de 5 m devolvió 107,88 m y con la de 25 m, 560,39 m. Solo la primera recuperó los cuatro acuerdos críticos dentro de la tolerancia de A1. Al comparar dos modelos sobre 19 trazas reales, la mediana de los p95 de diferencia de altura fue de 17,28 m. Falta una referencia de calzada para decidir qué extremos describen la conducción.

**Lote 12, `validador-geometria`: la capa 1 copia a `build()`, no al papel.** `02` §6.4 pedía «dos anchos de calzada más un margen» entre partes, y con eso no cabían las lazadas apiladas que ya estaban aceptadas. El consultor cambió el criterio: la capa 1 rechaza lo que `StageTrack::build` no carga, y nada más. Al leer `build()` resultó que lo que manda no son sus validaciones (1,5 m entre núcleos, 0,5 m de margen en las curvas) sino la banda de entorno: la cuneta y el talud piden 3,1 m entre núcleos y 1,55 m hasta el centro de curvatura, y el muro de 80° hace crecer el hueco con el desnivel. En `lazadas` eso deja 0,50 m de holgura, con el mismo muro de 77,92° que se midió en formato-2. Cada regla tiene un test que construye el tramo con `build()` a los dos lados del umbral.

**Arreglo 2 (2026-12-22): dos muestreos no coinciden al milímetro.** La revisión R de Codex encontró tres huecos (el pliegue al salir de un arco, el desfase de muestras entre brazos paralelos y una lista de pares que en un lazo de 30 km pedía 30 GB). El parche C15 los cierra proyectando cada muestra sobre la otra parte, pero entre dos arcos enfrentados el mínimo cae entre muestras de los dos y la capa 1 lo mide hasta 6,9 mm de más; `build()` también muestrea y carga huecos desde 3,085 m. En vez de perseguir el milímetro, `min_gap` lleva 1 cm de margen: la capa 1 nunca acepta lo que `build()` no carga, a cambio de rechazar alguna horquilla de 3,085–3,11 m que sí cargaría. El barrido de horquillas del consultor destapó además un fallo del motor: con R − núcleo de 10 a 10,8 m y los brazos cerrados, `build()` rechazaba la horquilla por un triángulo de 1e-13 m² en el centro del arco. El primer arreglo (hacer de ese final un abanico) lo paró la revisión R2 de Codex: cambiaba tramos que ya cargaban. El que entra es más modesto y por eso seguro: la banda se resuelve como siempre y, solo si no cabe, otra vez soldando los finales que caen en el mismo punto. Lo que cargaba no pasa por ahí. La lección para los arreglos del suelo: un barrido de horquillas de un arco con ancho fijo no basta para decir «no cambia nada»; la regla tiene que serlo por construcción, y el test, uno que falle si se rompe (soldar siempre no cambiaba ninguno de los casos de Codex: hizo falta buscar uno que sí).

---

## 5. Problemas esperados y soluciones propuestas

### Fase 2 · Coche

Diseño cerrado el 2026-10-02 (ver `04-plan-de-fases.md`, fase 2).

- **Estabilidad de la rueda a baja velocidad.** Con un neumático explícito, la rigidez efectiva de la rueda crece como 1/v: a 2 m/s oscila incluso a 960 Hz. Solución estándar: denominador mínimo en el deslizamiento y freno que no invierte el giro. Test de barrido de velocidades.
- **Freno de mano en un 4×4.** Si el diferencial central sigue acoplado, las delanteras arrastran a las traseras y la horquilla no sale. Se desacopla mientras se tira.
- **Grava frente a tierra a ciegas** es la pareja más difícil de distinguir. Personalidades distintas desde los valores de partida: la grava, flotante y progresiva; la tierra, con más agarre y caída más brusca.
- **El ajuste mueve la huella** si el test usa el coche del juego: por eso el test usa un coche congelado.
- **Ajustar el manejo es el gran coste en horas.** Claude Code escribe el neumático rápido, pero la sensación se ajusta jugando. Es la fase que dirá si la nueva estimación se sostiene.
- **`SimInput` crecerá** (freno separado del acelerador, freno de mano, marchas, recolocar). Cada cambio mueve la huella y el total de reservas: se actualizan a propósito, como hasta ahora.
- **Mandos validados** el 2026-10-02: Xbox, PS5 y Switch Pro (gatillos digitales) funcionan con Steam cerrado. El de PS3 necesita el driver DsHidMini.
- **Velocidades del suavizado.** El cambio de sentido con teclado tarda ~0,37 s de tope a tope y puede resultar lento para contravolantear. Es la primera constante que habría que tocar.
- **Vibración por superficie y por deslizamiento**: hoy solo hay vibración por impacto.
- **Estado de la simulación fuera del SaveState de Jolt** (`previous_buttons`, dirección y acelerador aplicados): crecerá con el coche, y todo tiene que quedar listo para el cambio de host de la fase 5.
- **Diagnóstico del manejo antes de la 2.10** (lote 9, `diagnostico-manejo`). El subviraje que nota Lucas a baja velocidad es el de entrar sin pedales y deprisa: la delantera llega a su límite con la carga estática y la trasera va sobrada; el coche rota con gas y con el freno de mano, y la transferencia al frenar es la de la física. El «se ahoga» no es el retardo del turbo: es la caja que pasa a N al bajar en 1ª, la rueda atrapada del control de tracción con el ciclo de la carcasa, el umbral del turbo a 3500 rpm con subidas a menos de 30 km/h y el embrague que vuelve a «arranque» rodando. El alabeo es unas 4 veces menor que la cuenta. Los cambios propuestos y su riesgo están en el informe de la tarea; la medida se repite con `analisis.py` del informe.

### Fase 3 · Corte vertical

- **Presupuesto de draw calls: ≤ 2 000 por fotograma.** Cada una cuesta ~0,58 µs de CPU con raylib (20 000 sueltas = 11,6 ms). Nada de dibujar objetos sueltos a miles.
- **Medidas que venían de la fase 0**: registro de notas (paso, ancla `s`, nota, distancia elegida y real) y las dos orientaciones del mapa con una tecla. Con ellas se fijan el techo de densidad de curvas y las decisiones de tablet, diales y panel.
- **Memoria de la física del tramo entero**: decisión provisional hasta medirla en esta fase.
- **Los tests de reservas y los hilos de Windows** (lote 9, `sim-menores`). El contador de `operator new` de los tests es global, y Windows puede arrancar hilos en el proceso de un test (los del cargador o los del grupo de hilos): cada hilo nuevo inicializa los `thread_local` de doctest y reserva 2 veces en Debug y 4 en Release con nuestro `operator new`. Así falló una vez el test de reservas de `stage_track` en Debug (`4 == 0`). Arreglo de ese test: un detector de arranques de hilo (`tests/sim/common/thread_starts.h`, retrollamadas TLS antes y después de la inicialización de la CRT) y repetir la ventana si arrancó uno. El arreglo de fondo, para todos, es un contador por hilo en `tests/common/new_counter.cpp`.
- **La banda media no baja lo que baja su amplitud** (lote 9, `sim-menores`). La ganancia de la banda se calcula para no pasar del límite de 0,5 g con la amplitud del archivo: donde la ganancia es menor que el cociente de las amplitudes, la banda real no cambia. Con 0,08 → 0,06 (−25 %), la banda baja un 12 % en el tramo y un 3–4 % en lo rápido; y como el tope de los baches resta la banda, en lo lento salen más baches. Para bajar la banda en lo rápido, la palanca es el límite (`kStageVerticalAccelLimit` o `kStageBandGainShare`), que cambia la simulación.

### Fase 4 · Generador

- **Conseguir y limpiar datos reales** (OpenStreetMap, PNOA-LiDAR) es trabajo manual que no se comprime.
- **Tiempo del validador con piloto IA** en una CPU de 4 núcleos: que no se note antes de cada pasada.

### Fase 5 · Entre casas

- **El cambio de host** tiene que llevar el estado de la simulación que no está en el SaveState de Jolt.
- **La variación de latencia** necesita el reloj en `src/net`: por eso la regla del reloj solo vigila `src/sim` y `src/gen`.

### Fase 6 · Calidad visual y sonora

- **Vegetación.** Con 20 000 árboles instanciados: 0,50 ms de CPU y 1,65 ms de GPU a 1080p, medidos sin sincronización vertical (con ella la GPU no sube su reloj y salían 0,93 y 5,5 ms). Se dibujan los 360°, pero no incluye las sombras. Para que quepa:
  - descarte por celdas fuera del campo de visión (se ve ~1/4 del anillo);
  - LOD o impostores para los árboles lejanos;
  - solo las cascadas de sombra cercanas dibujan árboles.
- **Precisión de profundidad.** Con el plano cercano a 0,05 m (interior del coche) y 2 km de distancia de dibujado, habrá parpadeo a lo lejos con un búfer de profundidad normal. Solución estándar: profundidad invertida con `glClipControl` y búfer de profundidad en float.
- **Medir a 1080p reales**: el monitor de pruebas es de 1360×768. `--bench-forest` ya dibuja en una RenderTexture de 1920×1080. Pendiente: medir sin sincronización vertical (§7).
- **Monitores de alta frecuencia en el equipo mínimo**: un ajuste de "frecuencia del monitor ÷ N" (72 fps en 144 Hz), además del modo de 30.
- **Tearing en ventana con AMD**: fuera de alcance. Si reapareciera en pantalla completa, la solución preparada es esperar al compositor con `DwmFlush()`.

### Fase 9 · Clasificatorias

- **Simulación idéntica entre PCs.** Primero `_set_FMA3_enable(0)` para la biblioteca matemática de Windows y, si no basta, `rmath` propio. **Indicador temprano:** si el test de huella falla en otro PC con el mismo commit, ya hay un problema de determinismo entre PCs (ver `07-entorno-y-portabilidad.md` §4).

---

## 6. Ideas de futuro

Además de lo que ya recoge el plan después de la 1.0 (barro y clima, fuera del coche, tienda, clasificatorias, editor, modo 1 jugador, voz integrada), en este periodo han salido:

| Idea | Fase en la que encaja | Coste estimado |
| --- | --- | --- |
| Reasignación de controles y nombres de botón según el mando (A / ✕ / B) | 5 (menús) | 3–5 h |
| Ajuste de ritmo "frecuencia del monitor ÷ N" | 6 (ajustes gráficos) | 1–2 h |
| Gatillos adaptativos del DualSense (resistencia en el freno) | Después de la 1.0 | 4–6 h |
| Guía para jugadores: una sola pantalla activa, Steam cerrado o configurado, DsHidMini para el PS3 | 5 (antes de jugar entre casas) | 1 h |
| Informe automático de rendimiento al final de cada fase con `--bench-forest` (y más escenas) | Desde la fase 3 | 1–2 h por escena |

---

## 7. Pendientes inmediatos

- [x] Validar a ojo el contador (F1 y B) y fusionar la rama `worktree-phase1-task6-perf-counter` en `master`
- [x] `--bench-forest` sin sincronización vertical, y actualizar las cifras
- [x] `03-requisitos.md`: medida del bosque denso en la tabla de riesgos y el presupuesto de draw calls (≤ 2 000)
- [x] `02-arquitectura.md` §8: vegetación con VBO persistente, no `DrawMeshInstanced`
- [x] `04-plan-de-fases.md`, `progreso.md` y `05-decisiones.md`: nueva estimación de horas (§8)
- [x] `05-decisiones.md`: decisión "Modo de pantalla: pantalla completa sin bordes; la ventana es solo para desarrollo"
- [x] `CLAUDE.md`: regla de no borrar archivos de la carpeta del exe sin mirarla antes (hoy solo está en la memoria local de Claude Code)
- [x] Probar los mandos de Xbox, PS5 y Switch Pro (este último, antes de la fase 2): todo funciona, 2026-10-02
- [x] Añadir `07-entorno-y-portabilidad.md` y esta bitácora a `README.md` y a `CLAUDE.md`
- [x] Subir los documentos al proyecto de claude.ai. Desde la 2.2 los sube el consultor del proyecto después de cada fusión

---

## 8. Revisión de la estimación (aplicada al cerrar la fase 1)

La fase 1 costó ~6 h frente a 60. Claude Code comprime mucho el código de infraestructura, pero no lo que depende de ti: ajustar el manejo jugando, las pruebas con otra persona, modelar en Blender, el sonido y conseguir datos reales.

| Fase | Antes | Propuesta | Motivo |
| --- | --- | --- | --- |
| 1 · Base del motor | 60 | ~6 (real) | |
| 2 · Coche | 130–160 | 67–114 | El ajuste del neumático jugando no se comprime. Ampliada el 2026-10-02: arena, turbo y configuraciones de prueba; y en la revisión del diseño: zona de pruebas, `rally_replay` y chasis completo. El 2026-10-04, tareas 2.4b (pantalla y asiento) y 2.5b (dirección) |
| 3 · Corte vertical | 110–130 | 51–85 | Las pruebas con el compañero no se comprimen; capa de irregularidad del trazado (2026-10-04) |
| 4 · Generador | 120–150 | 50–90 | Datos reales y validación de semillas jugando |
| 5 · Entre casas | 60–80 | 20–40 | Casi todo es infraestructura |
| 6 · Calidad visual y sonora | 80–120 | 50–90 | Blender y sonido son trabajo manual |
| **Total 1.0** | **560–700** | **~242–425** | Se revisa de nuevo al cerrar la fase 2. Ampliada el 2026-10-02 con la fase 2 |
