# Tarea `tramo-largo` (lote 8, carril sim): el tramo de 3–5 km escrito a mano

Reglas comunes: `docs/prompts/fase-2/comun.md`; su §13 vale dentro del lote. Contratos: `mensajes/lote-8.md` §2. Autonomía: `mensajes/lote-8.md` §5 (decides, informas y solo paras por lo que dice abajo). Criterio de gusto: `docs/agentes/criterio-de-lucas.md`.

Sale en la oleada 1, a la vez que `velocidad-referencia`. No compartís archivos: tú tocas `data/stages/` y tus tests en `tests/sim/`; ella toca código nuevo de `src/sim/`.

## Por qué

Es el contenido central del corte vertical (`docs/04`, fase 3): «un tramo de 3–5 km escrito a mano con crestas, curvas tapadas y horquillas». Sin él no se puede juzgar la fase 3 ni contestar la pregunta 4 de la prueba del lote 7 («elegir la nota con prisa»). `lazadas` (1,15 km) es un tramo de pruebas, no un tramo.

## Qué hacer

1. **Un archivo nuevo, `data/stages/sierra.stage`, en formato 2, con `[irregularity]`.** El nombre del tramo, `name = Sierra (prueba)`; si prefieres otro, lo decides tú. Entre 3,5 y 4,5 km. Inspirado en el ritmo de un tramo de montaña real, el de Medina Azahara (`tools/stages/datos/informe.md`, `medina_azahara.json`): unos 7–8 cambios de dirección por km, radio mínimo mediano de unos 45 m (p10 de unos 20 m), ángulo mediano de unos 80°, pendiente mediana del 7–8 % (p90 de unos 11 %) y 2–4 horquillas por cada 3 km. No hay que copiarlo: el tramo es inventado y se escribe con las primitivas del formato.
2. **Tiene que tener, y el informe dice en qué `s` está cada cosa:**
   - al menos dos crestas con una curva detrás (curva tapada), y una cresta seguida de una recta, donde un 6 se puede cantar «sobre cresta»;
   - al menos tres horquillas, una de ellas un par (lazada), como en `lazadas`;
   - una secuencia rápida (notas 5 y 6 enlazadas) y una lenta y técnica (notas 2 y 3 con «y»);
   - curvas que se cierran y que se abren (clotoides de curvatura no constante y asimétricas: `docs/01` §7.3);
   - un salto de verdad, marcado como tal en el informe (cresta corta que despega a la velocidad de referencia), si cabe sin forzar el trazado;
   - grava en la mayor parte, un tramo de tierra y uno de asfalto en mal estado, que es la irregularidad con la escala por `s` (`05`, 2026-11-12, «Asfalto en mal estado»);
   - una subida y una bajada con desnivel parecido al real (del orden de 150–250 m en total);
   - salida y meta en rectas de al menos 80 m.
3. **Irregularidad:** las cinco componentes de hoy, con amplitudes del orden de las de `lazadas_irregular`, y un trecho en mal estado con escala ×1,5. Las líneas nuevas de `irregularidad-b` (baches, roderas, tabla de lavar) **no las pongas**: las añade esa tarea cuando llegue. Donde haya pasadas apiladas (las lazadas), apaga la irregularidad entre los brazos, como en `lazadas_irregular`, y explica en un comentario por qué, con las secciones medidas (sin cifras que no hayas medido: el comentario falso de `lazadas_irregular` se corrigió en el cierre del lote 7).
4. **Comentarios del archivo:** qué es cada parte del esqueleto, como en `lazadas.stage`.
5. **Que se pueda elegir en el juego:** con `--tramo data/stages/sierra.stage`. No cambies el tramo por defecto del modo tramo (lo decide Lucas tras probarlo).

## Contratos

- No tocas `lazadas.stage` ni `lazadas_irregular.stage`, ni ningún hash que exista.
- Sin código nuevo en `src/sim/`, salvo que el formato no permita algo de la lista de arriba. En ese caso, lo más pequeño, y dilo en el plan.
- Los hashes de tu tramo (texto, suelo, estado) van en tus tests de `tests/sim/`; `irregularidad-b` los actualizará.

## Criterios (tests en `tests/sim/`, Release y Debug)

1. El tramo carga: sin errores del validador de geometría, con los avisos de la costura contados y con su peor valor fijado (criterio 17 de `criterios-revision.md`). Ningún aviso nuevo de un tipo que `lazadas` no tenga sin una línea en el informe.
2. Longitud, número de cambios de dirección por km, radio mínimo mediano y p10, número de horquillas y pendiente p90 medidos sobre el tramo cargado, con la misma definición del analizador (`src/game/direction_changes.h`, 5°), dentro de ±30 % de los de Medina Azahara, salvo las horquillas (al menos 3). La tabla va en el informe.
3. El conductor de test completa el tramo sin salirse, con y sin irregularidad (el mismo que completa `lazadas` en 88,1 s). Si no puede en una horquilla, la horquilla se abre hasta que pueda y el informe lo dice; no se toca el conductor de test.
4. Hash del suelo con y sin irregularidad fijados; el suelo sin irregularidad es el del mismo texto quitando la sección (la función de `irregularidad` del lote 7).
5. Coste, sin umbral, que se informa: tiempo de carga, número de secciones (frente a `lazadas`), memoria, y CPU del dibujo con `--bench-stage --tramo data/stages/sierra.stage` desde la raíz del repo (media y p99).

## Premisas

| Premisa | Cómo se comprueba | Si es falsa |
| --- | --- | --- |
| El formato 2 permite todo lo de la lista con primitivas | Escribir el esqueleto | Lo que no quepa, fuera, y dilo |
| La carga de 3,5–4,5 km cabe en unos segundos | Medir | Informa; si pasa de 10 s, parada |
| El conductor de test sabe completar un tramo con varias horquillas | `lazadas` | Criterio 3 |

## Paradas

- La carga pasa de 10 s o de 500 MB.
- Para cumplir la lista hay que cambiar el formato de tramo.
- Un test de otro carril falla.

Lo demás, decisiones tuyas con su línea en el informe.
