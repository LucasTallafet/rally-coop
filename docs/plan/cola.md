# Cola de trabajo

Del consultor. Actualizada el 2026-12-23. El director toma de aquí la siguiente tarea **lista** de un carril libre (`09-agentes.md` §5). El estado real de cada tarea está en `mensajes/lote-<N>/estado.md`, no aquí. El primer registro con estas reglas es el **13**.

**Lista** = prompt escrito y dependencias fusionadas. **Diseño** = falta un documento del consultor. **Lucas** = falta una decisión o una prueba suya.

## 1. Tareas

| Orden | Tarea | Épica | Carril | Horas | Depende de | Necesita a Lucas | Estado |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | `manejo-3a` · `manejo-3a-coche.md` | 2.10 | sim | 2–3 | — | No | Lista |
| 2 | `manejo-3b` · `manejo-3b-direccion.md` | 2.10 | plataforma | 5–7 | 1 para terminar | **Sí: prueba de manejo** | Lista |
| 3 | `banco-manejo` · `banco-manejo.md` | 2.10 | herramientas (Codex) | 6–10 | — | No | Lista |
| 4 | E1-1 `relieve` · `e1-01-relieve.md` | E1 | sim | 8–14 | 1 | No | Lista tras la 1 |
| — | `manejo-3c`: control de tracción, freno en grava y ángulo máximo de las ruedas | 2.10 | sim | 6–10 | Prueba de la 2 y evidencias de Codex | **Sí** | Diseño. Cuando esté lista, pasa por delante de la siguiente de E1 en simulación |
| 5 | `muestra-arte` · `muestra-arte.md` | Arte | plataforma | 22–35 | — | Sí, en sus dos paradas | Lista |
| 6 | `medir-tiempos` · `medir-tiempos.md` | Método | herramientas (Codex) | 3–5 | — | No | Lista |
| 7 | E1-4 `visor` · `e1-04-visor.md` | E1 | herramientas (Codex) | 6–10 | E1-1 para empezar; E1-3 para terminar | **Sí: es el hito 1** | Con dependencias |
| 8 | E1-2 `corredor` · `e1-02-corredor.md` | E1 | sim | 8–13 | E1-1 | No | Con dependencias |
| 9 | E1-3 `eje` · `e1-03-eje.md` | E1 | sim | 10–17 | E1-2 | No | Con dependencias |
| 10 | E1-7 `celdas` · `e1-07-celdas.md` | E1 | sim | 3–5 | E1-1 | No | Con dependencias |
| 11 | E1-6 `formato-3` · `e1-06-formato-3.md` | E1 | sim, y 1–2 h de juego al final (§4b) | 6–11 | E1-1 y E1-3 | No | Con dependencias |
| — | **Puerta: `mensajes/respuestas/e1-hito-1.md` con el sí de Lucas** | E1 | — | — | E1-4 | **Sí** | Lucas |
| 12 | E1-5 `suelo-relieve` · `e1-05-suelo-relieve.md` | E1 | sim | 14–26 | Puerta, E1-6 y E1-7 | No | Detrás de la puerta |
| 13 | E1-10 `jugar-semilla` · `e1-10-jugar-semilla.md` | E1 | plataforma | 3–6 | E1-5 | **Sí: es el hito 2** | Detrás de la puerta |
| 14 | E1-8 `objetos` · `e1-08-objetos.md` | E1 | sim | 4–8 | E1-5 y E1-7 | No | Detrás de la puerta |
| 15 | E1-9 `terreno-lejano` · `e1-09-terreno-lejano.md` | E1 | plataforma | 8–14 | E1-6 y E1-7 para empezar; E1-8 para terminar | Sí, en las vistas | Con dependencias |
| 16 | `maqueta-cabina` · `maqueta-cabina.md` | Arte | plataforma | 4–7 | — | Sí: elige disposición | Lista; en un hueco de plataforma, antes de modelar el interior |
| 17 | Conducir `cordoba-final.stage` y decir si parece una carretera de verdad | E8 | — | 0,5 | — | Sí | Lucas. Codex ya comprobó que se recorre entera |
| 18 | E9, puntuación, dos pasadas y daños | E9 | juego, sim y plataforma | 23–36 | — | No, hasta su prueba | Diseño: es lo siguiente del consultor |
| 19 | E10, reglajes: frenada y carácter | E10 | sim, juego y plataforma | 9–16 | `manejo-3c` y `banco-manejo` | Sí, en su prueba | Diseño: al cerrar la 2.10 |
| 20 | E3, superficies por rueda | E3 | sim y plataforma | 30–55 | — | No, hasta su prueba | Diseño: después de E9 |

Los prompts están en `docs/prompts/fase-4/`; los de E1 empiezan por `e1-comun.md`, y su diseño es `docs/plan/e1-diseno.md`.

**Las tareas de detrás de la puerta no se abren aunque el carril esté libre.** Mientras se montan los mapas y Lucas los mira, el de simulación hace E1-7 y después E1-6, y el de plataforma puede tomar el terreno de E1-9 cuando estén las dos (`e1-comun.md` §10). Los revisores de diseño aplican las tres precauciones de `e1-comun.md` §9.

**El manejo va por delante** (Lucas, 2026-12-23): sin un coche que se deje conducir, ningún tramo se puede juzgar. La 2.10 se cierra con las tres `manejo-3`; no uses el prompt antiguo de la fase 2. En cuanto estén fusionadas `manejo-3a` y `manejo-3b`, se congela una copia para la prueba de Lucas, sin esperar a un hito ni al resto de la cola, y mientras tanto E1-1 sigue.

## 2. Épicas

| Épica | Horas | Puede empezar | Lo que falta antes |
| --- | --- | --- | --- |
| E0 · Banco y validador, capa 1 | En marcha | — | Cerrar el lote 12 |
| E1 · Núcleo del generador | 70–124 | Con el lote 12 cerrado | Nada hasta el hito 1; después, el sí de Lucas a los mapas |
| E2 · Validador, capas 2–4, y piloto IA | 30–50 | Con E1 terminada; la capa 2, con el trazado de E1 | Diseño |
| E3 · Superficies mixtas, variaciones laterales y contaminación | 30–55 | Ya, con tramos a mano | Diseño |
| E4 · Copiloto: panel, cuaderno, notas en la tablet y tablet 3D | 30–60 | Tras la sesión a dos | **Bloqueada:** `05` dice hoy que las notas no se dibujan en la tablet. Ninguna tarea toca eso hasta que cambie |
| E5 · Ramales limitados | 46–90 | Cuando el generador haga buenos tramos | El gancho va en E1 |
| E6 · Travesías y puentes sencillos | 40–75 | Con E1 terminada | Diseño |
| E7 · Pentágonos y configuración | 20–40 | Con E1 y E2 | Diseño |
| E8 · Carretera real | 10–20 | Ya: hay un ensayo que carga entero | La opinión de Lucas (tarea 17) |
| E9 · Sesión: puntuación, dos pasadas y daños | 23–36 | Ya, con `sierra` | Diseño |
| E10 · Reglajes | 9–16 | Con la 2.10 cerrada | Diseño |

**E9 es nueva.** El reparto del 2026-12-18 dejó fuera piezas que `04` pone en la fase 4 y que ninguna épica cubría.

## 3. Contratos que valen para todas

- **Versiones:** formato de tramo, 3 (E1). `kSimVersion`, 10, la primera tarea que cambie un resultado; la fija el revisor de la división. Protocolo de red y formato de grabación: cada cambio, un número, y nunca dos ramas a la vez con el mismo.
- **La forma del mundo es de sim** (`data/regions/`) **y el aspecto, de plataforma** (`data/looks/`). Ningún archivo de `src/sim` ni `src/gen` lleva colores.
- **`lazadas` y `sierra` no cambian** ni un bit de su suelo mientras E1 esté abierta.
- **Una tarea que se ve** cumple `docs/agentes/direccion-artistica.md` y dice si es provisional o definitiva.

## 4. Hitos jugables

| Hito | Qué juega Lucas | Con qué |
| --- | --- | --- |
| Manejo | Cinco perfiles: el coche nuevo con los tres modos de dirección | `manejo-3a` y `manejo-3b` |
| Muestra de arte | 400 m con luz, sombras, bruma, roca y vegetación; la puntúa | `muestra-arte` |
| Mapas de E1 | Diez semillas seguidas en tierra, con las fallidas a la vista | E1-1 a E1-4 |
| Primeros tramos generados | Tres de las diez primeras, conducidas | E1-5 y E1-10 |
| Primera sesión completa | Dos pasadas con puntuación y daños | E9 |
