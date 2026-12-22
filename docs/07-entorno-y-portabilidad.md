# Rally Coop — Entorno de trabajo y portabilidad

Versión del 2 de octubre de 2026, al cierre de la fase 1.

Cómo montar en otro ordenador el mismo entorno con el que se desarrolla Rally Coop: qué hay que instalar, qué viaja con el repositorio y qué no, y cómo comprobar que el PC nuevo da los mismos resultados.

---

## 1. Qué hay y dónde está

| Pieza | Dónde vive | ¿Viaja sola? | Cómo se recupera en otro PC |
| --- | --- | --- | --- |
| Código, tests, CMake, documentos (`docs/`) | GitHub, `LucasTallafet/rally-coop` (privado) | Sí | `git clone` |
| `CLAUDE.md` y `.claude/rules/simulacion.md` | Repositorio | Sí | Vienen con el clon |
| Targets de juego `rally_game` y `rally_tests_game` (`src/game`, `tests/game`); duraciones de las acciones en `data/game/actions.txt`, que se ajustan sin recompilar | Repositorio | Sí | Vienen con el clon |
| Targets de red `rally_net` y `rally_tests_net` (`src/net`, `tests/net`; 25 casos, ~6 s por los de ENet). Regla: un test de ENet usa `127.0.0.1` y puerto 0 | Repositorio | Sí | Vienen con el clon |
| Dependencias (Jolt, SDL, raylib, doctest) | Se descargan en el primer configure, fijadas por URL y SHA256 en `cmake/Dependencies.cmake` | Sí | `cmake --preset ...` |
| `build/` (compilados, capturas, registros, informes de `--bench-forest`) | Solo local, ignorado por git | No (se regenera) | Volver a compilar. Si quieres conservar un informe o un registro, cópialo a `tests/data/` o a `docs/` |
| Proyecto de Claude "Rally Coop" (diseño y decisiones) | claude.ai, en tu cuenta | Sí | Entrar con la misma cuenta. Nada que instalar |
| Memoria de Claude Code | Local, en tu carpeta de usuario de cada PC | **No** | Lo que deba sobrevivir tiene que estar en `CLAUDE.md` (ver §5) |
| Copias de trabajo de Claude Code (`.claude/worktrees/`) | Local, ignoradas por git | No | No hacen falta: todo lo bueno se fusiona en `master` |
| Ajustes de Windows y del controlador gráfico | El PC | **No** | A mano, con la lista del §6 |
| Toolchain (Visual Studio, CMake, Python, clang-format, Claude Code) | El PC | **No** | §3 |

**Regla de oro:** si algo solo está en tu PC (una nota, un informe, una regla que Claude Code "recuerda"), no existe para el PC nuevo. Lo que importe, al repositorio.

---

## 2. Requisitos del PC de desarrollo

| Componente | Necesario | Notas |
| --- | --- | --- |
| Sistema | Windows 10 u 11 de 64 bits | El juego solo es para Windows |
| Procesador | Cualquier x64 con SSE4.2 | El código no usa AVX (decisión cerrada). Cualquier CPU de los últimos 12 años vale |
| Gráfica | Dedicada con OpenGL 3.3 | Para medir rendimiento con valor: GTX 1060 / RX 580 o similar (los requisitos mínimos del juego) |
| Disco | ~15 GB libres | Visual Studio ~8–10 GB; repositorio + `build/` ~2 GB |
| Cuenta | Claude Pro, Max, Team o Enterprise | Para Claude Code y el proyecto de claude.ai |

---

## 3. Instalación

Instala con **PowerShell como administrador** solo los programas. Todo lo demás (clonar, compilar, Claude Code, git) desde un **PowerShell normal**. Si clonas o compilas como administrador, los archivos quedan a nombre de "Administradores" y git se niega a trabajar después ("dubious ownership").

### 3.1 Programas (PowerShell como administrador)

```powershell
winget install Git.Git
winget install Microsoft.VisualStudio.2022.Community --override "--add Microsoft.VisualStudio.Workload.NativeDesktop --includeRecommended --passive"
winget install Kitware.CMake
winget install Python.Python.3.12
```

- **Visual Studio 2022 Community**, no Build Tools: Build Tools no trae depurador, y desde la fase 2 hace falta. No uses Visual Studio 2026: el generador fijado en los presets es `Visual Studio 17 2022`.
- El **Visual C++ Redistributable** no sirve: solo ejecuta programas, no compila.
- **Python 3** lo necesitan clang-format y ctest: el test `zone_json.python` comprueba el trazado de la zona de pruebas con la biblioteca estándar (sin paquetes). Sin Python, el configure avisa y ese test falla.

### 3.2 Herramientas de usuario (PowerShell normal, ventana nueva)

```powershell
python -m pip install --user clang-format==23.1.2
python -m pip install --user -r tools/telemetry/requirements.txt
irm https://claude.ai/install.ps1 | iex
```

La versión de clang-format está fijada: otra versión formatea distinto y el código ya formateado empezaría a dar diferencias. `requirements.txt` (desde la raíz del repositorio clonado) instala matplotlib para `plot.py` y `compare.py`. Los tests de Python (`telemetry_py.*`, Python 3.12 o posterior) usan el `python` del PATH. Sin matplotlib, el configure avisa y no añade `telemetry_py.plot` ni `telemetry_py.compare`.

### 3.3 Comprobación

Abre **otra ventana nueva** de PowerShell (para que cargue el PATH) y comprueba:

```powershell
git --version
cmake --version          # 3.25 o posterior (en el PC original: 4.4)
python --version         # 3.12 o posterior
clang-format --version   # 23.1.2
claude --version
```

Si `clang-format` no se encuentra, añade al PATH la carpeta `Scripts` de Python de tu usuario (pip indica la ruta al instalar).

### 3.4 Versiones conocidas que funcionan

| Pieza | Versión en el PC original |
| --- | --- |
| Visual Studio 2022 Community | MSVC 14.44 (VS 17.14) |
| Windows SDK | 10.0.26100 |
| CMake | 4.4 |
| clang-format | 23.1.2 |
| Jolt / SDL / raylib / doctest | v5.6.0 / 3.4.16 / 6.0 / v2.5.3 (fijadas en el repositorio) |

---

## 4. Clonar, compilar y comprobar

En **PowerShell normal**:

```powershell
mkdir D:\Proyectos\RallyCoop
cd D:\Proyectos\RallyCoop
git clone https://github.com/LucasTallafet/rally-coop.git Rally
cd Rally
git config user.name "Lucas Tallafet"
git config user.email "<tu correo de GitHub>"

cmake --preset windows-release
cmake --build --preset windows-release
ctest --preset windows-release
```

- La primera vez, git abre el navegador para iniciar sesión en GitHub (Git Credential Manager).
- El primer configure descarga las dependencias (~90 s). El de Debug es igual con `windows-debug`.
- El ejecutable queda en `build\windows-release\src\Release\rally.exe`. Es un solo `.exe` sin DLL.

**Comprobación de una copia de trabajo (desde la tarea P1a):** `tools\ci\comprobar.ps1 [-Debug] [-SinFormato]` hace todo en un solo comando y vale en cualquier copia (`.claude\worktrees\...` incluidas):

- clang-format 23.1.2 sin cambios en el C++ de `src/`, `tests/` y `tools/` (el del PATH o el del paquete de pip);
- `cmake --preset`, `cmake --build --preset` y `ctest --preset` del preset;
- una línea final con los tests, la huella, las reservas de Jolt, el hash de la telemetría y `kSimVersion`. Sale con un código distinto de 0 en el primer paso que falla.

Como mucho **dos compilaciones a la vez en el PC**, con dos mutex con nombre de Windows (`Local\RallyBuild0` y `Local\RallyBuild1`): la tercera espera («esperando plaza…»).
- La plaza de un proceso que murió pasa al siguiente (mutex abandonado).
- Cada orden corre en un Job Object que la mata si muere el PowerShell, con su propio `mspdbsrv` y sin nodos de MSBuild que sobrevivan, para que el final de una compilación no tumbe la de otra copia.
- Con la otra plaza ocupada, compila con 2 procesos.

**Fuentes de las dependencias, una sola vez para todas las copias:** `tools\ci\deps.ps1` las descarga en `RALLY_DEPS_SRC` (por defecto `D:\Proyectos\RallyCoop\deps-src`) comprobando su SHA256, que lee de `cmake/Dependencies.cmake`.
- Con la variable de entorno puesta (`setx RALLY_DEPS_SRC D:\Proyectos\RallyCoop\deps-src`, en una ventana nueva), el configure usa esas fuentes si su sello coincide con el hash; si no, descarga como siempre y lo avisa.
- Cada copia compila igualmente sus dependencias en su propio `build/`.

**Capturas de referencia:** `tools\ci\golden.ps1 [-Regenerar]` saca con `rally.exe --golden` las capturas de `tests/platform/golden/comandos.txt` y las compara byte a byte. Entre ellas, `tramo_salida.png` (`stage_lazadas.rrec`, paso 1200). Solo valen en el mismo PC y sirven para reestructurar sin cambiar el dibujo (detalle en la cabecera de `comandos.txt`); no van en `comprobar.ps1`.

**Comprobación de que el PC nuevo es equivalente:**

1. **Todos los tests en verde**, en Release y en Debug (92 al cierre de la fase 1).
2. **El test de huella (`sim_world: state fingerprint...`) tiene que pasar sin tocar nada.** Comprueba que la simulación da exactamente el mismo resultado que en el PC original.
   - **Si falla en el PC nuevo con el mismo commit, no actualices la huella.** Sería un hallazgo importante: la simulación no da lo mismo en dos PCs distintos. Eso afecta a la fase 9 (clasificatorias), y hay que apuntarlo en `progreso.md` antes de seguir.
3. `rally.exe --fullscreen`: arranca en pantalla completa sin bordes, y el panel F1 muestra como tarjeta gráfica (GL_RENDERER) la **dedicada**, no la integrada.

---

## 5. Claude: proyecto y Claude Code

### 5.1 Proyecto de claude.ai ("Rally Coop")

Es el sitio de las conversaciones de diseño y decisiones. Está en tu cuenta: en otro PC solo hay que entrar en claude.ai. Si alguna vez hubiera que montarlo de cero, los pasos están en `proyecto-claude/LEEME.md` y las instrucciones en `proyecto-claude/instrucciones-del-proyecto.md`.

Documentos que tiene que tener subidos, y mantener al día cuando cambien en el repositorio: `01` a `05`, `progreso.md`, este documento (`07`) y la bitácora (`08`).

Para que el consultor del proyecto pueda leer el repositorio directamente, la conversación tiene que estar vinculada a ese PC desde la app de escritorio de Claude, con acceso a la carpeta del repositorio.

### 5.2 Claude Code

- Se abre en la carpeta del repositorio (`cd D:\Proyectos\RallyCoop\Rally` y `claude`). Lee `CLAUDE.md` en cada sesión, y las reglas de `.claude/rules/simulacion.md` se cargan solas al tocar `src/sim`, `src/gen`, `src/net` o `tests`.
- **Su memoria es local de cada PC.** En el PC original guardó al menos esta regla, que no está en el repositorio: *"antes de borrar archivos en la carpeta del exe (capturas, registros), mirar qué hay y borrar solo lo que haya creado él"*. Hay que pasarla a `CLAUDE.md` (está en la lista de pendientes de la bitácora).

---

## 6. Ajustes del PC que no viajan con git

Revísalos en cada PC nuevo. Todos salieron de problemas reales de la fase 1 (detalle en la bitácora).

| Ajuste | Qué hacer | Por qué |
| --- | --- | --- |
| Cable del monitor | En la gráfica **dedicada**, no en la placa base | Si no, la imagen sale por la integrada |
| Pantallas en Windows | Una sola pantalla activa. Nunca "Duplicar estas pantallas" entre la integrada y la dedicada | Duplicar entre dos gráficas causó tearing fuerte |
| Gráfica que usa el juego | El exe ya pide la dedicada (AMD y NVIDIA). Compruébalo en el panel F1 | Sin eso, OpenGL elegía la Intel, y su controlador ocupa un núcleo entero de la CPU con sincronización vertical |
| Sincronización vertical en el panel del controlador (AMD Adrenalin / panel de NVIDIA) | "Desactivado, a menos que la aplicación especifique" o "Controlado por la aplicación" | Si el controlador la fuerza, se salta la del juego |
| Modo de ventana | Probar y medir siempre en **pantalla completa sin bordes** (F11 o `--fullscreen`) | En ventana, con AMD en Windows 10, hay tearing y ruido de presentación fuera de nuestro control |
| Steam | **Cerrado** al probar mandos | Steam Input reasigna los mandos |
| Mando de PS3 | Instalar el driver **DsHidMini** | Sin él, Windows no lo reconoce. Xbox, PS4, PS5 y Switch Pro no necesitan nada |

---

## 7. Flujo de trabajo

Desde la P1b, el desarrollo va por lotes con agentes: el detalle está en `docs/09-agentes.md`. En resumen:

1. **La copia principal está siempre en la rama `integracion`.** No se programa en ella: es la del director (la sesión de Claude Code con la que hablas) y la del ejecutable de prueba de cada lote.
2. **Lote.** El consultor escribe `mensajes/lote-N.md`. En la sesión del director: `/lote mensajes/lote-N.md`. Los carriles trabajan en `.claude/worktrees/` y el integrador fusiona en `integracion`.
3. **Prueba.** Juegas con `mensajes/lote-N/prueba.md` y llevas los resultados al consultor (o al director, si son respuestas cortas).
4. **Promover**, solo después de jugar: `powershell -ExecutionPolicy Bypass -File D:\Proyectos\RallyCoop\Rally\tools\ci\promover.ps1` (con `-WhatIf`, solo dice lo que haría). Empuja `integracion`, `master` y las ramas del lote. Es el único push que se hace: los agentes no empujan, `pushurl` está en `no-push` y el `pre-push` rechaza cualquier otro push a `master` y cualquier push forzado. Si el script dice que no es un avance rápido, no fuerces nada: díselo al director.

   **Sesiones manuales** (cuando el director o el consultor lo pidan): lánzalas con el rol, por ejemplo `$env:RALLY_SESION = "juego"; claude` en la copia de ese carril. Sin la variable, la sesión principal solo puede escribir en `mensajes/`.
5. **Un lote sin promover como máximo:** hasta que no promuevas un lote, el integrador no fusiona el siguiente.
6. **Sincronizar el proyecto de claude.ai** con los documentos que el integrador diga que han cambiado.
7. **Uso del plan Pro:** el director te pide el porcentaje de `/status` en cada paso grande del lote.
8. **Limpiar las copias de trabajo** cuando estén fusionadas. Lo hace el integrador al cerrar el lote:

```powershell
git worktree list
git worktree remove .claude/worktrees/<carpeta>
git branch -D <rama>
```

Si alguna está bloqueada ("locked" o "en uso por otro proceso"), cierra primero la sesión de Claude Code que la creó y los procesos que la usan, y fuerza:

```powershell
Stop-Process -Name rally, MSBuild, mspdbsrv, VBCSCompiler -ErrorAction SilentlyContinue
git worktree unlock .claude/worktrees/<carpeta>
git worktree remove -f .claude/worktrees/<carpeta>
git worktree prune
```

Si al borrar una copia queda su carpeta vacía «en uso por otro proceso», cierra la sesión de Claude Code que trabajaba en ella y bórrala con `rmdir`.

**Mensajes:** los del consultor y los del lote van a `mensajes/` de la copia principal (local, ignorada por git). Cada carril escribe en `mensajes/` de su copia de trabajo. Los textos largos nunca se pegan en la consola.

---

## 8. Referencia rápida de la demo actual

Válido desde la tarea 2.4b de la fase 2: el coche (`data/cars/mid_awd_turbo.car`) en la zona de pruebas; K cambia al recinto de la fase 1. Los botones del mando van por posición, sin teclas de depuración. En pantalla, siempre, el indicador mínimo (velocidad, marcha, rpm, presión del turbo, modo de la caja y la configuración del coche, salvo a ciegas o con `--hide-config`; en la zona, la vuelta en curso y la mejor; a ciegas, «Prueba k/15») y «H: ayuda»; H enseña la ayuda de teclas, F3 el panel de depuración, F1 el rendimiento y T las gráficas, cada uno en su sitio fijo; mientras la ayuda está abierta, F3, F1 y T no se dibujan (desde la 2.5b la ayuda ocupa su sitio). La ayuda de dirección (F6, desactivada por defecto hasta la 2.10), la caja automática o secuencial (F2, automática por defecto; desde la 2.6) y la dirección con teclado o ratón (F7; con ratón, X o el botón central recentran y el indicador mínimo enseña el volante; con teclado, el ratón (cursor capturado, como con la dirección por ratón) mira con la cabeza y el botón central la vuelve al frente; el stick derecho del mando mira siempre, solo con la ventana con el foco, o siempre con dos papeles (lote 9)) se guardan en `ajustes.txt`, igual que el asiento (Re Pág / Av Pág, Inicio / Fin, Insert / Supr), que se guarda junto al exe; si ese archivo tiene una línea mal escrita, se avisa en pantalla con su número y se usa el valor por defecto. Desde la 2.7, en la vista del ojo se ven el interior provisional, la cabeza que se mueve con el coche (F9, activada por defecto) y suena el coche (F4: volumen 100, 70, 40 y 0 %); los dos se guardan también en `ajustes.txt`. Desde la 2.8, los números 4 / 5 bajan y suben la sensibilidad del stick (50–150 %, de 10 en 10; se guarda en `ajustes.txt` como `sensibilidad_direccion`). Desde la 2.8, las teclas 1, 2 y 3 cambian el ABS (sí / no), el control de tracción (no / bajo / alto) y la dureza de la suspensión (blanda / media / dura): reconstruyen el mundo y empiezan otra grabación, y se guardan en `ajustes.txt` con las claves `abs` (1 o 0; desactivado por defecto desde el lote 3), `control_traccion` (`no`, `bajo` o `alto`) y `suspension` (`blanda`, `media` o `dura`). `data/game/actions.txt` se busca desde la carpeta del exe hacia arriba, como el coche; su texto va en la cabecera de cada grabación. La tecla 6 (depuración) cambia el sonido del deslizamiento entre el nuevo y el de la 2.7 (A/B del lote 3; empieza siempre en el nuevo; no se guarda ni va en la grabación). En la ventana del copiloto, T (o el botón Norte del mando) guarda la tablet o la saca, y otra pulsación durante la acción la cancela; el anillo de progreso del conductor sale centrado, algo por debajo del centro, también con la ayuda abierta, encima de ella; el del copiloto sale en el sitio de la tablet, que mientras está guardada no dibuja mapa ni diales. La ayuda (H) va por páginas: H pasa a la siguiente y, tras la última, la oculta. F1 enseña además la CPU del hilo de audio, su llamada más larga y los cortes.

Las tablas de teclas salen de las tablas de cada componente (`src/platform/drive_keys.cpp`, `window_keys.cpp` y las de las partes de la demo, `demo_*_keys.cpp`), que `src/platform/key_tables.cpp` junta por bloques y por su `order`: es la misma tabla que usa el juego y la ayuda en pantalla. El test `keys: docs/teclas.md matches the generated table` comprueba que coinciden, y `keys: no key is repeated within a context` que ninguna tecla se repite entre tablas. Para cambiarlas, se cambia la tabla del componente y se copia en `docs/teclas.md` lo que imprime ese test al fallar.

La tabla de teclas está en `docs/teclas.md`.

Recolocar se mantiene 0,4 s (anillo). 1, 2, 3, 8, 9, F2, F5, F6, F8, G, U, Y, K, M, O y Retroceso solo con el coche parado (< 2 km/h) o en pausa; si no, sale el mensaje «Para cambiarlo, para el coche o pausa (P)». F (solo en el modo tramo) enciende o apaga el copiloto bot de las notas; al encenderlo se vacía la cola, y un mensaje fijo dice si está activo o en espera (copiloto conectado). Monitor / 30 fps está en F10. Mando del conductor: Start = pausa, Back = cámara. Mando del copiloto: Este = orientación del mapa, L3 = cursor por defecto, R3 = cámara; Inicio también lleva el cursor al valor por defecto. La ayuda se abre con H o con `<>` (la tecla ISO de al lado de la Z; no existe en teclados ANSI).

| Opción de arranque | Qué hace |
| --- | --- |
| `--car <archivo>` | Coche que se carga (por defecto, `data/cars/mid_awd_turbo.car`); se resuelve como `--tramo` (tal cual si existe; si no, desde la carpeta del exe hacia arriba) y el mensaje de error dice la ruta buscada, la carpeta actual y la carpeta del exe; F5 relee ese archivo |
| `--perfiles <carpeta>` | Perfiles de prueba: cada `.txt` de la carpeta (por orden de nombre) es una configuración completa (coche, mundo, tramo, ayudas, suspensión, caja, sensibilidad…) escrita por el consultor. Al arrancar se aplica el primero; **8** pasa al anterior y **9** al siguiente, en bucle, solo con el coche parado (< 2 km/h) o en pausa. Aplicar un perfil deja el juego como si se hubieran pulsado sus teclas, con una sola reconstrucción y una sola grabación. Unos segundos en grande «Perfil k/N: nombre» y qué mirar, y después un indicador fijo (con «*» si se ha cambiado algo a mano). Cada grabación queda apuntada en `grabaciones/perfiles.csv` (junto a las grabaciones: fecha, archivo `.rrec`, perfil, nombre, modificado). Lo que fija un perfil no se guarda en `ajustes.txt` (guarda los valores de base). La carpeta, `--car` y las claves `coche` y `tramo` se resuelven como `--tramo`. Sin efecto en el modo a ciegas ni con `--bench-*`. Formato de un perfil: `clave = valor`, `#` comentario; claves `nombre` (obligatoria), `mirar`, `coche`, `mundo` (`zona`/`tramo`/`recinto`), `tramo`, `irregularidad`, `carretera`, `salida`, `abs`, `control_traccion`, `suspension`, `caja`, `ayuda_direccion`, `sensibilidad` (múltiplos de 10, 50 a 150), `bot_copiloto`. Una clave que falta deja ese valor como esté; `tramo`, `irregularidad` y `bot_copiloto` exigen `mundo = tramo`; `carretera` y `salida`, `mundo = zona` |
| `--fullscreen` | Arranca en pantalla completa sin bordes |
| `--frame-log` | Graba el registro por fotograma desde el inicio |
| `--bench-forest` | Mide los cuatro modos del bosque en el recinto a 1920×1080 sin sincronización vertical, escribe `rendimiento_NNN.txt` junto al exe y se cierra |
| `--bench-zone` | Mide la CPU del dibujo del suelo de la zona en pantalla completa sin bordes, con la cámara por la pista ciega a 100 km/h (3 s de calentamiento y 20 s de medida); escribe `rendimiento_zona_NNN.txt` junto al exe y se cierra |
| `--bench-road` | Lo mismo con la cámara por la carretera de prueba (con sus árboles), de la entrada a la frenada; escribe `rendimiento_carretera_NNN.txt` |
| `--bench-stage` | Lazadas de s = −5 m a la meta a 60 km/h, o a `--bench-speed`, y, en la misma ejecución, la carretera de referencia; escribe `rendimiento_tramo_NNN.txt` junto al exe |
| `--bench-speed <km/h>` | Velocidad del recorrido de `--bench-stage` (por defecto 60) |
| `--stage-shot <x> <y> <z> <rumbo°> <cabeceo°> <salida.png> [--stage-layers <máscara>]` | Diagnóstico del dibujo: una captura de lazadas desde un ojo fijo del mundo (rumbo 0 = norte, −z), sin simular el coche, y se cierra. Máscara de capas: 2 núcleo, 4 baldosas, 8 líneas (por defecto, todas). Con `--tramo <archivo>` captura ese tramo (por `resolve_data_arg`); la malla cercana de la parte B se construye entera antes de la captura. El «antes» de una captura se saca con una copia del tramo sin las líneas `band`, `bumps`, `ruts` y `washboard` |
| `--tramo <archivo .stage>` | Arranca en el modo tramo con ese archivo; sin él, K carga `data/stages/lazadas.stage`. Tramos del repositorio: `data/stages/lazadas_irregular.stage` (el de siempre), `data/stages/lazadas.stage` y `data/stages/sierra.stage` (3,8 km de montaña, lote 8). La ruta se busca en el directorio actual y, si no está, desde la carpeta del exe hacia arriba (hasta 8 niveles); vale también para `--bench-stage` |
| `--hide-config` | La pantalla no dice qué configuración del coche se lleva (F8 sigue cambiándola): bloque C del protocolo de la 2.10 |
| `--blind-seed <n>` | Semilla de la serie de 15 pruebas a ciegas (M); por defecto, 1 |
| `--copiloto [dirección[:puerto]] [--ventana <ancho>x<alto>]` | La dirección es una IPv4 (`100.101.102.103`) o un nombre (`pc-lucas`, `pc-lucas.tail1234.ts.net`), con el puerto opcional tras `:`. Si no conecta en 5 s sale una pista (con el host en este PC, «¿está abierto el juego que conduce?»; con otro, la dirección, el puerto, el cortafuegos y `--abierto`). Abre la segunda instancia, el copiloto (ventana de 640 × 360 siempre encima por defecto; `--ventana` la pide de 640×360 a 3840×2160, solo vale con `--copiloto` y no se guarda en `ajustes.txt`). La tablet (mapa, perfil, cinta y cursor, lote 6) se dibuja abajo y centrada: O cambia la orientación del mapa, ↑/↓ o la cruceta mueven el cursor y Espacio mantenido con el clic lo coloca en el mapa; F1 enseña «CPU tablet». Se conecta al host en la dirección dada (por defecto 127.0.0.1:29470). Copiloto: P (Sur en el mando) mantenida abre el dial de peligros (1–8, stick, o clic izquierdo sobre su rueda); S, el secundario con 1–3 (se cierra, se abre, larga); D, el contador (0 = «y»). F y Back quedan libres en el copiloto; no hay rueda de distancias. Su tecla Z cambia la red simulada (no / media / mala) y solo existe en el copiloto. Arranca en la cámara del asiento derecho (mirada al frente); el stick derecho o el ratón giran la cabeza (el salpicadero, a unos 50° a la izquierda; botón central, al frente; con el foco, o siempre con el conductor en el mismo PC; el ratón captura el cursor con el foco y Alt+Tab lo suelta); Tab cambia asiento / persecución / toda la zona. Lee `ajustes.txt` al arrancar (solo `bufer_red_ms`: `auto`, por defecto, o un número de 60 a 150 ms, el búfer de interpolación del coche en la ventana del copiloto; fuera de rango se acota y avisa) y no lo escribe; el host reescribe el archivo con lo que cargó, así que `bufer_red_ms` se cambia con los dos juegos cerrados. El juego normal hace de host al arrancar (no con `--golden` ni `--bench-*`); la «CPU red» de F1 y las líneas de red de F3 del juego (copiloto local o remoto, RTT y su variación) solo salen con un copiloto conectado, salvo «red: escucha en todas las interfaces, puerto N» con `--abierto`. En el copiloto, F3 enseña el RTT y su variación (desviación media suavizada de ENet), σ y el retraso medio de la llegada (sobre el paquete más rápido: no es latencia), la pérdida en 5 s y el búfer en uso, su objetivo y su modo; con la red simulada (Z) el RTT sigue en 1 ms porque solo se retienen los estados |
| `--abierto` | El juego que conduce escucha en todas las interfaces, no solo en 127.0.0.1 (jugar desde otra casa, p. ej. con Tailscale). Enseña «red: puerto 29470, escuchando en todas las interfaces» al arrancar y, en F3, «red: escucha en todas las interfaces, puerto 29470» aunque no haya copiloto. No vale con `--copiloto`. Windows pregunta por el cortafuegos la primera vez (aceptar en red privada). Probar `--abierto` en el mismo PC con la IP de Tailscale propia cuenta como remoto en los dos lados: cada ventana lee su mando solo con el foco |
| `--mando <n>` | Elige el mando de esta ventana por su posición (desde 1) en el orden de las rutas de SDL, la que enseña el overlay (F3 y un mensaje al cambiar). Vale con o sin --copiloto. Para intercambiar los mandos hace falta la opción en las dos ventanas (los procesos no se hablan). Con dos ventanas en un PC, sin la opción: el conductor el 1 y el copiloto el 2. Prueba con Steam cerrado (Steam Input reasigna los mandos). |
| `--bot-copiloto` | El copiloto bot canta las notas del tramo desde el arranque (solo en el modo tramo; la tecla F lo enciende y lo apaga). Con un copiloto conectado no canta y la pantalla lo dice. No se guarda en `ajustes.txt` |

**Marcas del conductor.** Con el coche en marcha (o en pausa), Intro en el teclado o el botón Este del mando (B Xbox, Círculo PlayStation, A Switch Pro) apunta «aquí pasó algo raro» y sigues conduciendo. Cada pulsación añade una fila a `grabaciones/<grabación>-marcas.csv`, junto al `.rrec` con el mismo nombre base, y se ve «marca N» un segundo con un pitido corto. El archivo es un CSV con `# format=1` en la primera línea y las columnas `paso,s,t,kmh,perfil,numero`: `paso` es el último paso de simulación completo (el mismo número que la columna `step` de `rally_replay run --telemetry`: 1 tras el primero), `s` y `t` son la posición en el tramo (vacías en la zona y en el recinto), `kmh` la velocidad, `perfil` el nombre del perfil de prueba activo (vacío sin `--perfiles`) y `numero` la cuenta de la grabación (1, 2, 3...). Una grabación nueva (reiniciar, cambiar de perfil o de ajuste que reconstruye el mundo) empieza otro archivo con el contador en 1; sin marcas no se crea archivo, y justo tras reconstruir (sin pasos) no se puede marcar. Para ir a una marca: `rally_replay run <grabación>.rrec --telemetry <csv>` y buscar la fila con `step` = `paso`. Con el mando, la marca llega un fotograma tarde (unos 4 pasos a 60 fps): es lo que ya pasa con la pausa. No entra en la grabación ni en la simulación, y no vale en la ventana del copiloto ni con `--golden`.

Las grabaciones de cada pasada quedan en `grabaciones/AAAAMMDD-HHMMSS.rrec` junto al exe y el overlay muestra el archivo y los pasos. Se repiten con la herramienta de consola `build/<preset>/tools/replay/<Config>/rally_replay.exe`: 
- `info <archivo>`: cabecera y pie; dice, entre otras cosas, la superficie real de la pista ciega y las ayudas de la descripción del mundo (dirección, caja, ABS, control de tracción y suspensión). Con formato 7, además, los nombres de las acciones, el número de eventos con los 10 primeros (paso, jugador, tipo, acción) y el hash de la línea de tiempo.
- `run <archivo>`: «hash OK» o el primer problema, y la mejor vuelta cronometrada; con tramo, también la pasada repetida (`pasada: m:ss,cc (N pasos), R recolocaciones, A atajos`). Un tramo cambiado es un aviso, no un FALLO.
- `run <archivo> --telemetry <salida.csv>`: CSV por paso; columnas en `tools/telemetry/columns.md`.
- `run <archivo> --car <coche.car>` repite una grabación con el coche indicado y conserva el archivo original. Admite `--telemetry <salida.csv>` y `--bench N`. Imprime la ruta del coche, el hash y un aviso de que el hash no es comparable. Código 0 si se pudo repetir y 2 ante un error de uso o de archivo, también si la grabación no lleva coche. En Windows, una ruta con tilde puede fallar por la codificación de los argumentos.
- `run` repite también las acciones del formato 7 y compara el hash de su línea de tiempo; el CSV de telemetría lleva 139 columnas (las seis últimas, del tramo: `stage`, `stage_s`, `stage_t`, `stage_on_road`, `stage_resets`, `stage_shortcuts`). Para generar la grabación de formato 7 de los tests: `RALLY_WRITE_ACTIONS_REC=<ruta> rally_tests_io -tc="actions_recording: a session*"`. Para regenerar la grabación del tramo: `RALLY_WRITE_STAGE_REC=<ruta> rally_tests_io -tc="stage_v8: write the lazadas*"` (en Release; reescribe `tests/data/recordings/stage_lazadas.rrec`; la regenera el carril sim cuando cambia el suelo, y ningún test de otro carril copia sus cifras, lote 6).
- La versión del formato del CSV (`kTelemetryFormatVersion`, la línea `# format=2`) sube solo si cambia el significado o el orden de una columna que ya existe. Las columnas nuevas no la suben: se leen por su nombre, y `kExpectedCsvHash` fija el formato entero.
- `run <archivo> --bench N`: ms por paso, sin y con la captura de la telemetría, alternando las dos en cada repetición, con los 5 pasos más lentos (repetición y paso). Si los pasos más lentos cambian de una repetición a otra, son ruido del sistema y no de la simulación.
- `run tests/data/recordings/bench_lap.rrec --bench 10`: la medida de referencia del coste por paso (120 s del coche congelado en la zona; presupuesto ≤ 0,5 ms de media en Release).
- `rewrite <archivo>`: solo para grabaciones sintéticas de tests.
- Para reescribir el pie de `tests/data/recordings` sin cambiar el formato cuando cambia la física: `RALLY_REWRITE_RECORDINGS=<ruta absoluta de tests/data/recordings> rally_tests_io -tc="rewrite_recordings: tool*"` (Release). Reescribe en su sitio las que no dan su pie (versión de la simulación distinta o cualquier campo del pie), con su formato y su cabecera, y dice cuáles. Nunca escribe en `docs/manejo/`. Antes, `RALLY_WRITE_STAGE_REC` para `stage_lazadas`.
- `synth <salida.rrec> --car <archivo.car>`: genera `bench_lap.rrec` (120 s de entradas sintéticas deterministas en la zona).
- `zone --json <archivo> [--blind <superficie>]`: trazado de la zona de pruebas para los scripts de Python.
- `columns --md [<archivo>]`: la tabla de columnas.

Scripts en `tools/telemetry` (ver su `README.md`):
- `plot.py <csv> <columnas...>`: curvas frente al tiempo.
- `compare.py <a.csv> <b.csv> <columnas...>`: dos grabaciones superpuestas.
- `drift_check.py <csv> <zona.json>`: la prueba de derrape.

### Analizador de tramos reales

`tools/stages/` (Python 3.12+, solo biblioteca estándar; los tests son `stages_py.*` en ctest). `python tools/stages/analyze.py trazo.gpx --out salida/` escribe un JSON, un CSV con la lista de cambios de dirección (s, ángulo, radio mínimo: el guion para un `.stage` a mano) y `informe.md` con la tabla comparativa. `python tools/stages/download.py --name X --start lat,lon --end lat,lon [--ref CO-3314] [--elevation] --out X.gpx` baja la carretera de OpenStreetMap (Overpass) y alturas de Open-Meteo; necesita red y los datos llevan atribución ODbL. `measure.py` mide la precisión con el caso sintético. No da irregularidad, ancho ni peralte. Los resultados de Medina Azahara están en `tools/stages/datos/`.

**Banco regional.** Con Python 3.12 o posterior, desde la raíz, `python -B tools/stages/bank.py --check` compara sin red y sin escribir los tres productos con lo que se obtiene de las fichas versionadas. Sin `--check` se regeneran `montana.pace`, `bank.json` e `informe.md` en `tools/stages/datos/`. La compilación no requiere volver a seleccionar ni medir carreteras. [Instrucciones para aportar una traza y rehacer la selección](../tools/stages/README.md).

### 8.1 Jugar a distancia con Tailscale

1. En los dos PC: instalar Tailscale (tailscale.com/download) y entrar con la misma cuenta.
2. En el PC que conduce (el host): `tailscale ip -4` (da una dirección `100.x.y.z`) y `rally.exe --abierto`. Arrancan el juego y, en pantalla, «red: puerto 29470, escuchando en todas las interfaces».
3. Cortafuegos de Windows: la primera vez pregunta; aceptar en red privada. Si no pregunta o bloquea, PowerShell como administrador: `New-NetFirewallRule -DisplayName "Rally Coop" -Direction Inbound -Protocol UDP -LocalPort 29470 -RemoteAddress 100.64.0.0/10 -Action Allow` (solo desde Tailscale).
   - Si alguien pulsó «Cancelar» o denegó en la ventana del cortafuegos, Windows creó una regla de **bloqueo** para `rally.exe`, y el bloqueo manda sobre la regla de entrada UDP 29470. Se ve y se quita en «Windows Defender Firewall con seguridad avanzada» > «Reglas de entrada» (busca `rally.exe`).
   - Cada ruta de `rally.exe` (cada copia de trabajo) pregunta otra vez.
4. En el otro PC: `rally.exe --copiloto <dirección o nombre>`, por ejemplo `rally.exe --copiloto 100.101.102.103` o `rally.exe --copiloto pc-lucas`. Con un nombre que no existe, la ventana puede quedarse unos segundos sin responder antes de decir «no se puede conectar»; si no conecta en 5 s sale la pista de qué comprobar.
5. Qué mirar en F3 (las dos ventanas): RTT y su variación; en el copiloto, σ de la llegada (la variación que sufre la imagen), pérdida en 5 s y el búfer en uso. Si σ pasa de 30 ms o la pérdida del 2 % seis segundos seguidos, el copiloto enseña «red inestable» en su indicador.
6. `bufer_red_ms` (en `ajustes.txt` junto al `.exe` del copiloto, `auto` o de 60 a 150): se cambia con los dos juegos cerrados.
7. Para cambiar los papeles entre pasadas, se cierran los dos juegos y se abren al revés (el cambio de host en marcha es de la fase 5).

---

## 9. Lista de comprobación del PC nuevo

- [ ] Programas instalados y versiones comprobadas (§3)
- [ ] Repositorio clonado **sin** permisos de administrador
- [ ] Configure, build y ctest en Release y Debug, todo en verde
- [ ] El test de huella pasa sin tocar nada
- [ ] El exe usa la gráfica dedicada (panel F1)
- [ ] Una sola pantalla activa; sincronización vertical en manos de la aplicación
- [ ] Pantalla completa sin bordes sin tearing ni tirones (Tab, conducir, F1 con la gráfica de fotogramas)
- [ ] Claude Code abre el repositorio y lee `CLAUDE.md`
- [ ] Proyecto de claude.ai accesible con los documentos al día

## 10. Fuzzing (lote 11)

- Configurar y compilar solo con `--target`, nunca la compilación completa (arrastraría `rally.exe`, raylib y SDL con ASan): `cmake --preset windows-fuzz` y `cmake --build --preset windows-fuzz --target fuzz_net_messages fuzz_rrec`. Salida en `build/windows-fuzz/tests/net/Release/` y `build/windows-fuzz/tests/io/Release/`.
- MSVC solo trae ASan dinámico: el exe necesita `clang_rt.asan_dynamic-x86_64.dll`; CMake lo copia junto al exe (de la carpeta del compilador). Sin él, el exe falla al arrancar con 0xC0000135. Solo afecta a estos exes.
- Lanzar un solo proceso por objetivo (sin `-jobs`, `-workers` ni `-fork`), con las carpetas de trabajo y de resultados en el árbol de compilación ignorado por Git, separadas de los corpus versionados: `mkdir build/windows-fuzz/fuzz-work/rrec build/windows-fuzz/fuzz-art` y, desde la carpeta del exe, `fuzz_rrec.exe ../../../fuzz-work/rrec <repo>/tests/io/fuzz/corpus -max_total_time=900 -timeout=30 -artifact_prefix=../../../fuzz-art/`. Igual para `fuzz_net_messages.exe` con `fuzz-work/net`, `tests/net/fuzz/corpus`, `-timeout=10` y `-max_len=16384` (el mensaje de mundo de `lazadas` son 13 474 B; el límite por defecto, 4096, no lo alcanza).
- Corpus: `tests/net/fuzz/corpus/` y `tests/io/fuzz/corpus/` (`valid_*` y, si hay caídas arregladas, `crash_*`; marcados `binary` en `.gitattributes`). Al guardado solo entran reproductores de caídas, minimizados con `-minimize_crash=1`. Las semillas de red se regeneran con `RALLY_WRITE_FUZZ_NET_CORPUS=<carpeta>` y `rally_tests_net -tc="fuzz_seeds_net: write*"`. `valid_world_lazadas.bin` es el mensaje de mundo de `lazadas` con el coche de referencia (se genera con el mismo `RALLY_WRITE_FUZZ_NET_CORPUS`); los tests `fuzz_seeds_*` pasan cada semilla por `LLVMFuzzerTestOneInput`, el punto de entrada real de libFuzzer, y miran el resultado con `fuzz::last_result()`.
- `ctest --preset windows-fuzz` (filtro `^fuzz_`) pasa el corpus por los objetivos con ASan y `-runs=0`; en `windows-release` y `windows-debug`, `fuzz_corpus.net` y `fuzz_corpus.rrec` lo pasan por un pasador simple.
