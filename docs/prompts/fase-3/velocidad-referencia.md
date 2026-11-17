# Tarea `velocidad-referencia` (lote 8, carril sim): velocidad de referencia y perfil de velocidad

Reglas comunes: `docs/prompts/fase-2/comun.md`; su §13 vale dentro del lote. Contratos: `mensajes/lote-8.md` §2. Autonomía: `mensajes/lote-8.md` §5. Criterio de gusto: `docs/agentes/criterio-de-lucas.md`.

Sale en la oleada 1. Detrás de ti van `irregularidad-b` (sus límites) y `bot-copiloto` (los grados de las notas): tu interfaz es su contrato, así que déjala clara y pequeña.

## Por qué

`docs/04`, fase 3: «velocidad de referencia y perfil de velocidad». `docs/01` §5.1 define las notas por la velocidad de paso en grava seca, y el paso 1 de este lote le pone cifras: 6 ≥ 130, 5 105–130, 4 85–105, 3 65–85, 2 45–65, 1 < 45 km/h; H, giro ≥ 135° y < 45 km/h. La irregularidad necesita saber a qué velocidad se pasa cada punto para limitar lo que da (`05`, 2026-11-17, «Capa de irregularidad, parte B»). El piloto IA de la fase 4 la usará al 90 % (`docs/02` §6.4).

## Qué hacer

1. **Un perfil `v_ref(s)` por tramo**, en `src/sim`, puro, determinista (por `rmath`), calculado una vez al cargar el tramo y guardado por puntos de `s` a un paso fijo (tú eliges el paso; de partida, 1 m). Desde el esqueleto, sin la irregularidad (la irregularidad no cambia las notas: `mensajes/lote-7.md` §2.2):
   - **límite lateral:** con el radio del eje y el peralte, en grava seca de referencia: `v² = g·R·(μ + tan θ)/(1 − μ·tan θ)`, con un μ de referencia que sale del neumático del coche de referencia a carga nominal (dilo en el plan: el del 205 de `data/cars/`, o una constante si el coche no debe entrar). Recta: el tope de velocidad del coche de referencia;
   - **pasada hacia delante y hacia atrás:** aceleración y frenada limitadas (de partida, 4 m/s² acelerando, que baja con la velocidad, y 7 m/s² frenando en grava) y combinadas con el lateral por la elipse de adherencia, para que no se frene en mitad de una curva a tope;
   - **crestas:** en un alzado convexo, `v² · κ_v ≤ g` (que el coche no despegue), salvo donde el tramo marque un salto; si el formato no tiene cómo marcar un salto, todo lo que despegue lo es, y se informa como «salto» con su `s`.
2. **Por cambio de dirección** (la definición de `src/game/direction_changes.h`): la velocidad mínima del perfil dentro de él, su `s` y el ángulo total. Con eso, cualquiera saca el grado de la escala del paso 1. La función que da el grado (escala → nota) es pequeña: ponla donde vaya a vivir mejor (sim o juego; tu plan lo decide), pero solo en un sitio.
3. **Tiempo de referencia del tramo:** la integral de `ds / v_ref`. Para `lazadas`, `lazadas_irregular` y, si está fusionada, `sierra`.
4. **Nada en pantalla:** el dibujo es de plataforma y esta tarea no lo toca. El informe propone qué mostrar en el depurador (F3) más adelante.

## Contratos

- No cambia nada del paso de la simulación: ni la huella, ni `kSimVersion`, ni los hashes de los tramos.
- Sin reservas en el paso; se calcula al cargar.
- Sin dependencias de la plataforma ni del render.

## Criterios (tests en `tests/sim/`, Release y Debug)

1. En una curva circular de radio R sin peralte y larga, la velocidad del perfil es la del límite lateral (fórmula) a ±1 %; con peralte θ, la de la fórmula con θ.
2. Ante una curva tras una recta larga, el perfil baja con la frenada de referencia y no más (pendiente `dv²/ds` acotada), y sube después con la aceleración.
3. En una cresta de radio vertical conocido, la velocidad no pasa de `√(g/κ_v)`.
4. En `lazadas`: el grado que sale para cada uno de sus seis cambios de dirección, en una tabla en el informe, junto a lo que cantó Lucas en los registros del lote 7 si coincide algún ancla (100: «6 izquierda», 390: «2 izquierda», 520: «1 izquierda», 828,85: «1 izquierda»; eran pruebas del dial, no cantos de verdad: solo orientan). Las dos horquillas dan H.
5. El tiempo de referencia de `lazadas` es menor que los 88,1 s del conductor de test, y el informe da los dos.
6. Determinismo: el perfil sale igual bit a bit dos veces y en Debug y Release.
7. Coste de calcularlo al cargar para `lazadas` y para un tramo sintético de 30 km (sin umbral, se informa).

## Premisas

| Premisa | Cómo se comprueba | Si es falsa |
| --- | --- | --- |
| El esqueleto da curvatura y peralte por `s` sin construir la malla | El código del tramo | Construye lo mínimo, y dilo |
| Un μ de referencia de grava seca razonable sale del modelo del neumático | La curva del neumático a carga nominal (`rally_replay tire-curves`) | Constante con su motivo |

## Paradas

- La interfaz que necesitan `irregularidad-b` o `bot-copiloto` obligaría a meter la velocidad de referencia en el paso de la simulación.
- Un test de otro carril falla.

Lo demás, decisiones tuyas con su línea en el informe.
