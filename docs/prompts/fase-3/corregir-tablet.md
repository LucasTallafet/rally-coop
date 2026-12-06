# Tarea `corregir-tablet` (lote 10, carril plataforma): corregir desde la tablet

Reglas comunes: `docs/prompts/fase-2/comun.md` (§13 dentro del lote). Contratos: `mensajes/lote-10.md` §2. Autonomía: `mensajes/lote-8.md` §5. Criterio de gusto: `docs/agentes/criterio-de-lucas.md`.

Sale con `corregir-notas` fusionada (`05`, 2026-12-04, «Corregir notas»). Las órdenes «corregir» y «borrar esta» llevan **el ancla exacta de la nota**, tal como llega en `NotesState`: el host no busca la más cercana.

## Qué hacer

1. **El cursor (↑/↓, la cruceta) recorre también las curvas que ya tienen nota.** Por defecto sigue yendo a la siguiente sin nota, y L3 e Inicio lo devuelven ahí.
   - «La nota del cursor»: la que tiene el ancla en el cambio de dirección del cursor, con la misma regla de hoy ([s_start − `kNoteSlackBefore`, s_end]). Con varias, la que llegó la última.
   - Sobre una curva con nota, la tablet lo marca y enseña lo que dice la nota (el contenido que trae `NotesState`).
2. **Cantar con el cursor sobre una curva con nota manda «corregir»** con el ancla de esa nota. El destello de `ajustes-plataforma` sale en la nota corregida. Después, el cursor vuelve a la siguiente curva sin nota.
3. **Borrar:**
   - una pulsación manda «borrar esta» con el ancla de la nota del cursor, si está sobre una con nota; si no, «borrar la última», como hoy;
   - mantenido 1 s, vacía todas, como hoy.
4. **El botón de borrar de la tablet, más grande** (Lucas: «la barra para borrar es demasiado pequeña»). Tamaño de partida: el doble de alto que hoy, y la acción mantenida de 1 s se ve llenarse.
5. **En el panel del conductor:** la nota corregida sale en su sitio, sin tachar. Sin pitido de «nueva» si su posición en la fila no cambia.

## Criterios (`tests/platform/`, sin ventana; Release y Debug)

1. Con mando, teclado y ratón: con el cursor sobre una nota, cantar manda «corregir» con el ancla exacta de esa nota; sin nota, «curva».
2. Borrar con el cursor sobre una nota manda «borrar esta» con su ancla; sin ella, «borrar la última». Mantenido 1 s, vaciar.
3. Una nota con el ancla 15 m antes del s_start de su cambio de dirección cuenta como «la nota del cursor».
4. Después de corregir, el cursor vuelve a la siguiente sin nota.
5. `count_key_conflicts` da 0, y `docs/teclas.md` coincide con la tabla.

Para la prueba de Lucas, deja dicho en el informe qué probar: corregir el lado de una nota cantada, borrar la del cursor, vaciar, y si el botón de borrar se ve bien.

## Paradas

- Un test de otro carril falla.
