# E1 · Núcleo del generador: diseño

Enfoque aprobado por Lucas el 2026-12-22 (apartados 1–4 de `mensajes/e1/diseno-e1-2026-12-22.md`), con sus cinco condiciones y la revisión de Codex (`mensajes/e1/contraste-codex/`). Prompts aprobados el mismo día a las 18:21. Este documento sustituye a aquel. Los encargos están en `docs/prompts/fase-4/e1-*.md`.

## 1. Qué es

De una semilla, una región, una superficie y unos kilómetros sale una montaña de unos 8 × 8 km con valles, crestas, collados y a veces mar. Se busca por dónde pasaría una carretera, se talla en la ladera y se conduce. **El terreno existe antes que la carretera.**

- **Forma:** sube a un collado por una vertiente y baja por otra. La cornisa y el valle vienen después.
- **Longitud:** hasta 15 km en 8 km de lado; hasta 30 km en 12.
- **Superficie:** una por tramo. **La tierra es la prioridad;** también grava y asfalto.
- **Tiempo:** 10 s como máximo, no de media, para 15 km en el equipo mínimo, desde pedirlo hasta conducir, con los reintentos dentro.
- **Aspecto:** paisajes ricos, expresivos y naturales. El estilo poligonal no pone techo al detalle.

**No trae:** vegetación de adorno ni luz (muestra de arte y fase 6), garantía de calidad de cada semilla (E2), superficies por rueda (E3), cruces (E5), pueblos ni puentes (E6).

## 2. Condiciones de Lucas

1. La carretera mide lo pedido y no se cruza ni comparte recorrido. **≥ 95 de 100 semillas originales**, contadas sobre el eje final.
2. Se mide con el analizador del banco, y las semillas fallidas se enseñan con su motivo.
3. **Hito 1: diez mapas de semillas consecutivas, y su aprobación, antes de la física.**
4. Ambición artística sin techo por la palabra «low-poly».
5. El encuadre del conductor es provisional (`docs/prompts/fase-4/maqueta-cabina.md`).

## 3. Qué está comprobado

El primer prototipo solo permitía 15 km en **5 de 24** semillas; lo encontró Codex. El segundo elige la meta mientras busca y prohíbe a la bajada pisar la subida: **100 de 100**, 82 al primer intento. Con el analizador del banco da 7,66 cambios/km y 0,72 horquillas/km (montaña real: 7,98 y 0,64; tierra: 7,48 y 0,36).

**Correcciones a lo que dije antes:**
- Los «8,5 cambios/km» del primer diseño salían de un contador mío que da un tercio de más. No es un objetivo.
- El tiempo no está ganado: solo relieve y búsqueda pasan de 10 s en 9 de las 100 semillas (peor caso, 24,3), medido en mi máquina y no en el i3-8100. Falta el suelo.
- **La frenada tras la meta.** El motor añade 250 m rectos, y en 22 de 50 semillas se clavaban en la ladera. Deslizando el tramo sobre el trazado y reintentando, **las 100 semillas tienen sitio para frenar en los dos extremos,** 79 al primer intento. Lo hace la tarea 2.
- A 30 km no caben bien dos vertientes opuestas en 12 km. A esa longitud no se exige.

**Sin comprobar:** el eje con radios y pendientes limitados, los desmontes, que se vea o no la curva siguiente, y si divierte.

## 4. Piezas

| Pieza | Dónde | Tarea |
| --- | --- | --- |
| `TerrainBase`, ficha de región | `src/sim/terrain_base.*`, `data/regions/` | 1 y 7 |
| Corredor | `src/gen/corridor.*` | 2 |
| Eje y reintentos | `src/gen/axis_fit.*` | 3 |
| Herramienta `rally_gen_tool` y mapas | `tools/gen/` | 4 |
| Suelo contra el terreno | `src/sim/stage_ground.*` | 5 |
| Formato 3 | `src/sim/stage_axis.*` | 6 |
| Dónde van rocas, bosques y muros | `src/sim/stage_objects.*` | 8 |
| Terreno hasta el horizonte, rocas, bosques y muros a la vista | `src/platform/` | 9 |
| Pedir y jugar una semilla | `src/platform/` | 10 |

El terreno va en `sim` y no en `gen` porque hace falta al cargar, y `rally_sim` no puede depender de `rally_gen`.

**El tramo se basta solo.** El `.stage` lleva la carretera entera y los valores de su región; el terreno se rehace desde ahí. Una grabación o el PC del copiloto no dependen de tener la misma ficha de región.

## 5. Orden e hitos

1 → 2 → 3, con la 4 al lado → **hito 1** → 5 → 10 → **hito 2** → 8 y 9 → **hito 3**. La 6 y la 7 no esperan al hito 1, y tienen que estar antes de la 5. Las rocas, los bosques y los muros los coloca la 8 y los dibuja la 9.

| Hito | Qué hace Lucas | Horas hasta ahí |
| --- | --- | --- |
| 1 · Mapas | Mira diez semillas seguidas en tierra, con las fallidas a la vista | 32–54 |
| 2 · Conducir | Tres de las diez primeras, sobre suelo sin adornos | 58–102 |
| 3 · Con paisaje | Lo mismo con horizonte, mar, rocas y bosques que esconden curvas | 70–124 |

**Total: 70–124 h.** Eran 62–112. Suben el corredor, el eje y el visor por las condiciones 1 y 2 (4–5 h), el dibujo de rocas y bosques, que no tenía dueño (3–5 h), y la repetición de grabaciones con terreno (1–2 h). Las dos últimas salen de la revisión de Codex.

## 6. Riesgos

1. **Que el eje pierda el ritmo del corredor** al limitar radios y pendientes. El hito 1 mide el eje.
2. **Los desmontes** (tarea 5): lo más incierto. Por eso va detrás de la aprobación.
3. **El tiempo.** El relieve y la búsqueda ya se comen 10 s en 9 de cada 100 semillas, y el objetivo es para todas.
4. **Que un paisaje abierto deje ver todas las curvas.** Se mide en la tarea 8; el límite es de E2.
