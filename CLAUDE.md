# Rally Coop

Juego de rally cooperativo en 3D para 2 jugadores en 2 PCs: uno conduce en primera persona, con conducción del estilo de DiRT Rally, y el otro canta las curvas desde una tablet. Arte 3D poligonal, estilizado y expresivo, con paisajes de identidad propia (`docs/agentes/direccion-artistica.md`). Motor propio en C++20 con raylib (backend SDL), Jolt Physics y ENet. Solo Windows 10/11 de 64 bits. Proyecto personal de Lucas; la calidad es lo primero.

## Documentos de referencia

Léelos cuando la tarea toque su tema; no los cargues todos por defecto.

- `docs/01-diseno-de-juego.md`: qué es el juego y cómo se juega.
- `docs/02-arquitectura.md`: módulos, física, red, render, generador.
- `docs/03-requisitos.md`: requisitos mínimos y presupuestos de rendimiento.
- `docs/04-plan-de-fases.md`: fases, contenido y criterio de terminado de cada una.
- `docs/05-decisiones.md`: decisiones cerradas y provisionales. Manda sobre cualquier otro documento si hay contradicción.
- `docs/progreso.md`: fase actual, horas y hallazgos.
- `docs/07-entorno-y-portabilidad.md`: montar el entorno en otro PC y comprobar que da los mismos resultados.
- `docs/08-bitacora-de-desarrollo.md`: el porqué de las decisiones, problemas encontrados y esperados, ideas de futuro.
- `docs/09-agentes.md` explica la cola de trabajo, los roles, los carriles, las rutas y el ciclo. `docs/plan/cola.md` contiene los objetivos autorizados por el consultor, y `docs/plan/` los diseños de cada épica. `docs/agentes/criterios-revision.md` recoge lo que comprueban los revisores.
- `docs/agentes/direccion-artistica.md`: qué aspecto buscamos, con dos imágenes de referencia. Léelo antes de cualquier tarea que se vea.
- `docs/agentes/criterio-de-lucas.md`: lo que Lucas quiere del juego y lo que los agentes deciden solos (colores, valores por defecto, textos).
- `docs/prompts/fase-2/`: un prompt por tarea de la fase 2 y reglas comunes (`comun.md`).

## Cómo trabajamos

- El director trabaja en la copia principal, en `integracion`. Con `/lote` toma el siguiente trabajo listo de la cola y divide la épica de acuerdo con el diseño y los contratos del consultor. El lote queda como registro semanal o por hito. El director no programa.
- `revisor-diseno` revisa la división antes de abrir carriles, cada tarea antes del plan y cada plan antes de programar. Una interfaz nueva entre carriles, un formato o un hash de referencia que falte en el diseño pasa antes por el consultor.
- Una tarea se programa en un solo sitio, Claude o Codex, en su copia y solo en sus rutas. Hasta el 2027-01-15, Codex es el segundo carril fijo para herramientas y plataforma y hace siempre la revisión R antes de fusionar física, red o geometría. No hace fuzzing.
- Cada tarea termina con Release y Debug en verde (`tools/ci/comprobar.ps1`), fragmento en `docs/progreso/<tarea>.md` (las horas las pongo yo) y commit en su rama. Se mantienen el verificador independiente y el revisor de determinismo cuando corresponde.
- Los carriles proponen en el fragmento las ediciones de `docs/02`, `07` y `08` que aplica el integrador. `docs/01`, `03`, `04`, `05`, `09`, `docs/plan/`, `docs/agentes/`, `docs/prompts/` y `CLAUDE.md` solo cambian por mensaje del consultor. Los cambios de `.claude/`, `tools/ci/` y `tests/ci/` siguen las reglas de `09` §4. Solo una sesión manual con `RALLY_SESION=libre` aplica el mensaje de barreras del consultor.
- `05` manda. El revisor resuelve lo técnico menor conforme a `05` y `02`. El carril lo registra como «decisión técnica» para revisión al cierre. Ante un choque con `05`, una cuestión de alcance o un contrato o formato no previsto, el director aparca la tarea con su pregunta y sigue con otra lista (`09` §3). Dos tropiezos en el mismo sitio implican aparcar sin un tercer intento.
- El director deja las preguntas en `mensajes/preguntas/` de la principal y comprueba `mensajes/respuestas/` al terminar cada paso. El consultor contesta allí en bloque. Se retoma el trabajo con respuesta.
- Juego por hitos con A/B en `pruebas/<nombre>/rally.exe`, congelado con `tools/ci/congelar.ps1`. La integración puede avanzar entre tanto. **Solo yo promuevo a `master`, con `tools/ci/promover.ps1 -Prueba <nombre>`. Ningún agente empuja.**
- Si una prueba cambia una decisión provisional, propón la edición de `docs/05-decisiones.md` con fecha y motivo.
- Regla de alcance: implementa solo lo que pide la fase actual. Nada genérico "por si acaso". Lo marcado [post-1.0] no se toca hasta su fase.
- Yo valoro el manejo, el aspecto y la diversión jugando. Tú compruebas todo lo que se pueda comprobar con tests.
- El director registra en `mensajes/lote-<N>/estado.md` el inicio y el fin de cada paso y el motivo de cada espera. Al cerrar el bloque o agotar el uso escribe `mensajes/informe-<fecha>.md` (`09` §5). Los informes de cada carril quedan en `mensajes/` de su copia.

## Idioma y estilo

- Todo lo que escribas para mí, en el chat (también entre pasos y en el resumen final) y en los archivos de `mensajes/`: español. Documentos y comentarios del código: español.
- Identificadores, nombres de archivo de código y mensajes de commit: inglés.
- C++20. Sin excepciones ni reservas de memoria dentro del paso de simulación.
- Formato con `.clang-format` del repositorio, con clang-format 23.1.2 fijado (`python -m pip install --user clang-format==23.1.2`). Comprobar: `clang-format --dry-run --Werror` sobre `src/` y `tests/`.
- Unidades SI en toda la simulación: metros, segundos, radianes, kilogramos. Velocidades en m/s internamente; km/h solo en la interfaz.

## Compilar y probar

**Mientras Lucas juega no se compila nada**, ni en la principal ni en las copias de trabajo. La cola continúa con lo que pueda hacerse sin compilar.

Requisitos: Visual Studio 2022 con "Desarrollo para el escritorio con C++" (MSVC ≥ 19.30) y CMake ≥ 3.29 en el PATH (el ctest de Debug usa `--exclude-from-file`). Funciona desde cualquier terminal, sin Developer PowerShell (generador "Visual Studio 17 2022"). El primer configure descarga las dependencias (unos 90 s).

```
cmake --preset windows-release
cmake --build --preset windows-release
ctest --preset windows-release
```

- Debug: los mismos comandos con `windows-debug`. Salidas en `build/<preset>/`; ejecutable en `build/windows-release/src/Release/rally.exe`.
- Dependencias en `cmake/Dependencies.cmake`, fijadas por URL y SHA256: Jolt v5.6.0, SDL 3.4.16 (estática), raylib 6.0 (backend SDL), doctest v2.5.3 y ENet 1.3.18. Runtime estático `/MT`: un solo `.exe` sin DLL.
- Objetivo SSE4.2: sin AVX, LZCNT, TZCNT, F16C ni FMA en Jolt y sin `/arch` en nuestro código.
- Targets: `rally_sim` (src/sim, enlaza Jolt y nunca raylib), `rally_platform` (src/platform, raylib), `rally` (ejecutable), `rally_loop` (src/platform, reloj de paso fijo, interpolación, forma de la entrada, tabla de teclas, diseño de la pantalla y ajustes del jugador, sin raylib ni SDL), `rally_io` (src/io, grabaciones y archivos, sin raylib ni SDL), `rally_game` (src/game, acciones), `rally_net` (src/net, ENet, sin raylib ni SDL), `rally_tests_sim`, `rally_tests_platform`, `rally_tests_io`, `rally_tests_game` y `rally_tests_net` (doctest, uno por carril en `tests/<carril>/`).
- `src/net`: ningún encabezado público incluye `enet.h` ni `<windows.h>` (chocan con raylib y con `std::min`/`std::max`); ENet solo en sus `.cpp`, con `NOMINMAX` y `WIN32_LEAN_AND_MEAN`. La red no lee el reloj: el tiempo le llega como argumento.
- El configure falla si un target nuestro define `JPH_*` (llegan solo de Jolt), si lo que compila simulación usa `/fp:fast` o `/fp:contract`, si algo usa `/arch:AVX*` o si la simulación o los tests enlazan raylib o SDL (`cmake/CheckBuildRules.cmake`). `src/sim/fp_guard.h` hace lo mismo con `#error`.
- `cmake/CheckSimRules.cmake` (test `sim_rules.*` en ctest) revisa src/sim, src/gen, src/net y src/game: matemática fuera de `rmath`, `<random>`, `rand()` y `unordered_*` en las cuatro, y el reloj en sim, gen y game (la red recibe el tiempo como argumento). Excepción por línea: `// rmath-allow: <motivo>`.
- Nombres de test sin corchetes ni `;`: rompen el descubrimiento de doctest en CMake.
- Todo test debe poder correr sin ventana ni mando.
- Antes de dar una tarea por terminada, compila en Release y pasa todos los tests.
- Rutina de compilar y probar (la usan los agentes y la lee el modo automático de Claude Code): en la copia principal y en las copias de `.claude/worktrees/`, `powershell -ExecutionPolicy Bypass -File tools/ci/comprobar.ps1` (también con `-Debug`), `golden.ps1`, `propiedad.ps1 <rama>`, `cmake`, `ctest`, `clang-format`, `rally_replay` y los commits en las ramas `lote-*/` e `integracion` son el trabajo normal del proyecto. Nadie empuja: solo Lucas, con `promover.ps1`.
- El exe pide la gráfica dedicada (AMD/NVIDIA); en PCs con gráfica integrada, comprobar en pantalla qué gráfica se usa.
- Mandos: Xbox, PS4, PS5 y Switch Pro, sin driver. El PS3 en Windows necesita el driver DsHidMini (no es trabajo de código). Probar con Steam cerrado: Steam Input reasigna los mandos. El overlay muestra el nombre y el tipo del mando activo.

## Reglas de la simulación (críticas)

La simulación tiene que dar exactamente el mismo resultado con las mismas entradas. Vale para todo lo que hay en `src/sim/` y `src/gen/`; el detalle está en `.claude/rules/simulacion.md`.

- Física a 240 Hz fijos; el render interpola, nunca simula.
- Nada se añade ni se quita de Jolt durante una pasada.
- Matemática solo a través de `rmath`; aleatorios solo con el PCG propio.
- Nada de la simulación lee el reloj, el número de fotograma ni datos del render o del audio.
- Sin `/fp:fast` ni contracción FMA.
- Si un cambio puede alterar el resultado de una simulación, ejecuta el test de reproducibilidad y dilo en el resumen.
- Si el test de huella falla por un cambio intencionado, actualiza la huella y dilo en el mensaje del commit.

## Estructura

- `src/platform/`: bucle, render, audio, entrada.
- `src/sim/`: coche, tramo, seguimiento (`s`, `t`), `rmath`.
- `src/gen/`: generador y validador.
- `src/game/`: sesión, copiloto, conductor, acciones, puntuación.
- `src/net/`: red y cambio de host.
- `tests/`, `tools/` (analizador en Python, visor de semillas), `data/` (perfiles, duraciones de acciones, tramos a mano).

## Cosas que no hacer

- No añadir dependencias nuevas sin preguntarme.
- No usar `<random>` ni el reloj del sistema en la simulación.
- No dibujar las notas del copiloto en la tablet: solo van en el panel del salpicadero.
- No hacer que el juego corrija, filtre o una las notas del copiloto.
- No añadir texturas fotográficas. Y no simplificar nada «por estilo»: el detalle lo deciden lo que aporta en pantalla y el coste medido (`docs/agentes/direccion-artistica.md`). Un límite de una pieza provisional no se hereda.
- No reabrir el motor de física ni el motor gráfico: son decisiones cerradas.
- No borrar archivos de la carpeta del exe (capturas, registros, informes) sin listarla antes; borrar solo lo creado en la sesión.
