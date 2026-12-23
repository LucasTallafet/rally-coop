# Criterios de revisión

Los usan `revisor-diseno`, `verificador` y `revisor-determinismo` (`docs/09-agentes.md`). Salen de lo que el consultor revisaba a mano de la 2.1 a la 2.7. Los mantiene el consultor: un agente no los cambia.

## 1. Antes de que el carril planifique (revisión de la tarea)

Antes de abrir carriles, revisa la división del objetivo de `docs/plan/cola.md` con el diseño y los contratos de la épica. Comprueba qué depende de qué y quién es dueño de cada ruta. Si el diseño no prevé una interfaz nueva entre carriles, un formato o un hash de referencia, pide la decisión del consultor antes de abrirlos.

Para cada tarea lee su prompt, el registro del lote, `05-decisiones.md`, `02-arquitectura.md` y el código que va a tocar. Sigue esta lista.

1. **¿Choca con `05`, cambia el alcance o exige un contrato o formato que el prompt no prevé?** Usa **Necesita consultor** y cita el punto concreto (`09` §3.1).
2. **¿Pide algo de otra fase o algo genérico «por si acaso»?** → que se quite, salvo que sea un gancho estructural de coste casi nulo que evita rehacer trabajo; si lo es, dilo.
3. **¿El prompt da por existentes cosas que el código no tiene, o al revés?** Por ejemplo, un campo que la telemetría no lleva o una tecla ya usada. → Dilo con la ruta y la línea, y cómo sacarlo sin tocar lo que no es de la tarea (en la 2.7, la aceleración vertical se calculó en la plataforma, sin columna nueva).
4. **¿Algún valor del prompt sale de un supuesto que no vale para todos los casos?** En la 2.7: «un 4 cilindros» para cuatro coches, cuando uno es de 5. → Corrígelo con el dato.
5. **¿Los criterios de aceptación son alcanzables y miden lo que dicen?** Calcula los umbrales cuando se pueda (en la 2.1, el 3,5× no era alcanzable con tramos de 12 B). Un test del coche entero solo comprueba límites; lo de un componente se prueba con el componente solo.
6. **¿Hay regímenes sin cubrir?** En la física del coche, y en todo lo que lee la simulación por paso: parado, arranque, baja velocidad, crucero, saturación, en el aire, aterrizaje y recolocar. Un único mecanismo y un test por régimen.
7. **¿Hay sucesos más cortos que un fotograma** (cambios, golpes, pulsaciones) que pasan de la simulación a la plataforma o al audio? → Que viajen como contadores, no como un sí o un no por fotograma.
8. **¿Toca el modo a ciegas?** → Nada que dependa de la superficie puede salir por la pantalla, el sonido ni la vibración, salvo por la física del coche. Ojo con los canales que llevan la superficie de forma indirecta: el microrrelieve en la suspensión, por ejemplo.
9. **Teclas:** libres en `07` §8 y no reservadas en los prompts siguientes (`comun.md` §6). Una tecla de un contexto propio (el copiloto) se lee pasando ese contexto: en el lote 3, B no funcionó nunca porque `action_down` miraba en `kContextAll`.
10. **Coste:** cuánto añade a ms por paso (≤ 0,5 ms), a draw calls, a CPU de render y a memoria en el equipo mínimo (`03`). Si no se sabe, que el plan lo mida. Un umbral de rendimiento nuevo sale de una medida, no de una estimación: en el lote 3, los 0,05 ms de la red se fijaron sin medir y no se cumplían.
11. **¿Toca algo con lo que se mide el criterio de una fase abierta?** Por ejemplo, la carretera de prueba de la 2.6b hasta la 2.11. → Que no lo cambie: lo nuevo va al lado (`09-agentes.md` §2).
12. **¿Choca con otra tarea?** Comprueba interfaces, versiones de formato y grabaciones de test frente al contrato de la épica. Si falta un contrato o formato, **Necesita consultor**.
12b. **¿Cambia una fuente de un archivo generado o de un hash de referencia?** La rama del dueño de la fuente actualiza lo generado y su hash (`09` §4). Si la división mezcla dueños, corrígela antes de abrir carriles. Un hash de referencia nuevo ausente del diseño requiere al consultor.
13. **¿Reutiliza lo que ya existe?** Antes de aprobar, busca en `src/` y `tests/` funciones o tipos que ya hagan lo que la tarea pide (`rmath`, `fnv1a`, `input_shaping`, `atomic_file`, `PlayerSettings`, `screen_layout`, las tablas de teclas, los mundos de `car_worlds.h`…). Si el prompt o la tarea llevan a duplicar algo, dilo con la ruta y la línea. Nada genérico nuevo «por si acaso».
14. **¿Se juzga conduciendo?** → Que el informe diga cómo hace Lucas el A/B en el mismo ejecutable (una tecla, el archivo del coche de `master` al lado), o por qué no se puede.

15. **Umbrales, referencias, premisas y paradas** (desde el lote 5; `tramo-fisica` paró cinco veces por esto en el lote 4):
    - cada umbral lleva su fuente en el texto: una medida ya hecha, un requisito de `03` o un presupuesto con todos sus términos. Sin fuente, el criterio es «medir e informar» y el umbral se fija después con la cifra;
    - un criterio mide una sola cosa: lo demás se apaga, o se compara con una referencia medida en la misma pasada que comparta todo menos lo que se prueba (escrito);
    - una tarea de física o geometría nueva lleva su tabla de premisas (cómo se comprueban y qué pasa si son falsas), que el carril comprueba primero;
    - la lista de paradas es corta y escrita: falla un criterio de resultado (lo que nota el jugador, los tiempos de cuadro, la reproducibilidad) o una premisa. Lo demás es «Lista con avisos».
    → Resuelve umbrales de diagnóstico, contradicciones internas del prompt, orden de tareas y ajustes reversibles conforme a `05` y `02`. Devuelve cada «decisión técnica» y su motivo para el fragmento y la revisión al cierre. Conserva los criterios de resultado y las barreras.
16. **¿Algún test copia una cifra que calcula otro carril?** Un hash, un tiempo o un número de pasos de una grabación o de una geometría que no es de la tarea. → Que compruebe la forma o una relación (por ejemplo, que el tiempo sale de los pasos), y que la cifra exacta la fije el carril dueño de su fuente. Si no, cuando ese carril cambie su fuente, la fusión falla en un test que no puede tocar. Origen: en el lote 6, `replay.info_stage_v8`, `replay.run_stage_pass` y `replay.stage_v8` copiaban el hash del suelo y la pasada de `stage_lazadas.rrec`, que cambia con el formato 2.
17. **¿Algún test excluye casos?** → Que fije cuántos excluye y su peor valor, y que falle si cualquiera de los dos empeora. Una exclusión sin tope deja pasar el test vacío: si el criterio que marca los casos se rompe, lo excluye todo. Origen: en el lote 6, los tests de la costura de `formato-2` pasaban con los 1692 lados de `lazadas` en aviso (reserva del verificador).

18. **¿Es una decisión de gusto?** Un color, un tamaño, un texto de pantalla, un valor por defecto, un tiempo de animación. → Si `docs/agentes/criterio-de-lucas.md` la cubre, no es un «Necesita consultor»: el carril decide según ese documento y pone el valor en su informe. Lo que cambia `01`–`05`, o cómo se siente el coche, sigue siendo de Lucas o del consultor.

19. **¿Se ve en pantalla?** → Que el encargo diga si la pieza es provisional o definitiva, qué vista de `docs/agentes/direccion-artistica.md` §6 la enseña y qué verá Lucas antes y después. Simplificar «por estilo» no es un motivo: o se gana algo en pantalla, o se da el coste medido. Los tests en verde no cierran una tarea visual.
20. **¿El límite viene de una pieza provisional?** (triángulos del interior, árbol de medida, distancia de dibujo, colores por superficie). → No se hereda: se mide en la escena de verdad.

**Formato de `<tarea>-revision.md`:**
- veredicto: **Adelante**, **Adelante con cambios** o **Necesita consultor**;
- los cambios numerados, cada uno con su motivo y, si hay, su cifra;
- lo que no cambia.

## 2. Después del plan del carril

1. ¿Aplica todos los cambios de la revisión?
2. ¿Están las cifras calculadas? Comprueba al menos dos a mano: fórmulas, signos y unidades.
3. ¿La tabla de regímenes está completa?
4. ¿Cambia algo que no le toca (rutas, decisiones, umbrales)? **Los umbrales y los valores esperados no se relajan sin una razón física explicada.**
5. ¿Hay preguntas del carril? Resuelve lo técnico menor conforme a `09` §3.1. Devuelve las demás preguntas con sus motivos para que el director las agrupe y aparque la tarea afectada (§3.2 de `09`).
6. **Cada utilidad nueva del plan** (función, tipo o archivo de ayuda) lleva una línea: qué buscó en el código y por qué no sirve lo que hay. Sin esa línea, **Aprobado con cambios**.

**Formato de `<tarea>-revision-plan.md`:** **Aprobado**, **Aprobado con cambios** o **Necesita consultor**, con los cambios numerados.

## 3. Verificación (verificador)

1. `tools/ci/comprobar.ps1` en Release y en Debug, con los tests completos y no por partes.
2. **Cada test nuevo mide lo que dice:**
   - rompe a propósito lo que mide (un signo, un campo del SaveState) y comprueba que falla;
   - después, déjalo como estaba.
3. **Un test que deja de medir** (por ejemplo, el coche ya parado antes del pulso) se arregla o se quita explicándolo; nunca se queda pasando sin medir.
4. **Rendimiento:**
   - `rally_replay run tests/data/recordings/bench_lap.rrec --bench 10` (≤ 0,5 ms por paso de media);
   - si la tarea dibuja, las draw calls y la CPU de render de la escena que diga el lote.

   Compara con la fila anterior de `progreso.md`.

4b. **Medidas sin teclas al escritorio.** Se mide con las opciones de medida del juego (`--bench-*`, `--golden`) y con grabaciones pasadas por `rally_replay`, nunca enviando teclas o clics a las ventanas: en el lote 3, una medida automática tecleó en una ventana de Lucas. Si una medida necesita entrada de verdad, va a la prueba de Lucas, con lo que hay que mirar.
5. **Informe en `<tarea>-verificacion.md`:** **Pasa** o **No pasa**, con las cifras.

## 4. Determinismo (revisor-determinismo)

Se activa si la rama toca `src/sim`, `src/gen`, `src/net`, `src/game` o `src/io`, o si cambia la huella, el hash de la telemetría o `tests/data/recordings`.

1. **Matemática** solo por `rmath`; aleatorios solo con PCG32; nada de `<random>`, `rand()` ni `unordered_*` en `src/sim`, `src/gen`, `src/net` ni `src/game`; ni reloj en `src/sim`, `src/gen` ni `src/game` (la red recibe el tiempo como argumento). Es lo que comprueba `cmake/CheckSimRules.cmake`.
2. **Nada se añade ni se quita de Jolt** tras `seal()`. Cero reservas nuestras en el paso (test del contador de `operator new`).
3. **Todo estado nuevo de la simulación entra en el SaveState,** también el de `src/game` que lo necesite (acciones, cambio de host). Para cada campo nuevo, comprueba que existe un test que falla si se quita.
4. **Huella, reservas de Jolt, hash de la telemetría y `kSimVersion`:**
   - si cambian, el informe del carril tiene que decir por qué;
   - la huella tiene que ser igual en Debug y en Release;
   - las grabaciones de `tests/data/recordings` tienen que estar regeneradas.
5. **Nada de la simulación lee la plataforma, el render ni el audio.**
6. **Informe en `<tarea>-determinismo.md`:** **Pasa** o **No pasa**, con la línea de cada problema.

## Lecciones de los lotes

- **Lote 10.** Un test que pasa no prueba que el gesto del jugador funcione: «vaciar» pasaba sus tests y Lucas no consigue usarlo. En las tareas de entrada, el revisor pide un criterio con el gesto real (ratón, mando y teclado) y la orden que debe quedar en el registro.
- **Lote 10.** Los criterios escritos como cociente necesitan un suelo absoluto cuando las cifras son pequeñas (`stage_exits` 1a, `stage_world`).
- **Lote 10.** Las rutas de archivo se resuelven siempre con `resolve_data_path`. El verificador prueba el exe lanzado desde su carpeta y desde la raíz (`--car`, lote 10).
- **Lote 10.** Un cambio de la física se mide antes de aplicarlo (`manejo-medida` → `manejo-1`): evitó tocar el embrague, que no habría arreglado nada.
- **Lote 11. Comparaciones.** Si un criterio debe cumplirse para cada entrada, presenta el resultado de cada pareja y el recuento de casos comparables, excluidos y fallidos. Fija el gesto, el tiempo de corte y qué ocurre si solo termina una de las dos pasadas. Una mediana sirve de resumen.
- **Lote 11. Ventanas.** Mide cada nivel durante el mismo número de pasos. Guarda aparte la primera vez que se alcanza el objetivo. Incluye los regímenes difíciles y señala en qué casos el mecanismo nunca llegó a actuar.
- **Lote 11. Entrada e interfaz.** Reproduce el gesto desde la lectura del mando hasta la orden registrada y el texto que ve el jugador. Prueba que se detectaría un cambio en el dibujo. Si el caso ya pasaba antes del arreglo, separa la protección añadida del síntoma que sigue sin reproducirse.
- **Lote 11. Archivos y formato.** Conserva los bytes UTF-8 al editar fuentes en Windows. Revisa el diff también después de deshacer las roturas de prueba. Antes del formato, añade por ruta solo los nuevos archivos propios que deban versionarse. Revisa el índice y deja fuera `mensajes/`.
- **Lote 11. Alcance de las pruebas.** Comprueba que entra la muestra válida de mayor tamaño y que las pruebas atraviesan la misma función que se usa en la ejecución real. Deben fallar si se vacía esa función.
- **Incidencia del 2026-12-18. Entorno de git.** Una prueba que crea repositorios temporales limpia ella misma las variables `GIT_*` y lo demuestra con un repositorio testigo (`ci_barreras.aislamiento`). Si `comprobar.ps1` dice «heredadas de git», no se rodea: se lanza desde PowerShell.
- **Lote 12.** Contrastar la geometría con la carga física a ambos lados de cada umbral. Incluir el extremo de llegada a una junta y repetir la misma carretera con un nudo redundante que desplace las muestras. Comprobar el par de posiciones junto con la medida.
- **Lote 12.** Medir el tiempo y el pico de memoria de una entrada normal y acotar el espacio que se reserva antes de rechazar una entrada degenerada. En un lazo, el número de pares cercanos puede crecer con el cuadrado de las muestras. Usar cálculos y controles pequeños para evitar agotar la memoria.
- **Lote 12.** En datos de carretera, dejar junto a cada percentil la fuente, la base de muestra, la resolución y las exclusiones. Una comparación entre modelos de elevación mide su discrepancia. Para conocer el error respecto a la calzada hace falta otra referencia.
- **Lote 12.** Al probar una opción por defecto, cubrir una instalación nueva, un archivo antiguo sin la clave y una elección explícita guardada. En repeticiones con otro coche, comprobar la relación de los hashes con la misma entrada y lanzar también desde fuera de la raíz.
- **Lote 12.** Al revisar pruebas que crean repositorios temporales, comprobar que el propio proceso de prueba aísla `GIT_DIR`, `GIT_WORK_TREE` y otras variables que redirijan Git. Verificar el repositorio efectivo de destino y comparar entorno, `core.bare` y referencias de la copia real antes y después de la tanda.
