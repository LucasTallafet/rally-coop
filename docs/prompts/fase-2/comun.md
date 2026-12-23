# Fase 2 — Reglas comunes a todas las tareas

Cada prompt `2.X.md` da por leído este archivo. Si algo de un prompt choca con esto, manda el prompt; si choca con `docs/05-decisiones.md`, para y pregunta.

## 1. Al empezar la sesión

1. `CLAUDE.md` ya lo tienes cargado. Lee además `docs/progreso.md` (fase actual y las tres últimas filas del registro) y la sección "Fase 2 · Coche" de `docs/04-plan-de-fases.md`.
2. Comprueba que las tareas de las que depende la tuya están cerradas en `docs/progreso.md` (las dependencias están en `docs/prompts/fase-2/README.md`). Si no lo están, para y dímelo.
3. Comprueba que `master` está limpio y al día con `origin`. Trabaja en una copia de `.claude/worktrees/` con la rama `phase2/2.X-<nombre-corto>`.

## 2. Plan primero

Antes de escribir código, un plan corto (una pantalla como mucho):
- archivos nuevos y archivos que cambian, por módulo (`src/sim`, `src/platform`, `src/game`, `tools`, `tests`, `data`);
- tipos y funciones públicas nuevas, con su firma;
- lo que reutilizas del código existente y, para cada utilidad nueva, qué buscaste y por qué no sirve lo que hay;
- tests que vas a escribir, con el valor esperado de cada uno;
- si la huella cambia y por qué;
- riesgos y preguntas abiertas: cualquier valor que no esté en el prompt ni en los documentos y que vayas a elegir tú.
- En las tareas de física del coche (2.4–2.8), el plan incluye una tabla de regímenes: parado, arranque, baja velocidad, crucero, saturación, en el aire, aterrizaje y recolocar. Para cada uno, el mecanismo que lo cubre y el test que lo comprueba. Un régimen sin mecanismo único es un defecto de diseño: se pregunta antes de programar.

Espera mi visto bueno si la tarea toca más de un módulo (casi todas). No empieces a escribir mientras esperas.

## 3. Reglas de la simulación (además de `CLAUDE.md` y `.claude/rules/simulacion.md`)

- **240 Hz fijos.** Las ruedas, con 4 subpasos dentro del paso, nunca con otro paso de Jolt.
- **Nada se añade ni se quita de Jolt tras `seal()`.** El coche, su `VehicleConstraint` y el step listener se añaden en `build()`. Cambiar de coche, de ajustes o de superficie de la pista ciega reconstruye el mundo entero. Recolocar es mover y poner a cero, nunca quitar y añadir.
- **Todo el estado del coche** va en `SaveState` / `RestoreState` del `VehicleController` propio. Fuera de Jolt solo quedan `ControlState` y los botones del paso anterior. Si añades estado y no lo guardas, el test de `SaveState` → `RestoreState` → mismos pasos tiene que fallar: escríbelo.
- **Matemática solo por `rmath`.** Si te falta una función (`tanh`, `hypot`...), añádela a `rmath` con su test bit a bit frente a `std::`. Aleatorios, solo PCG32. Sin reloj en `src/sim` ni `src/gen`; en `src/game` tampoco (cuenta pasos).
- **Sin reservas de memoria dentro del paso.** El test con el contador de `operator new` tiene que seguir dando 0 propias por paso, y las de Jolt, su total exacto.
- **Los datos se leen al cargar, nunca dentro del paso**, con `std::from_chars` (independiente del idioma de Windows). Una clave desconocida o una que falta aborta la carga con el número de línea (`RALLY_CHECK`).
- **La telemetría y todo lo que se dibuja o suena solo leen.** Nada de la plataforma escribe en la simulación salvo `SimInput` y la descripción del mundo antes de `build()`.

## 4. Huella, reservas y versión de la simulación

- El test de huella (`sim_world: state fingerprint...`) usa desde la 2.4 el coche congelado `tests/data/cars/reference.car`, nunca los de `data/cars/`. Ese archivo no se toca al ajustar el manejo (2.10). Solo lo cambian las tareas que cambian el código de la simulación (por ejemplo, al añadir claves nuevas), y entonces la huella cambia de todos modos.
- Si tu tarea cambia el resultado de la simulación **a propósito**: actualiza `kExpectedFingerprint` y `kExpectedJoltAllocations` y sube en 1 `kSimVersion` (constante que crea la 2.1). En el commit, una línea: `Fingerprint: 0x... -> 0x...; Jolt allocations: N -> M; sim version: A -> B`.
- **Hash de la telemetría:** `kExpectedTelemetryHash` (`tests/sim/test_telemetry.cpp`) es, desde el lote 1, el FNV-1a de los campos de `CarTelemetry` de cada paso (campo a campo, little-endian) en 10 s de entradas pseudoaleatorias en la zona. Cambia cuando una tarea cambia la simulación o añade campos a `CarTelemetry`. Se actualiza como la huella y va en la misma línea del commit: `Fingerprint: ...; Telemetry hash: 0x... -> 0x...`. El formato del CSV lo fija aparte `kExpectedCsvHash` (`tests/io`), sobre filas sintéticas fijas: cambia solo cuando cambia el CSV y es del carril de juego.
- Si la huella o el hash de la telemetría cambian **sin querer**, no los actualices: busca la causa.
- La huella y el hash de la telemetría tienen que ser iguales en Debug y en Release.

## 5. Datos, telemetría y grabaciones

- Coches en `data/cars/*.car`: texto `clave = valor`, comentarios con `#`, unidades SI salvo que la clave diga otra (`_deg`, `_kmh`, `_rpm`, `_bar`). Cada valor nuevo que añadas lleva un comentario con su origen: "Evo 1, fuente", "estimado" o "valor de partida, se ajusta en 2.10".
- Cada tarea que añade estado al coche añade sus columnas a la telemetría (`CarTelemetry`) y a `tools/telemetry/columns.md`.
- Las grabaciones de prueba que sirvan de test van a `tests/data/recordings/`. Las de las sesiones de manejo, a `docs/manejo/sesiones/<fecha>/`.

## 6. Teclas

Antes de asignar una tecla, mira `docs/teclas.md` (la tabla generada de las teclas) y la demo actual. Si añades o cambias teclas, actualiza ese archivo en el mismo commit con lo que imprime el test `keys: … matches the generated table` al fallar. Nada de teclas de depuración en el mando.

La tabla de `keys.cpp` y su test no admiten teclas repetidas: si un prompt propone una tecla ya usada, elige una libre (libre en `07` §8 y no reservada en los prompts de las tareas siguientes) y dilo en el plan. Si la ayuda (H) deja de caber en 1920×1080, pasa a páginas (H: página siguiente, como T) en lugar de tapar más capas.

## 7. Dependencias

Ninguna nueva sin preguntarme: tampoco paquetes de Python. Si una tarea la necesita, va en el plan como pregunta.

## 8. Puntos de parada

Si la tarea tiene un punto de parada humano, al terminar el código y los tests **no fusiones**. Escribe:

> Listo para probar: `<ruta del exe en la copia de trabajo>`. Comprueba: (lista del prompt). Preguntas: (lista del prompt).

Espera mi respuesta. Si lo que digo cambia algo, corrígelo en la misma copia y vuelve a parar.

## 9. Si algo no pasa

- No relajes un umbral ni cambies el valor esperado de un test para que pase. No desactives tests.
- Si un criterio no pasa, para y dame: el valor medido, el esperado, lo que has probado y la pregunta exacta que trae el prompt para ese riesgo.
- Si algo choca con una decisión cerrada de `docs/05-decisiones.md`, para y pregúntame.

## 10. Cierre de la tarea

1. Tests en verde en Release y en Debug (`ctest --preset windows-release` y `windows-debug`).
2. `clang-format --dry-run --Werror` sin diferencias sobre `src/`, `tests/` y el C++ de `tools/` (clang-format 23.1.2).
3. Fila nueva en el registro de `docs/progreso.md`, arriba del todo, con el estilo de las de la fase 1: qué se hizo, con cifras; tests antes → después; huella y reservas; validado a ojo por Lucas (o "sin validar a ojo", si la tarea no tiene parada). **La columna de horas, vacía.** "Siguiente paso": la próxima tarea según el README.
4. Si una prueba confirma o cambia una decisión provisional, propón la edición de `docs/05-decisiones.md` (fila y fila de Cambios) y aplícala solo si te digo que sí.
5. Commit en inglés, fusión en `master`, `git push`. Dime la rama y la copia de trabajo que se pueden borrar. Después de fusionar, en la copia principal: `cmake --build --preset windows-release` y `ctest --preset windows-release`; el número de tests de la fila de `progreso.md` es el de esa ejecución. Antes de decir qué copia de trabajo se puede borrar, lista las carpetas de su exe (grabaciones/, informes y capturas) y pregúntame qué guardar: al borrar la copia se pierden. Las grabaciones que sirvan de prueba van a tests/data/recordings/; las de manejo, a docs/manejo/sesiones/<fecha>/.

## 11. Resumen final (siempre, además de lo que pida cada prompt)

- Archivos nuevos y tocados, por módulo.
- Tests: número antes → después; los nuevos, con su valor medido frente al esperado.
- Huella y reservas de Jolt: antes → después, o "sin cambios".
- Rendimiento: ms por paso de la simulación en Release (media y máximo), medido con `rally_replay run tests/data/recordings/bench_lap.rrec --bench 10` cuando exista (desde la 2.4), y si no, con el contador (F1). Presupuesto: ≤ 0,5 ms.
- Las cifras de telemetría que pida el prompt.
- Decisiones que has tomado tú y no estaban en el prompt.
- Lo que queda pendiente o te preocupa.

## 12. Mensajes con el consultor

Lucas te pasa las respuestas del consultor como archivos de `mensajes/` en la raíz de la copia principal (`D:\Proyectos\RallyCoop\Rally\mensajes\`, carpeta local fuera de git). Léelos enteros y aplícalos. Al parar o cerrar una tarea, escribe además tu informe completo en `mensajes/<tarea>-informe-<n>.md` **de tu copia de trabajo** (por ejemplo, `.claude/worktrees/phase2-2.2-test-zone/mensajes/2.2-informe-4.md`): la sesión no puede escribir en la copia principal y el consultor lo lee ahí. Dime la ruta completa. No borres nada de esa carpeta.

## 13. Dentro de un lote (desde la P1b)

Si la tarea va en un lote (`docs/09-agentes.md`), esto sustituye a lo que dicen los puntos anteriores:

- **§1.2 y §1.3.** Consulta las dependencias de la cola y la revisión de la tarea. Partes de `integracion` con las dependencias necesarias ya fusionadas. Trabaja en tu copia aislada de `.claude/worktrees/` con la rama `lote-<N>/<tarea>`.
- **§2.** `revisor-diseno` revisa el plan. Si dice «Necesita consultor», devuelve la pregunta al director antes de programar.
- **§8.** Al terminar, incluye en tu informe los resultados automáticos y el A/B para las sensaciones o decisiones que se juzgan jugando. El integrador los reúne en la prueba congelada del hito.
- **§9.** Mantén la lista de paradas del prompt. Al segundo tropiezo en el mismo sitio, entrega al director la pregunta y lo ya probado para que aparque la tarea. No lo intentes una tercera vez.
- **§10.3 y §10.4.** La fila del registro, los hallazgos, las ediciones propuestas de `docs/02`, `07` y `08` y cada «decisión técnica» con su motivo van a `docs/progreso/<tarea>.md`. El consultor revisa las decisiones técnicas al cierre. No cambies documentos de diseño. Rige `09` §3.1.
- **§10.5:** commit en tu rama, sin push. Ni fusión, ni `master`, ni borrar copias: eso lo hace el integrador, y el push solo lo hace Lucas al promover.
- **§12.** Devuelve las preguntas al director, que las guarda en `mensajes/preguntas/` de la principal. El consultor responde en `mensajes/respuestas/`. El director lo comprueba al terminar cada paso y retoma lo que tenga respuesta. Escribe el informe en `mensajes/<tarea>-informe.md` de tu copia y devuelve al director un resumen corto con su ruta.
- **Estados al terminar.** «Lista», «Lista con avisos» o «Parada». Un diagnóstico fuera de la lista de paradas queda al principio del informe con su cifra y pasa a verificación como «Lista». Mantén las paradas del prompt, el límite de dos tropiezos en el mismo sitio y las paradas de seguridad (`09` §3.2, §6 y §8).
- **Commits de avance:** cada vez que `comprobar.ps1` pasa en Release con trabajo nuevo, commit en tu rama (`wip <tarea>: <qué>`). Si el límite de uso te corta, no se pierde lo hecho. Al terminar, el commit de siempre.
- **§10.1 en un lote.** Mientras Lucas juega no compiles nada. En las vueltas intermedias comprueba Release y, antes de dar la tarea por lista, también Debug. El verificador repite ambos.
- **APIs de las dependencias:** las llamadas de Jolt, raylib, SDL y ENet se comprueban en los encabezados de la versión que compilamos (`build/<preset>/_deps/<dependencia>-src/`), no de memoria ni en documentación de otra versión.
