# Tarea `irregularidad-b` (lote 8, carril sim): baches, roderas y tabla de lavar

Reglas comunes: `docs/prompts/fase-2/comun.md`; su §13 vale dentro del lote. Contratos: `mensajes/lote-8.md` §2. Autonomía: `mensajes/lote-8.md` §5. Criterio de gusto: `docs/agentes/criterio-de-lucas.md`. **Riesgo alto**, pero sin parada tras ninguna parte: las paradas son las de abajo.

Sale con `velocidad-referencia` fusionada. Detrás va `irregularidad-b-dibujo`, que dibuja lo que tú haces con la misma función.

## Por qué

Prueba del lote 7, pregunta 1: «algo mejor, pero la carretera todavía se siente y se ve bastante lisa». El consultor midió la telemetría de las seis pasadas A/B (`mensajes/lote-7-cierre-consultor.md` §1). Midió la vibración vertical de la carrocería por encima de 1 Hz, en ventanas limpias de 1 s, y la media es la mediana de las ventanas:

| Zona | Sin la capa | Con la capa |
| --- | --- | --- |
| s 0–640 | 0,45 m/s² rms | 0,64 m/s² rms |
| Entre los brazos (escala 0) | 0,53 m/s² rms | 0,49 m/s² rms |
| Recta de meta (×1,5) | 0,38 m/s² rms | 1,16 m/s² rms |

En grava hacen falta unos **1,5–3 m/s²**, y 3–5 en el mal estado. Las causas:
- **Todo lo que hoy añade la capa tiene ondas de 20 m o más:** a 90 km/h da menos de 1,2 Hz.
- **La ondulación tiene un tope de curvatura fijo:** con z'' ≤ 0,0033 m⁻¹ queda en z''·v² ≤ 0,21 g a 90 km/h.
- **Entre 8 y 20 m de onda no hay nada,** y en la banda de 2–8 m solo está el microrrelieve: 5–6 mm, igual con la capa que sin ella.

## Qué hacer

Componentes nuevas de la capa de irregularidad, por semilla (PCG) y con la escala por `s` de hoy. Todas las nota la rueda, por el mismo camino que el microrrelieve `h(s, t)` o por la malla. Tu plan decide cuál; lo que sea más corto de onda que la malla, por `h`.

1. **Baches sueltos:** hoyos y lomos de 3–8 cm de hondo o de alto, de 0,6 a 2 m de largo y de 0,5 a 1,5 m de ancho, con su `t`. Unos cuantos cada 100 m en grava, más con la escala de «mal estado». Que caigan más en la rodada que en el centro.
2. **Roderas:** las dos rodadas, 2–4 cm más bajas que el centro y que el borde, con un caballón de grava suelta en medio. Varían despacio con `s` y se apagan en las curvas cerradas, donde no hay una trazada única.
3. **Tabla de lavar:** ondulación de 0,4–0,8 m de onda y 1–2 cm, en las frenadas en grava y tierra. Una frenada es donde el perfil de `velocidad-referencia` baja.
4. **Banda media:** ondas de 8–20 m con amplitud de centímetros, para cubrir el hueco.
5. **Límites nuevos** (`05`, 2026-11-17): la ondulación y la banda media se limitan por la aceleración vertical que dan a la velocidad de referencia del sitio, `z''·v_ref(s)² ≤ a_v` (de partida, 0,5 g), y no por la curvatura fija de hoy. Los baches sueltos no se limitan así, porque son golpes a propósito: su hondo baja donde `v_ref` es alta, para que a esa velocidad la suspensión no haga tope (lo mides tú). El límite del eje (d'' ≤ 0,01) no cambia.
6. **Asfalto:** solo baches sueltos y banda media, con la escala de «mal estado» (`05`, 2026-11-12). Sin roderas ni tabla de lavar.
7. **El formato:** las líneas nuevas en `[irregularity]`, opcionales. Tu plan decide si caben en el formato 2 o hace falta el 3. **Un tramo sin las líneas nuevas da el mismo suelo bit a bit** (premisa P1, como en el lote 7). Añádelas a `lazadas_irregular.stage` y, si está fusionado, a `sierra.stage`, con valores que cumplan los criterios.
8. **La tecla U** sigue quitando toda la capa, también lo nuevo.

## Contratos

- `kSimVersion` 5 → 6. La huella de la zona no cambia: no tocas la zona ni el microrrelieve de la zona.
- Cambian los hashes de `lazadas_irregular` y de `sierra`. `lazadas` no cambia.
- Sin reservas en el paso: todo lo que se busque por `s` va en tablas hechas al cargar, de coste constante por consulta.
- Si el coste por paso sube más de un 10 % frente a hoy, va en el informe con la causa.
- Lo que nota la rueda sale de una sola función, que pueda llamar el dibujo (`irregularidad-b-dibujo`) sin enlazar Jolt en el render. El informe da su nombre y su coste por consulta.

## Criterios (tests en `tests/sim/`, Release y Debug)

1. **Vibración:** en `lazadas_irregular` con el conductor de test (y en `sierra`, si está), la aceleración vertical de la carrocería por encima de 1 Hz, en ventanas limpias de 1 s, cae en la mediana entre 1,5 y 3 m/s² en grava y entre 3 y 5 m/s² en el mal estado. Sin la capa (U) queda como hoy, ±10 %. El método es el del consultor:
   - el filtro de 1 Hz es restar la media móvil centrada de 1 s de `ay`;
   - las ventanas limpias son de 1 s, en carretera, con las cuatro ruedas apoyadas, con `impact` ≤ 0,15 m/s y `|ay|` ≤ 25 m/s² en ±1 s, y lejos de una recolocación.
   
   Si el conductor de test va mucho más despacio que una persona, mide también a la velocidad de referencia con un recorrido guionizado, y da las dos.
2. **Sin vuelos falsos:** fuera de los saltos que marca `velocidad-referencia`, el coche no tiene dos ruedas en el aire más de 0,1 s seguidos a la velocidad del conductor de test. La suspensión no hace tope en un bache a `v_ref` (compresión < máxima − margen; fija tú el margen).
3. **El conductor de test completa los dos tramos sin salirse.**
4. **Determinismo:** el mismo suelo dos veces y en Debug y Release. P1: un tramo sin las líneas nuevas da el suelo de hoy bit a bit.
5. **Límites:** en la tabla del tramo, `z''·v_ref²` de la ondulación y de la banda media no pasa de `a_v` en ningún punto (medido, ×1,02 como en el lote 7).
6. **Coste:** por paso y por consulta de la función de la rueda, frente a hoy.

## Premisas

| Premisa | Cómo se comprueba | Si es falsa |
| --- | --- | --- |
| La rueda puede notar formas de 0,4–2 m (el muestreo de la huella y los subpasos no las borran) | Prueba con un bache de 1 m a 20 m/s: la carga de la rueda responde | Parada, con las cifras |
| El conductor de test sigue completando los tramos con baches | Correrlo | Bajar amplitudes hasta que pueda; si hay que bajarlas por debajo del criterio 1, parada |
| Lo nuevo cabe sin cambiar la reserva de Jolt | Medir | Justifícalo en el plan |

## Paradas

- Las premisas que lo dicen.
- La huella de la zona cambia.
- Un test de otro carril falla.

Lo demás, decisiones tuyas con su línea en el informe, sobre todo los valores de partida de cada componente.
