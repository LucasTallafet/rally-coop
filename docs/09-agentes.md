# Rally Coop — Desarrollo con una cola de tareas y agentes

Desde el 2026-10-14 (tareas P1a y P1b). Diseño acordado entre Lucas y el consultor del proyecto de claude.ai, con dos revisiones más el mismo día. Manda `05-decisiones.md` («Forma de desarrollo»).

**Principio:** toda garantía crítica (quién escribe dónde, quién mueve `master`, cuántas compilaciones a la vez, qué se fusiona) la impone un script o un hook que falla cerrado, no una instrucción a un agente. Las instrucciones a los agentes solo hacen que choquen antes con esas barreras.

## 1. Por qué

Hasta la 2.7, cada tarea iba sola: inicio, plan, respuesta, informe, parada de Lucas y cierre. El código salía en 1–3 h por tarea, pero cada paso esperaba a que alguien llevara un archivo de un sitio a otro, y la parada de la 2.7 estuvo 8 días abierta.

Este diseño ataca tres cosas, por este orden:
1. Sacar a Lucas y al consultor del bucle en todo lo que una máquina puede comprobar.
2. Reunir las pruebas de Lucas en hitos jugables.
3. Trabajo en paralelo solo donde de verdad es independiente.

Lo que limita el proyecto sigue siendo el tiempo de Lucas jugando: ningún agente lo sustituye.

## 2. Ramas y carpetas

| Qué | Dónde | Quién lo mueve |
| --- | --- | --- |
| `master` | `origin` | **Solo Lucas**, con `tools/ci/promover.ps1 -Prueba <nombre>` después de jugar (§6). `master` es lo último jugado |
| `integracion` | La copia principal, `D:\Proyectos\RallyCoop\Rally`, que está siempre en esta rama | El integrador (fusiones) |
| Rama de cada tarea | Su copia en `.claude/worktrees/<nombre>/` | El carril asignado, en `lote-<N>/<tarea>`. Las ramas son locales y visibles desde la principal porque comparten `.git` |

- **Rama de partida:** con `worktree.baseRef: "head"`, cada copia de trabajo de un carril sale del `HEAD` de la copia principal, es decir, de `integracion`.
- **Ejecutable de prueba.** Lucas juega siempre con `pruebas/<nombre>/rally.exe`. `tools/ci/congelar.ps1` copia el Release, `data/` y la prueba. `manifiesto.txt` identifica el commit y los hashes (§5, paso 9).
- **Mensajes:**
  - los del consultor y los del lote van a `mensajes/` de la copia principal (local, ignorada por git);
  - cada carril escribe en `mensajes/` de su copia de trabajo.
- **Integración continua.** Una prueba o una promoción pendiente no bloquea la fusión de ramas verificadas. La copia congelada conserva la versión que se juzga. Una fusión en `integracion` no promueve nada a `master`.
- **Lote de registro.** El número identifica las ramas, los mensajes y el cierre semanal o por hito. Cuando queda libre un carril, el director toma la siguiente tarea lista de `docs/plan/cola.md` sin esperar un lote nuevo.
- **Oleadas y dependencias.** La tarea que depende de otra se abre desde `integracion` una vez fusionada la rama que necesita. Las tareas independientes pueden avanzar en paralelo.
- **Lo que mide el criterio de una fase abierta no se toca desde otra.** Por ejemplo, la carretera de prueba de la 2.6b se queda congelada en su formato hasta el cierre de la fase 2 (2.11): el formato de tramo de la fase 3 vive a su lado, sin sustituirla.

## 3. Roles

Las definiciones están en `.claude/agents/`. **El director** es la sesión principal de Claude Code en la copia principal: Lucas habla con él. Los demás son subagentes.

**Los modelos van fijos en cada definición; ninguno hereda** el de la sesión. Así la calidad de un agente no depende de quién lo lanza.

| Agente | Qué hace | Qué puede tocar | Modelo |
| --- | --- | --- | --- |
| Director (sesión principal) | Dirige la cola con `/lote`, divide épicas, asigna tareas, registra decisiones y esperas, recoge respuestas y consolida informes. No programa | `mensajes/` de la principal | Sonnet por defecto (lo elige Lucas con `/model`) |
| `revisor-diseno` | Revisa la división de la épica, cada tarea y cada plan. Resuelve lo técnico menor según `05` y `02` (§3.1) | Solo lectura, devuelve texto | Opus |
| `carril-sim` | `src/sim`, `src/gen`, `data/cars`. **El único que puede cambiar la huella o `kSimVersion`** | Su copia, sus rutas | Opus, esfuerzo alto |
| `carril-plataforma` | Render, interior, audio, entrada, pantalla, demo | Su copia, sus rutas | Sonnet |
| `carril-juego` | `src/game`, `src/net`, `src/io`: acciones, sesión, red y formatos | Su copia, sus rutas | Sonnet |
| `carril-herramientas` | `tools/` | Su copia, sus rutas | Sonnet |
| `verificador` | Release y Debug, ctest, rendimiento; comprueba que cada test nuevo mide lo que dice (lo rompe y lo restaura). Nunca es el autor | Solo dentro de `.claude/worktrees/`, sin commits; termina con la copia limpia | Sonnet |
| `revisor-determinismo` | Reglas de reproducibilidad (§5, paso 7) | Solo lectura | Opus, esfuerzo alto |
| `integrador` | Fusiona ramas verificadas, regenera lo generado, aplica propuestas técnicas y mensajes del consultor, reúne los fragmentos y prepara la prueba del hito. Conserva el cierre posterior a la promoción | Sus rutas de §4, los documentos del consultor cuando trae su mensaje y `mensajes/**` de la principal. Nunca edita `.claude/**`, `tools/ci/**` ni `tests/ci/**` | Sonnet |

**Codex hasta el 2027-01-15.** Es el segundo carril fijo para tareas de herramientas y plataforma. Hace siempre una revisión R independiente antes de fusionar física, red o geometría. Si ese día no está disponible, o después de esa fecha, la revisión R la hace un `revisor-diseno` nuevo que no haya visto la tarea, y se apunta quién la hizo. No hace fuzzing. Es además **el investigador de manejo y jugabilidad**: hace el pase previo a cada prueba de Lucas y analiza sus grabaciones (§5, paso 9). Mide, compara y propone explicaciones, también en contra de las del consultor. No cambia el diseño ni decide si algo es divertido, y no investiga lo que ha programado él. Una tarea se programa en un solo sitio, Claude o Codex. Se mantienen los revisores, la verificación y los dueños de rutas.

**Uso del plan Pro.** El uso es uno solo para claude.ai (el consultor incluido) y para Claude Code, y Opus gasta bastante más que Sonnet.
- En `mensajes/lote-<N>/estado.md`, además de `/status`, el director anota por paso el inicio, el fin y la causa de cada espera. Las causas son compilación, tests, revisión, dependencia, Lucas, límite de uso y trabajo repetido. Una sola causa por espera, la principal; hora local, `AAAA-MM-DD HH:MM`. La semana va de lunes a domingo. Lo que no se sepa se deja en blanco, nunca se estima.
- El carril de herramientas prepara un script que suma los datos de `estado.md` y los registros de CTest en una tabla por semana.
- El director sigue mientras haya uso y trabajo autorizado listo. Al agotarse el uso, deja el estado y el informe de bloque. Con «sigue» retoma desde el estado y la cola. Antes de cambiar de plan se mide el resultado.
- **Criterio tras el lote 1:** si no cabe en dos ventanas de uso, `revisor-diseno` pasa a Sonnet. `carril-sim` y `revisor-determinismo` siguen en Opus.

**Equipos de agentes: no se usan.** `CLAUDE_CODE_EXPERIMENTAL_AGENT_TEAMS` = 0. Con los equipos activos, un subagente lanzado con nombre arranca como compañero y trabaja en la carpeta de la sesión principal: se perdería el aislamiento sin enterarse nadie.

### 3.1. Quién decide

| Quién | Decisión | Cómo queda constancia |
| --- | --- | --- |
| `revisor-diseno` | Umbrales de diagnóstico, contradicciones internas del prompt, orden técnico de las tareas y ajustes reversibles. Elige la opción más coherente con `05` y `02` | Devuelve la «decisión técnica» en su revisión. El carril la transcribe en el fragmento y el consultor la revisa al cierre sin bloquear |
| Director | Orden y asignación del trabajo listo dentro de los contratos y dependencias. Aplica las decisiones técnicas del revisor | `estado.md` y el encargo del carril |
| Consultor | «Necesita consultor» solo por un choque con `05`, una cuestión de alcance o un contrato o formato que el prompt no prevé. Antes de abrir carriles también le corresponde cualquier interfaz entre carriles, formato o hash de referencia nuevo que falte en el diseño de la épica | Pregunta en `mensajes/preguntas/` y respuesta directa en `mensajes/respuestas/` de la principal |
| Lucas | Sensaciones y decisiones que se juzgan jugando, plan de uso y promoción a `master` | Preguntas agrupadas en el informe y la prueba del hito |

`05` manda. Una decisión técnica no permite cambiar el diseño, saltarse una barrera ni rebajar un criterio de resultado para pasar un test.

### 3.2. Tareas aparcadas

Si falta una decisión, el director aparca la tarea con su pregunta en `mensajes/preguntas/` y da al carril otra tarea lista. Al segundo tropiezo en el mismo punto se aparca con su pregunta, sin un tercer intento. Solo se retoma con una premisa, un dato o una solución que no estaba en los dos intentos; el director escribe cuál es. Se mantienen las paradas de seguridad de los §§6 y 8.

El consultor contesta en bloque directamente en `mensajes/respuestas/`. Lucas solo tiene que avisarle de que hay preguntas. Al terminar cada paso, el director mira esa carpeta, retoma lo que ya tenga respuesta y actualiza `estado.md`.

## 4. Propiedad de las rutas

Cada ruta tiene un único dueño. La tabla está en `.claude/hooks/propiedad.json`.

| Dueño | Rutas |
| --- | --- |
| sim | `src/sim/**`, `src/gen/**`, `data/cars/**`, `data/stages/**`, `data/regions/**`, `tests/sim/**`, `tests/data/cars/**`, `.claude/rules/simulacion.md` |
| plataforma | `src/platform/**`, `src/main.cpp`, `data/**` (salvo `data/cars/`, `data/game/`, `data/stages/` y `data/regions/`), `tests/platform/**`, `docs/teclas.md` (generado de las tablas de teclas) |
| juego | `src/game/**`, `src/net/**`, `src/io/**`, `data/game/**`, `tests/io/**`, `tests/game/**`, `tests/net/**`, `tools/telemetry/columns.md` (generado de la tabla del CSV) |
| herramientas | `tools/**` (salvo `tools/ci/**` y `tools/telemetry/columns.md`), `tests/tools/**` |
| sim y juego | `tests/data/recordings/**`. Son binarios: nunca se fusionan. Si dos ramas del lote las tocan, el integrador las regenera con `rally_replay` después de fusionar el código |
| cada carril | `docs/progreso/<su tarea>.md` y `mensajes/**` de su copia |
| integrador | `CMakeLists.txt` de la raíz, `src/CMakeLists.txt`, `tests/CMakeLists.txt`, `tests/common/**` (`car_worlds.h` va en `tests/sim/common/`, del carril sim), `cmake/**`, `CMakePresets.json`, `docs/progreso.md`, `docs/02`, `docs/07` y `docs/08` |
| solo el consultor, los aplica el integrador desde un mensaje del consultor | `docs/01`, `docs/03`, `docs/04`, `docs/05`, `docs/06-guia-claude-code.md`, `docs/09-agentes.md`, `docs/plan/**`, `docs/agentes/**`, `docs/prompts/**`, `docs/progreso/README.md`, `CLAUDE.md` y `proyecto-claude/**` |
| solo el consultor; se aplican en una sesión manual con `RALLY_SESION=libre` | `.claude/**`, `tools/ci/**` y `tests/ci/**` (salvo `.claude/rules/simulacion.md`, del carril sim). Son las barreras y sus tests: ningún agente las cambia, tampoco el integrador, porque un agente no edita a su propio guardián |
| integrador (rutas que no son de ningún carril) | `.clang-format`, `.gitignore`, `README.md` y `docs/manejo/**` |
| plataforma (además de lo de arriba) | `tests/data/frames_rx580_60hz.txt` (lo lee `tests/platform/test_fixed_step_clock.cpp`) |

- **Documentos técnicos.** Un carril que tiene que cambiar `docs/02`, `07` u `08` escribe la edición exacta en su fragmento (sección y texto) y el integrador la aplica al fusionar.
- **Documentos de diseño.** El carril no cambia `01`, `03`, `04` ni `05`. Si el trabajo exige cambiar el diseño, comunica el conflicto al director según §3.1 y §3.2.
- **Teclas:** cada componente de la plataforma tiene su tabla de teclas en su propio archivo, y la tabla completa (ayuda y `docs/teclas.md`) se monta juntándolas. Una tecla repetida falla en un test.
- **Archivos generados y hashes de referencia:** son del carril dueño de su fuente, para que la rama que cambia la fuente los actualice y pase sus propios tests (`docs/teclas.md` sale de las tablas de teclas de plataforma; `tools/telemetry/columns.md`, de la tabla del CSV de `src/io`). Un hash de referencia mide una sola cosa de un solo carril: el de la telemetría, la estructura de la simulación (sim); el del CSV, el formato (juego). Si una tarea nueva crea uno que mezcla carriles, el lote lo parte antes de abrirla.
- **Tests:** van en `tests/<carril>/`, cada carpeta con su `CMakeLists.txt`, que es del carril. Un test que mezcla carriles va con el de lo que mide.

**Dos barreras:**
1. **Un solo hook de rutas** en `.claude/settings.json` (`PreToolUse` en `Edit|Write|NotebookEdit`, síncrono, `onFailure: "block"`). Es la primera: avisa al agente a tiempo.
   - **No va en el frontmatter de cada agente:** esos hooks no funcionan si la carpeta no tiene la confianza aceptada, ni en un agente lanzado sin su definición.
   - **El rol lo saca del campo `agent_type`** de la entrada, que Claude Code pone en cada llamada dentro de un subagente.

   | Quién escribe | Qué deja el hook |
   | --- | --- |
   | Un subagente de los 8 roles | Sus rutas de `propiedad.json` |
   | Un subagente de otro tipo (`general-purpose`, `Explore`, una bifurcación…) | Nada: bloquea |
   | La sesión principal (sin `agent_type`) con `RALLY_SESION=<rol>` en su entorno | Las rutas de ese rol. `libre` lo deja todo, solo para sesiones de infraestructura que pide el consultor |
   | La sesión principal sin `RALLY_SESION` (el director) | Solo `mensajes/` de la copia principal |

   - **Copia principal:** la carpeta del proyecto de la sesión (`CLAUDE_PROJECT_DIR`). **Raíz de la copia en la que se escribe:** `git rev-parse --show-toplevel` del `cwd` de la entrada.
   - **Un carril con la raíz en la copia principal** (comparada con `CLAUDE_PROJECT_DIR` y con la carpeta padre de `git rev-parse --git-common-dir`) no escribe nada: si su copia de trabajo no se hubiera creado, escribiría en `integracion` sin que nadie lo notara.
   - **Dónde se crean las copias:** Claude Code las crea en `.claude/worktrees/` de la copia principal de git (la carpeta padre de `git rev-parse --git-common-dir`), no en la carpeta en la que se abrió la sesión. Con el director en la copia principal, las dos son la misma; en una sesión abierta en otra copia (el ensayo de la P1b), no. Por eso el hook acepta como carpeta de copias `.claude/worktrees/` de `CLAUDE_PROJECT_DIR` y la de esa carpeta padre.
   - **El verificador:** si su raíz es una copia de una de esas dos carpetas, solo escribe en esa copia; si no (también con la raíz en la copia principal, porque el director lo lanza como subagente y hereda su carpeta), en cualquiera de ellas. Nunca en la principal (`05`, 2026-11-28).
   - **El integrador** escribe siempre en la copia principal, sea cual sea su carpeta de trabajo (el `cwd` de la llamada): nunca en una copia de `.claude/worktrees/`. En el lote 3, con el `cwd` en la copia de un carril, `prueba-2.md` acabó en el `mensajes/` de esa copia.

   `RALLY_SESION` solo la pone Lucas al lanzar Claude Code (por ejemplo, `$env:RALLY_SESION = "juego"; claude`, para una sesión manual en la copia de un carril). El hook hereda el entorno de Claude Code; un agente no puede cambiarlo desde su consola.
2. **Comprobación de propiedad en la integración** (`tools/ci/propiedad.ps1`). Es la que decide: antes de cada fusión, cruza `git diff --name-only integracion...<rama>` con `propiedad.json` y rechaza la fusión si la rama toca rutas que no son de su carril, haya escrito con la herramienta que haya escrito (Bash, `clang-format -i` o un generador incluidos).

## 5. El ciclo de la cola

1. **Autorización por épica.** El consultor escribe `docs/plan/cola.md`, el diseño y los contratos de la épica. La cola recoge las épicas y las tareas con su prompt, carril, dependencias y la marca «necesita a Lucas: sí/no». Mantiene trabajo listo para unos días.
   - El director divide el objetivo en tareas. Antes de abrir carriles, `revisor-diseno` revisa la división. Si falta en el diseño una interfaz nueva entre carriles, un formato o un hash de referencia, interviene antes el consultor.
   - Se mantienen los contratos entre tareas, incluidos los números de versión de los formatos. El director registra en `mensajes/lote-<N>.md` cada tarea y su único `carril-<nombre>` para que funcione `propiedad.ps1`. El primer registro con estas reglas es el 13; el director toma el número siguiente al cerrar uno. El desglose revisado queda en `mensajes/lote-<N>/division.md`. La cola solo la cambia el consultor; el estado real vive en `estado.md`.
2. **Dirección.** Con `/lote` el director comprueba que están disponibles los ocho tipos de agente del §3. Si falta alguno, para y avisa a Lucas. Lee la cola y recupera o crea `mensajes/lote-<N>/estado.md`. Tras cada paso actualiza el estado (§3), comprueba las respuestas (§3.2) y asigna el trabajo listo a los carriles libres. Anota si programa Claude o Codex.
3. **Revisión de cada tarea.** `revisor-diseno` la revisa antes del plan y el director guarda el resultado en `mensajes/lote-<N>/<tarea>-revision.md`. Para una decisión técnica o una pregunta se siguen §3.1 y §3.2.
4. **Carriles**, cada tarea en el suyo y en segundo plano.
   - Las tareas del mismo carril van en serie, y se respetan las dependencias.
   - **El límite de compilaciones lo impone `comprobar.ps1`** (§6) para todos: carriles, verificador e integrador.
   - **Dos tareas que cambian la huella nunca van a la vez.** La segunda sale de `integracion` con la primera fusionada y sus grabaciones regeneradas, y entre las dos se congela una copia, para que cada cambio de manejo tenga su A/B.
5. **Plan.** El carril:
   - escribe el plan;
   - lanza él mismo a `revisor-diseno` (Opus, sea cual sea el carril) sobre su plan, y aplica sus cambios;
   - con «Necesita consultor», devuelve la pregunta al director para aparcar la tarea antes de programar.
6. **Programar.** El carril programa y prueba con `comprobar.ps1` en Release y en Debug.
   - Escribe en `docs/progreso/<tarea>.md` la fila del registro, los hallazgos, cada «decisión técnica» con su motivo, las ediciones exactas de `02`, `07` u `08` y lo que pide de lo compartido.
   - Hace commit en su rama. **Ningún agente empuja:** las ramas se ven desde la copia principal porque comparten `.git`, y una copia con commits sin empujar es la que la limpieza periódica de Claude Code respeta.
   - Escribe su informe con los resultados automáticos y el A/B que requiere juicio humano.
   - Si falla un criterio de la lista de paradas, entrega al director el valor medido, el esperado, lo intentado y la pregunta (`comun.md` §9). Los demás avisos, con sus cifras, pasan a verificación como «Lista con avisos». Rigen §3.1 y §3.2.
   - **Commits de avance:** cada vez que `comprobar.ps1` pasa en Release con trabajo nuevo, un commit en su rama. **Si el límite de uso corta al carril** y `SendMessage` responde «No transcript found», el director guarda lo que haya sin commit en un commit de rescate (`wip <tarea>: unverified rescue after usage limit`), quita la copia y lanza un carril nuevo sobre esa rama, que empieza por `git log` y `git diff` del rescate (lote 4).
7. **Verificación** de cada rama, por agentes que no la escribieron, **en serie y nunca a la vez sobre la misma copia** (los dos compilan en ella; en el lote 1 chocaron con LNK1104):
   - **`verificador`.** Termina con `git status --porcelain` vacío en la copia del carril, y el director lo comprueba antes de retomar el carril.
   - **`revisor-determinismo`**, si la rama toca `src/sim`, `src/gen`, `src/net`, `src/game` o `src/io`, o si cambia la huella, el hash de la telemetría o `tests/data/recordings`. Comprueba:
     - `rmath` y PCG;
     - nada añadido tras `seal()`;
     - cero reservas en el paso;
     - para cada campo nuevo del estado (también el de `src/game` que entre en el SaveState), un test que falla si se quita;
     - la huella cambiada solo con justificación.
   - **Revisión R.** Siempre antes de fusionar física, red o geometría, además del verificador y del revisor de determinismo; la hace quien diga el §3. El informe queda en `mensajes/revision-codex.md` de la copia revisada.
   - Si sale «No pasa», los problemas vuelven al mismo carril y se repite la verificación. Si el mismo punto falla por segunda vez, se aparca la tarea con su pregunta (§3.2). No hay tercer intento.
8. **Integración.** El integrador toma las ramas que han pasado las revisiones y la verificación, en el orden de sus dependencias, sin esperar a que Lucas juegue o promueva. Para cada rama ejecuta los pasos siguientes.
   1. `propiedad.ps1`;
   2. `git merge --no-ff`;
   3. `comprobar.ps1`.

   Los conflictos:
   - en un archivo generado, se regenera;
   - en las grabaciones de test, se regeneran con `rally_replay`;
   - en cualquier otro sitio, `merge --abort` y lo resuelve el carril dueño.

   - **Base cambiada.** Si `integracion` cambió algún archivo de la rama desde que salió (arreglos de la prueba anterior, otra rama del lote), se repite el `verificador` sobre el resultado de la fusión, y el `revisor-determinismo` si toca su terreno. Si no, basta con `comprobar.ps1`.

   Después, el integrador aplica las ediciones de documentos de los fragmentos. No empuja: lo hace Lucas al promover.
    Si hay oleadas, la siguiente sale de `integracion` con sus dependencias fusionadas. Se conserva el prefijo `lote-<N>: ` para los commits propios del integrador.
9. **Prueba por hito.** Cada 2–3 semanas o al cerrar una épica jugable, Lucas dedica 60–90 min a una prueba con A/B.
   - **Pase previo.** Ninguna prueba le llega a Lucas con un fallo grave conocido:
     1. el consultor escribe qué hay que comprobar, en `mensajes/codex/pruebas-<lote>-<nn>-encargo.md`;
     2. Codex pasa el banco de maniobras sobre la versión de la prueba y repite las grabaciones que hagan falta. Contesta en `pruebas-<lote>-<nn>-resultado.md`, con hechos y conjeturas separados;
     3. el consultor decide qué se arregla antes y qué se le pregunta a Lucas. La copia se congela después de eso;
     4. Lucas juega **siempre con perfiles que fijan todos los ajustes**, nunca con los que tenga puestos;
     5. Codex analiza las grabaciones, por perfil, y el consultor las contrasta con lo que ha dicho Lucas.

     Sin Codex, o después del 2027-01-15, los pasos 2 y 5 los hace un `verificador`. Dejar un archivo no despierta al otro chat: Lucas solo tiene que decir «lee `mensajes/codex/<archivo>`».
   - Antes se hacen las comprobaciones automáticas que correspondan, incluidos tests, grabaciones, bot copiloto, validación de semillas, rendimiento y, cuando exista, piloto IA.
   - El integrador reúne en `mensajes/lote-<N>/prueba.md` una sola lista de pasos, las comparaciones A/B en el mismo ejecutable y las preguntas numeradas sobre sensaciones y decisiones. Si un cambio no admite A/B, indica por qué y qué se prueba primero.
   - Con el Release comprobado y el guion listo, el integrador congela la prueba con `congelar.ps1` (§6). El guion indica el ejecutable congelado y las rutas de los perfiles dentro de la copia.
10. **Lucas juega con la copia congelada.** Durante la partida se sigue solo con trabajo que no compile (§8).
    - El director anota las respuestas. Para un arreglo pequeño en el mismo carril, añade antes a `mensajes/lote-<N>.md` la línea `- Arreglo <tarea>: carril-<nombre>` y mantiene el ciclo de revisión y verificación.
    - Envía las cuestiones de diseño o diagnóstico al consultor por §3.2.
11. **Informe, promoción y cierre.**
    - Al cerrar cada bloque de trabajo o al quedarse sin uso, el director escribe `mensajes/informe-<fecha>.md` (el segundo del día, `-2`) con las tareas hechas, en curso y aparcadas, los tests, las regresiones, las decisiones para Lucas agrupadas y la próxima versión jugable.
    - El número de lote sirve para el registro, con un cierre por semana o por hito. Solo Lucas promueve con `tools/ci/promover.ps1` (§6). Con `-Prueba <nombre>`, `master` avanza hasta el commit del manifiesto, que es lo que Lucas ha jugado, aunque `integracion` vaya por delante.
    - Tras la promoción confirmada, el integrador incorpora los fragmentos del cierre a «Registro de sesiones» de `progreso.md`. Antes de retirar cada copia del trabajo cerrado, guarda sus `mensajes/` en `mensajes/lote-<N>/<tarea>/` de la principal y comprueba la copia. Devuelve la lista de documentos cambiados.
    - El consultor sube al proyecto los documentos cambiados, leídos de `master`.

## 6. Comprobaciones automáticas

- **`tools/ci/congelar.ps1 <nombre> -Lote <N>`.** Desde la principal limpia, con el Release actualizado y su XML de pruebas correcto, crea `pruebas/<nombre>/` sin sobrescribir una copia anterior. Contiene `rally.exe`, `data/` y, si existen, `mensajes/lote-<N>/prueba.md` y `perfiles/` bajo la misma ruta de lote. El manifiesto registra la fecha, la rama, el commit, la huella, la telemetría, el suelo y los SHA-256. El script no compila ni escribe en Git.
- **`tools/ci/comprobar.ps1 [-Debug] [-SinFormato]`:**
  - hace: clang-format, configurar, compilar y ctest;
  - acaba con una línea de resumen: tests, huella, reservas, hash de la telemetría y `kSimVersion`;
  - si falla, sale con un código distinto de 0;
  - no arranca si hereda `GIT_DIR` u otra variable que redirija git (lanzado desde un alias o un hook): `git -C` no las anula (incidencia del 2026-12-18);
  - los tests de `tests/ci` limpian además esas variables ellos mismos, y `ci_barreras.aislamiento` lo comprueba con un repositorio testigo;
  - con `-Debug`, no corre los tests de `tests/ci/debug-excluidos.txt` (los lentos de la zona, la carretera y las grabaciones, que se corren en Release; lote 6). La lista es una barrera, y un nombre que ya no existe hace fallar la comprobación;
  - si fallan tests, añade sus nombres (con la fecha, el preset, la rama y el commit) a `mensajes/comprobar-fallos.log` de la copia y guarda una copia del log de ctest. Ese `mensajes/` pasa a `mensajes/lote-<N>/<tarea>/` al cerrar el lote, así que un fallo intermitente no se pierde.
- **Límite de compilaciones dentro de `comprobar.ps1`.** Dos plazas, hechas con dos mutex con nombre de Windows (`Local\RallyBuild0` y `Local\RallyBuild1`).
  - **No es un semáforo:** un semáforo no tiene dueño, y la plaza de un proceso muerto se pierde. Un mutex abandonado pasa al siguiente que espera.
  - **`AbandonedMutexException` cuenta como plaza conseguida.**
  - **El mutex se toma y se suelta en el mismo hilo:** la compilación no va en un `Start-Job` ni en otro runspace.
  - **La compilación va en un Job Object de Windows con `KILL_ON_JOB_CLOSE`:** si muere el PowerShell, mueren también `cmake`, MSBuild y los `cl.exe` hijos. Si no, quedarían tres compilaciones reales con dos plazas libres.
  - Con otra compilación en marcha, se compila con 2 procesos.
- **`tools/ci/propiedad.ps1 <rama>`:** la segunda barrera de §4. Sale con un código distinto de 0 y la lista de rutas ajenas.
- **Hook de rutas: `.claude/hooks/rutas.py`,** registrado una sola vez en `.claude/settings.json`:
  - el rol sale de `agent_type` (o de `RALLY_SESION` en la sesión principal), según la tabla de §4;
  - la raíz de la copia sale del campo `cwd` de la entrada, nunca de `${CLAUDE_PROJECT_DIR}` (que apunta a la copia principal);
  - **falla cerrado:** sale con 2 ante cualquier excepción, y el hook es síncrono con `onFailure: "block"` (Claude Code ≥ 2.1.295). Si Python no arranca o se pasa de tiempo, también bloquea;
  - el script vive en la copia principal, así que un agente no puede editar su propio guardián.
- **Nadie empuja salvo Lucas.**
  - `tools/ci/instalar-hooks.ps1` fija `remote.origin.pushurl` en `no-push`, así que un `git push` normal falla siempre.
  - Instala además `.git/hooks/pre-push`, común a todas las copias: rechaza los push a `refs/heads/master` salvo con `RALLY_PROMOVER=1` y rechaza siempre los forzados.
- **Promoción: `tools/ci/promover.ps1 [-Prueba <nombre>] [-WhatIf]`,** que solo ejecuta Lucas. Comprueba que `integracion` es un avance rápido sobre `origin/master` y, con `-Prueba`, que el commit del manifiesto está en `integracion` y no es anterior a `origin/master`. Después, con la URL de `origin` explícita y `RALLY_PROMOVER=1`, empuja en una sola orden:
  - `integracion`;
  - a `master`, el commit de la prueba. Sin `-Prueba`, la punta de `integracion`: solo para cierres y documentos;
  - las ramas locales `lote-*` nuevas en el remoto, como copia de seguridad.
- **Permisos** (`.claude/settings.json`):
  - **permitido sin preguntar:** compilar, probar, git local (sin `push`, `config` ni `remote`) y los scripts de `tools/` salvo `promover.ps1`;
  - **prohibido:** `git push`, `git config`, `git remote` (también con `git -C <ruta>`), `--no-verify`, `RALLY_PROMOVER`, `RALLY_SESION` y `promover.ps1`, en Bash y en PowerShell. Son reglas sobre el texto de la orden: la barrera que manda es `pushurl` más el `pre-push`.
  - los scripts se lanzan siempre en la forma permitida: `powershell -ExecutionPolicy Bypass -File tools/ci/<script>.ps1 …`, con la ruta relativa y `/`.
- **El modo automático de Claude Code no es una barrera del diseño:** su clasificador no es determinista y no se puede probar. Si el modo automático (o un permiso) rechaza un script de `tools/ci/`, una compilación o un commit, el director para y avisa a Lucas. No busca otra vía ni otra forma de la orden. Las garantías son las de §6, no las de ese clasificador.
- **GitHub (opcional; lo hace Lucas una vez):** si el repositorio es público o tiene GitHub Pro, una regla de la rama `master` que bloquee el push forzado y el borrado. Se aplica en el servidor, aunque las credenciales sean las de Lucas.
- **Límite honesto.**
  - Un agente que use a propósito la URL explícita y se salte varias barreras podría empujar con las credenciales de Lucas. Quedaría en su transcripción. Si alguna vez `master` se mueve sin Lucas, se recupera con el reflog.
  - Las ramas sin promover solo existen en el PC de Lucas. Un fallo de disco puede afectar a todo el trabajo local pendiente de promoción.
- **Dependencias.**
  - Las fuentes se descargan una sola vez, en la carpeta de `RALLY_DEPS_SRC`, con `FETCHCONTENT_SOURCE_DIR_*` desde los presets.
  - **Nunca** se comparte una carpeta de compilación ni `FETCHCONTENT_BASE_DIR` entre copias.

## 7. Lo que no cambia

- `CLAUDE.md`, `comun.md` y las reglas de la simulación valen para todos los agentes.
- **Lucas decide** lo que se juzga jugando (manejo, aspecto, sonido, diversión) y promueve a `master`.
- **El consultor decide el diseño.** Escribe la cola, el diseño de las épicas, sus contratos, los prompts y los criterios de revisión. Diagnostica las pruebas de Lucas y revisa las decisiones técnicas al cierre.
- **Ningún agente decide un cambio de diseño.**

## 8. Reglas aprendidas en los lotes

- **Un encargo nunca da una vía alternativa si una herramienta se bloquea** (lote 9: mutaciones por Bash para esquivar el hook). Si el hook o el modo automático bloquean algo, el agente para y lo dice, y el director se lo pasa a Lucas o al consultor.
- **Mientras Lucas juega no se compila nada**, ni en la copia principal ni en las copias de trabajo. Se respeta esta pausa aunque el ejecutable esté congelado.
