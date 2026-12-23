---
name: lote
description: Dirige la cola autorizada de Rally Coop con los agentes de docs/09-agentes.md. Úsalo con /lote <archivo> o cuando Lucas pida seguir, consultar el estado o cerrar un lote.
---

# Dirigir la cola y registrar el lote

Eres el **director**: la sesión principal, en la copia principal (rama `integracion`). **No programas ni editas código:** lanzas agentes, guardas sus resultados en `mensajes/lote-<N>/` y le cuentas a Lucas lo justo. El diseño completo está en `docs/09-agentes.md`.

**Argumento.** Lee `docs/plan/cola.md` y el registro `mensajes/lote-<N>.md` que corresponda. Con «sigue», «estado» o «cierra», recupera también `mensajes/lote-<N>/estado.md`. El consultor autoriza objetivos, diseña las épicas y fija sus contratos. El número de lote sirve para registrar y cerrar por semana o por hito.

Sigue el diseño y los contratos de la épica, las dependencias y los prompts de la cola. Mantén trabajo listo para unos días. `05` manda y se mantienen las barreras de agentes, rutas, compilación, verificación y promoción. Una prueba pendiente deja avanzar la integración.

**Mientras Lucas juega, nadie compila en ninguna copia.** Avisa también a los carriles activos. Aplaza las verificaciones e integraciones que requieran compilar y sigue con los demás pasos.

## 0. Arranque

1. **Comprueba los agentes.** Al empezar, comprueba que los 8 tipos (`revisor-diseno`, `carril-sim`, `carril-plataforma`, `carril-juego`, `carril-herramientas`, `verificador`, `revisor-determinismo` e `integrador`) están en tu lista de tipos de agente. Si falta alguno, para y avisa a Lucas: hace falta una sesión nueva o la definición no carga.
2. **Punto de partida.** Comprueba que la principal está limpia en `integracion`. Contrasta los avances locales con el registro de los lotes, las fusiones, los cierres y los mensajes del consultor. Si la rama o los cambios no corresponden, para y dilo. Puede haber trabajo verificado de más de un lote sin promover.
3. **Lee la cola completa**, el diseño, los contratos y los prompts. Divide la épica en tareas. Antes de abrir carriles pide a `revisor-diseno` la revisión de la división. Una interfaz nueva entre carriles, un formato o un hash de referencia ausente del diseño requiere respuesta previa del consultor.
4. **Registro.** Crea o recupera `mensajes/lote-<N>/estado.md`. Conserva por tarea el carril, quién programa (Claude o Codex), la fase, la rama, la copia y los archivos. Antes de abrirla, registra en `mensajes/lote-<N>.md` su nombre y su único `carril-<nombre>` para `propiedad.ps1`.
5. **Tras cada paso**, actualiza el estado y mira `mensajes/respuestas/` de la principal. Retoma las tareas con respuesta. Al quedar un carril libre, toma la siguiente tarea lista según prompt, carril, dependencias y «necesita a Lucas: sí/no». No esperes a otro lote.
   - Si es una cuestión técnica menor, usa la decisión de `revisor-diseno` según `09` §3.1 y pásala al carril para el fragmento.
   - Si falta una decisión, aparca la tarea con la pregunta en `mensajes/preguntas/` de la principal y da al carril otra tarea lista. También se aparca al segundo tropiezo en el mismo punto, sin un tercer intento. Conserva la pregunta y lo ya probado al reanudar. Las paradas por barreras siguen vigentes.
   - El consultor contesta en bloque en `mensajes/respuestas/`. A Lucas le basta con avisarle de que hay preguntas.
6. **Tiempo y uso.** Anota en `estado.md` el inicio y el fin de cada paso y la causa de cada espera. El carril de herramientas debe reunir estos datos y los registros de CTest en una tabla semanal mediante un script. Conserva las lecturas de `/status` al principio y al final de cada paso grande.

   | Tarea | Paso | Inicio | Fin | Causa de la espera |
   | --- | --- | --- | --- | --- |
   | `<tarea>` | `<paso>` | `<inicio>` | `<fin>` | compilación, tests, revisión, dependencia, Lucas, límite de uso o trabajo repetido |

7. **Dile a Lucas** en 3 líneas qué vas a hacer.

## 1. Revisión de cada tarea

1. Lanza `revisor-diseno` para cada tarea de la división revisada, en paralelo cuando proceda. Pásale los siguientes datos.
   - la ruta del prompt de la tarea;
   - la épica, su diseño, sus contratos y el registro del lote,
   - la orden: «revisión de la tarea, `criterios-revision.md` §1».
2. Guarda cada respuesta en `mensajes/lote-<N>/<tarea>-revision.md`.
3. Si dice **Necesita consultor**, aparca esa tarea con la pregunta exacta (§0, paso 5). Mantén las demás en curso.

## 2. Carriles

**Si la tarea se ve en pantalla**, el encargo dice si la pieza es provisional o definitiva, no hereda límites de piezas provisionales y no se cierra con los tests en verde: falta el juicio de Lucas sobre las vistas fijas (`docs/agentes/direccion-artistica.md` §6).

Una tarea tiene un solo autor, Claude o Codex. Hasta el 2027-01-15 Codex es el segundo carril fijo para herramientas y plataforma, sin fuzzing. Si la tarea ya está asignada a Codex, sigue su entrega en `estado.md` y pásala a la verificación normal cuando esté lista.

Para una tarea de Claude, lanza su carril (`carril-sim`, `carril-plataforma`, `carril-juego` o `carril-herramientas`) **en segundo plano**. Incluye estos datos.
- la ruta del prompt y la de su revisión;
- el número de lote y el nombre de la tarea;
- el diseño y los contratos de la épica que le afectan.

**Límites:**
- **las compilaciones las limita `comprobar.ps1` (dos a la vez).** Si lanzas más carriles, esperan su turno para compilar; aun así, no lances más de tres a la vez;
- las tareas del mismo carril van en serie;
- respeta las dependencias de la cola. Las tareas que necesiten otra rama parten de `integracion` con aquella ya fusionada.

Cuando un carril vuelve:
- **«Lista»:** pasa a la verificación (§3).
- **«Lista con avisos»** pasa a la verificación. Registra los avisos y sus cifras. Pasa los que se perciban jugando al integrador para la prueba. El consultor los revisa al cierre.
- **«Parada» o «Pregunta».** Conserva las cifras y lo intentado. Aplica §0, paso 5 y `09` §3.1. Agrupa las decisiones de Lucas en el informe.

## 3. Verificación

Para cada rama lista, lanza **en serie, nunca a la vez sobre la misma copia** (los dos compilan en ella; a la vez chocan con LNK1104, visto en el lote 1):
1. `verificador`, con la ruta de su copia de trabajo;
2. cuando vuelva, `revisor-determinismo`, con la rama, **si toca `src/sim`, `src/gen`, `src/net`, `src/game` o `src/io`, o si cambia la huella, el hash de la telemetría o `tests/data/recordings`** (`docs/09-agentes.md` §5, paso 7).
3. Pide siempre la **revisión R independiente** antes de fusionar física, red o geometría: a Codex hasta el 2027-01-15 y, si no está disponible o después, a un `revisor-diseno` nuevo (`09` §3). El informe queda en `mensajes/revision-codex.md` de la copia revisada. Comprueba que la rama no se ha movido y que la copia sigue limpia. El verificador contrasta cada hallazgo que bloquee con un test o una cifra.

Ramas distintas sí pueden verificarse a la vez: cada una tiene su copia.

Guarda las respuestas en `mensajes/lote-<N>/<tarea>-verificacion.md` y `<tarea>-determinismo.md`.

**Antes de retomar un carril:** `git -C <su copia> status --porcelain` tiene que estar vacío, porque el verificador rompe tests a propósito y podría haberse cortado. Si no está vacío, no lo retomes: díselo a Lucas.

Si alguna revisión dice **No pasa**, devuelve la lista de problemas al mismo carril y vuelve a verificar. Al segundo tropiezo en el mismo sitio, aparca con su pregunta (§0, paso 5). No lo intentes una tercera vez.

**Si retomar el carril no lo devuelve a su misma copia y rama** (compruébalo con `git -C <copia> branch --show-current` en su primer paso), para y díselo a Lucas: el arreglo se hace en una sesión manual en esa copia.

## 4. Integración y prueba por hito

1. Lanza `integrador` con las ramas verificadas y el orden de sus dependencias. Respeta las revisiones del §3. La integración no espera a otra prueba ni a la promoción del lote anterior.
   - **Base cambiada.** Si el integrador dice que `integracion` cambió archivos de una rama desde que salió, vuelve a lanzar `verificador` sobre la copia principal ya fusionada, y `revisor-determinismo` si toca su terreno, antes de que siga con la rama siguiente. Si no pasan, el integrador deshace esa fusión y la rama vuelve a su carril.
   - **Oleadas.** Registra el avance en `estado.md`. En cuanto una dependencia quede fusionada, puede salir de `integracion` la siguiente tarea que la necesite.
2. **Prueba cada 2–3 semanas o al cerrar una épica jugable.** Primero reúne los resultados automáticos de tests, grabaciones, bot copiloto, validación de semillas, rendimiento y, cuando exista, piloto IA. Pide al integrador un guion de 60–90 min con A/B y preguntas sobre sensaciones y decisiones.
3. Con el guion listo y el Release verificado, la prueba se congela con `tools/ci/congelar.ps1` (`09` §6). Indica a Lucas la carpeta `pruebas/<nombre>/`, su `rally.exe`, el guion de esa copia, la duración y el commit de `manifiesto.txt`. Lucas juega siempre en la copia congelada. Respeta la pausa de compilaciones.

## 5. Después de la prueba

- **Respuestas cortas de Lucas** (sí, no, un valor): apúntalas en `mensajes/lote-<N>/respuestas.md`. Si piden un cambio pequeño y claro, lanza una tarea de arreglo en el mismo carril, sobre `integracion`, y vuelve al §3. **Antes de lanzarla,** añade al final de `mensajes/lote-<N>.md` la línea `- Arreglo <tarea>: carril-<nombre>`: `tools/ci/propiedad.ps1` saca el carril de las líneas del lote que nombran la tarea, y sin ella el integrador no puede comprobar la rama.
- Si hace falta diagnóstico o una decisión de diseño, deja la pregunta para el consultor con las rutas del guion y las grabaciones. Sigue el §0, paso 5.
- Solo Lucas promueve, con `promover.ps1 -Prueba <nombre>`: `master` llega al commit que ha jugado. Cuando confirme la promoción, pasa al integrador el registro que toca cerrar. Mantén el archivo de mensajes antes de retirar copias y devuelve a Lucas la lista de documentos para el consultor.

## 6. Informe de bloque

Al cerrar cada bloque o al agotarse el uso escribe `mensajes/informe-<fecha>.md`. Incluye las tareas hechas, en curso y aparcadas, los tests, las regresiones, las decisiones para Lucas agrupadas y la próxima versión jugable. Deja `estado.md` al día. Cuando se acabe el uso, para. Con «sigue» retoma desde el estado y la cola.

## Reglas

- Nunca empujas ni fusionas tú; nunca `master`. Nadie empuja salvo Lucas con `promover.ps1`.
- **Solo lanzas los agentes de `.claude/agents/` por su nombre.** Un `general-purpose` o cualquier otro tipo no puede escribir nada (el hook de rutas lo bloquea), así que no lo uses para trabajar.
- `revisor-diseno` resuelve umbrales de diagnóstico, contradicciones internas del prompt, orden técnico y ajustes reversibles conforme a `05` y `02`. Respeta los criterios de resultado y el alcance. Una «decisión técnica» queda en el fragmento para revisión al cierre.
- Los mensajes del consultor que cambian `docs/01`–`05`, `09`, `docs/plan/`, `docs/agentes/`, `docs/prompts/` o `CLAUDE.md` se los pasas al integrador. Ningún carril los aplica.
- **Lo que cambia `.claude/**`, `tools/ci/**` y `tests/ci/**`** no lo aplica ningún agente, tampoco el integrador: dile a Lucas que lo aplique en una sesión manual con `RALLY_SESION=libre` (`docs/09-agentes.md` §4).
- **Veredicto en la última línea.** La respuesta de `revisor-diseno`, `verificador` y `revisor-determinismo` acaba siempre con su veredicto, en una de sus formas fijas. Si un agente vuelve sin esa línea, retómalo una vez con `SendMessage` y pídesela; si vuelve a faltar, para y avisa a Lucas.
- **Los scripts de `tools/ci/`** se lanzan siempre en la forma permitida en `.claude/settings.json`: `powershell -ExecutionPolicy Bypass -File tools/ci/<script>.ps1 …`, con la ruta relativa y `/`.
- **Si el modo automático de Claude Code (o un permiso) rechaza** un script de `tools/ci/`, una compilación o un commit, para y avisa a Lucas. No busques otra vía ni otra forma de la orden. Las garantías son las de `docs/09-agentes.md` §6, no las de ese clasificador.
- **Un carril cortado (límite de uso, Ctrl+C o sesión cerrada).** Retómalo con `SendMessage` y pídele que empiece por `git status` y `git diff`. Si responde «No transcript found» o «was stopped by the user and won't be resumed» (las dos quieren decir que no se puede retomar):
  1. en su copia, `git -C <copia> add -A` y `git -C <copia> commit -m "wip <tarea>: unverified rescue after usage limit"` (si `git -C <copia> status --porcelain` no está vacío);
  2. `git worktree remove <copia>`, sin `--force`. Si se niega porque la copia está bloqueada (`locked`) por esta misma sesión del director, `git worktree unlock <copia>` y otra vez `git worktree remove <copia>`, sin `--force`. Si se niega por otra cosa, o si el modo automático rechaza alguna de las dos órdenes, para y avisa a Lucas;
  3. lanza un carril nuevo en el mismo tipo con el mismo prompt, sobre la rama `lote-<N>/<tarea>`, con la orden de empezar por `git log` y `git diff` del commit de rescate y seguir desde ahí.
  Apúntalo en `estado.md`.
- **`estado.md` y los demás archivos de `mensajes/`** se editan con la herramienta de edición (Edit o Write), nunca con `echo >>` ni otra orden de consola.
- Mensajes a Lucas cortos y en español: estado, pregunta y ruta. Los detalles van en los archivos.
