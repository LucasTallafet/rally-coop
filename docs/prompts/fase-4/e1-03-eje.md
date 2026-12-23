# E1-3 · `eje`: del corredor a una carretera de verdad

Carril **sim**. 10–17 h. Riesgo alto. Depende de la tarea 2. Antes, `e1-comun.md` y `docs/02` §6.1.

## 1. Qué hace

Convierte la polilínea en rectas, clotoides y arcos, con alzado, peralte, ancho, superficie e irregularidad, y lo escribe como texto `.stage`. **Lo que apruebe Lucas en el mapa es este eje, no el corredor.**

## 2. Contrato

`src/gen/axis_fit.h`:

```cpp
struct AxisRequest { double length_m; sim::Surface surface; std::uint64_t seed; };
struct AxisResult { Reject reject; std::string stage_text; AxisStats stats; };
AxisResult fit_axis(const sim::TerrainBase&, const CorridorResult&, const AxisRequest&);

struct GeneratedStage {
    Reject reject; int attempts;
    std::array<int, kRejectCount> rejects;      // de todos los intentos
    std::vector<PlanPoint> last_corridor;       // para el visor; vacío con NoPass
    std::string stage_text; AxisStats stats;
    std::shared_ptr<const sim::StageTrack> track; // el que ya ha pasado build
};
GeneratedStage generate_stage(std::shared_ptr<const sim::TerrainBase>, const StageRequest&);
```

**`generate_stage` tiene el único bucle de reintentos** (`e1-comun` §3): `attempt(k)` → `fit_axis` → `validate_geometry` → `StageTrack::build`, y al primer fallo, el `k` siguiente. **El relieve entra hecho y no se vuelve a calcular en ningún intento;** con el formato 3 se pasa a `build` (tarea 6, §4).

Escribe **formato 2** hasta que la tarea 6 añada `[terrain]`. La capa 1 y `StageTrack::build` ya lo leen.

## 3. Planta

- Curvatura **continua** en todo el tramo: clotoide entre recta y arco y entre arcos. Pieza mínima, 5 m. R ≥ 8 m.
- A menos de 8 m del corredor. El ajuste acumula deriva: corrige por anclas cada pocos cientos de metros, no al final.
- **Longitud exacta,** ±1 m. Los dos extremos acaban en recta de 10 m o más: el motor prolonga en recta y con la pendiente del extremo, y un arco dejaría un salto de curvatura.
- **Las prolongaciones cuentan:** 20 m antes de la salida y 250 m tras la meta, y deja también 250 m útiles tras la salida, para la pasada de vuelta (E9). El corredor ya los ha buscado; comprueba que el ajuste no los estropea.
- **Defecto conocido del motor:** con R menos el núcleo entre unos 9,6 y 11,2 m, la banda actual rechaza curvas correctas si hay arcos seguidos de radios distintos o si cambia el ancho. En esa zona, un solo arco y ancho constante. Si aun así `build` falla, prueba el radio siguiente, cuenta el caso y sigue. Lo resuelve la tarea 5. Un tramo que `build` rechaza cuesta el doble que uno que acepta, porque la banda se intenta dos veces (lote 12): cuenta en el tiempo de los reintentos.

## 4. Alzado, peralte y ancho

- **Alzado:** el mejor perfil de PIV que sigue al terreno del eje **definitivo**. Límites de la capa 1: 16 % de pendiente, 150 m en crestas y 100 m en vaguadas. El terreno solo suavizado los incumple: en el prototipo, el 1 % peor llega al 17 %.
- **Movimiento de tierras:** |cota de la carretera − terreno| en el eje, con las prolongaciones: ≤ 5 m en el 95 % **de la longitud** y ≤ 15 m siempre, tanto si es desmonte como terraplén. La tarea 5 lo tendrá que tallar.
- **Peralte:** hacia el interior, según curvatura y velocidad de referencia, hasta el 5 % en asfalto y el 4 % en tierra y grava («estimado», del orden de `sierra`). Ritmo dentro del límite de la capa 1.
- **Semiancho:** 3,0 m en asfalto, 2,75 en grava y 2,5 en tierra, con variación lenta de ±0,3. «Estimado»: el banco no mide anchos.
- **Irregularidad:** los valores de `sierra.stage` para cada superficie. Si la validación los rechaza, baja la escala en esa zona y cuéntalo.

## 5. Criterios

| Criterio | Valor |
| --- | --- |
| Semillas originales 1–100, 15 km, **tierra**: válidas según `e1-comun` §2 | ≥ 95 |
| Lo mismo en asfalto y en grava, semillas 1–30 | ≥ 28 en cada una |
| Salto de curvatura en una junta | ≤ 1·10⁻⁶ m⁻¹ |
| Tiempo, con capa 1 y sin `build` | ≤ 0,5 s en todas |

**Ritmo, sin aprobado ni suspenso:** con `analyze.py`, perfil `clean` para el eje y también `map`, que es el comparable con el banco. Da por superficie los cambios/km, los giros, las horquillas/km y las pendientes, junto a las del banco. El 80 % de las carreteras del banco está entre 6,1 y 13 cambios/km; fuera de ahí, dilo al principio del informe. **No ajustes nada para clavar 8,5:** esa cifra mía estaba medida con otro contador. Con seis carreteras de tierra, el banco orienta y no decide.

**Riesgo principal:** que el eje pierda el ritmo del corredor al limitar radios y pendientes. Da la tabla antes y después del ajuste.

## 6. Tests

Longitud, continuidad (también en las prolongaciones), límites, terraplén de 16 m rechazado igual que un desmonte de 16, un ajuste que falla pasa al corredor siguiente y no al mismo, cada motivo de fallo, determinismo, y leer con `StageAxis::parse` lo que escribes sin perder un dígito. Rompe la corrección de deriva: tiene que fallar el de los 8 m.

**Paradas:** menos de 95 tras dos enfoques, o que el alzado no quepa en los límites sin pasar de 15 m de desmonte en más del 10 % de las semillas.

## 7. No hagas

No toques `StageGround`. No subas los límites de la capa 1. No cambies la superficie a mitad de tramo: es de E3.
