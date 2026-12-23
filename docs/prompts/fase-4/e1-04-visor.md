# E1-4 · `visor`: diez mapas para que decida Lucas

Carril **herramientas** (lo puede hacer Codex). 6–10 h. Riesgo bajo. Empieza con la tarea 1 y termina con la 3. Antes, `e1-comun.md`.

## 1. Qué hace

**Es el hito 1.** Lucas mira diez semillas seguidas en cinco minutos y dice si esas carreteras le convencen, antes de gastar 14–26 h en la física.

## 2. Piezas

- **`tools/gen/`, ejecutable `rally_gen_tool`** (C++, enlaza las bibliotecas `rally_gen` y `rally_sim`, sin ventana; `rally_gen` ya es el nombre de la biblioteca): `rally_gen_tool --region corsica --seeds 1-10 --km 15 --surface dirt --out <carpeta>`. Llama a `generate_stage` y no reintenta por su cuenta. Por semilla: `.stage`, eje cada 5 m en CSV (para el ritmo), planta fina en otro CSV (para la separación, §4), malla del terreno y JSON con motivo, intentos, contadores, tiempos y medidas.
- **`tools/gen/report.py`** (Python estándar, sin red): lee eso y escribe `index.html`, que se abre con doble clic y sin conexión.

## 3. La página

Arriba, el resumen: pedidas, válidas, fallidas por motivo, intentos y tiempo (mitad, 95 % y peor).

Una ficha por semilla, **en orden y sin saltarse ninguna**:
- **mapa** sombreado con curvas de nivel cada 50 m y mar; la carretera, coloreada por pendiente; salida, collado, meta y un punto por kilómetro. Al ampliar se tiene que leer una horquilla;
- **perfil** de altura con el terreno debajo, para ver los desmontes;
- **cifras** junto a las del banco, de la misma superficie y de montaña: cambios/km, giros, horquillas/km, recta más larga, pendientes, radio mínimo y separación entre pasadas;
- **una semilla fallida sale en su sitio,** con su motivo en español, sus intentos y el trazado del último (el corredor, si no llegó a haber eje), no sustituida por otra. Con `NoPass` no hay trazado: el terreno y el motivo. Si el juego usaría la siguiente, lo dice: «semilla pedida 7 → efectiva 8».

Al final, la tabla de las 100 semillas del criterio, con las fallidas arriba.

## 4. Medir

- El ritmo sale **solo** de `tools/stages/analyze.py`, perfil `map`, el del banco, sobre el eje **definitivo**. Prohibido otro contador.
- **La separación,** de `analyze.plan_separation`, que es independiente de la capa 1. Se compara con `GeometryStats::min_axis_distance`, y para que midan lo mismo:
  - los puntos salen de `StageTrack::pose` entre `s_begin()` y `s_end()`, con las prolongaciones, y las dos con |Δs| > 50 m;
  - el paso es máx(0,5; mín(5; √(0,08·R))) m, que deja la cuerda a 1 cm o menos del arco. Con 5 m fijos, un arco de 8 m de radio perdería 39 cm;
  - si `min_axis_distance` es `kNone`, no hay dos partes cerca y no se compara.

  Una diferencia de más de 5 cm sale en rojo.
- `generate_stage` ya ha pasado `StageTrack::build`: no lo repitas.
- Las cifras del banco se leen de `montana.pace` y `bank.json`, no se copian a mano.

## 5. Entrega del hito

`mensajes/e1/hito-1/`, con:
1. `tierra/index.html`: semillas 1–10, 15 km, **tierra**. Es la que manda;
2. `asfalto/index.html` y `grava/index.html`: las mismas diez;
3. `resumen.md`, media página: válidas de 100, motivos, tiempos, movimiento de tierras (95 % y máximo) y lo que tú mirarías con lupa.

Las diez son las primeras. **No las elijas, ni cambies la región después de verlas sin decirlo.**

Preguntas para Lucas: ¿reconoces ahí tramos de rally? ¿Cuáles correrías y cuáles no, y por qué? ¿Falta variedad? ¿Seguimos con la física? El director guarda la respuesta en `mensajes/respuestas/e1-hito-1.md`.

## 6. Criterios

- Las tres páginas salen con una orden, y dos ejecuciones dan los mismos bytes salvo los tiempos.
- Tests en `tests/tools/`: una válida, una por cada motivo de fallo (datos escritos a mano), fallida sin sustituir, discrepancia de separación y falta de un archivo.
- El mapa de la semilla 1 lo abre y lo mira el verificador.

**Paradas:** ninguna, aparte de la de Lucas.

## 7. No hagas

Ni servidor, ni dependencias, ni 3D. No añadas puntuaciones de belleza: eso lo decide Lucas.
