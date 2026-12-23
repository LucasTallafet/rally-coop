# E1-1 · `relieve`: el terreno existe antes que la carretera

Carril **sim**. 8–14 h. Riesgo medio. Depende del cierre del lote 12. Antes, `e1-comun.md`.

## 1. Qué hace

De una región y una semilla sale un trozo de montaña con valles, crestas, collados y, si la región lo dice, mar. Es la base de todo lo demás: el corredor, el suelo, el dibujo lejano y las vistas.

## 2. Contrato

`src/sim/terrain_base.h`. Va en `rally_sim` porque el suelo lo necesita al cargar y `rally_sim` no depende de `rally_gen`.

```cpp
struct RegionParseResult { bool ok; std::string error; };          // «línea N: …»
RegionParseResult parse_region(const std::string& text, RegionSpec& out);

class TerrainBase {
public:
    static std::string build(const RegionSpec&, std::uint64_t seed, int cells, TerrainBase& out);
    double height(double x, double z) const;   // continua, con derivada continua, sin reservas
    bool sea(double x, double z) const;
    double node(int i, int k) const;           // la malla de 16 m, sin el detalle
    double drainage(int i, int k) const;       // m² que desaguan por el nodo
    std::uint64_t hash() const;                // malla, región y versión
    static int builds();                       // cuántas veces se ha calculado en este proceso; solo para tests
};
```

- Malla de 16 m, 512 × 512 nodos (768 × 768 para más de 15 km), centrada en el origen del tramo.
- `height` = malla interpolada + detalle de menos de 64 m de onda, calculado al vuelo. **Una sola función** para la física y el dibujo.
- `data/regions/corsica.region`: amplitud, longitudes de onda, iteraciones y fuerza de la erosión, talud máximo, nivel del mar opcional y límites de trazado. Cada valor, con su origen o «estimado».
- `write_region(spec)` escribe los valores que cambian el terreno y `parse_region` los relee con los mismos bits: la tarea 6 los guarda dentro del tramo. Los límites de trazado van en una sección aparte, que solo usa el generador.

## 3. Cómo

1. **Relieve inicial** con ruido de varias octavas. Es una función aparte, y la erosión parte siempre de él: 0 y N iteraciones tienen que salir de la misma montaña. El prototipo no lo dejaba claro y por eso la comparación sin y con erosión se puso en duda.
2. **Desagüe:** las cuencas cerradas se abren excavando su salida, no rellenándolas. Rellenar deja llanuras con rayas (`mensajes/e1/diez-mapas-prototipo-2.png`).
3. **Erosión fluvial implícita** (incisión por área drenada) con límite de talud. Unas 20 iteraciones en el prototipo.
4. **Rayas de la rejilla:** el agua en 8 direcciones deja surcos paralelos. Corrígelo en el reparto del agua, no difuminando el resultado.

## 4. Criterios

| Criterio | Valor | Origen |
| --- | --- | --- |
| Mismo hash en Release y Debug, dos veces seguidas | Igual | Regla del proyecto |
| Llanos artificiales: zonas seguidas de más de 4 celdas con pendiente < 0,5 % que no son mar | 0 en 100 semillas | Defecto visto en el prototipo |
| Surcos de rejilla: tiras de 12 nodos o más alineados en una de las 8 direcciones con la misma pendiente (±2 %) | ≤ 1 por semilla de media | Ídem; si la medida no los detecta en el prototipo, propón otra |
| Collados (nodos con dos lados que suben y dos que bajan a 160 m) por encima de la mediana de cota, en la mitad central | ≥ 3 en 95 de 100 semillas | Los necesita la tarea 2 |
| Tiempo de `build`, 512 × 512, i3-8100 | ≤ 1,5 s en todas | `e1-comun` §6 |
| `height` | 0 reservas; ≤ 1 µs | Se llama millones de veces al construir el suelo |

Tests: los de la tabla con 8 semillas en Release (las 100, en un diagnóstico que no va en ctest), continuidad de `height` y de su derivada en las aristas de la malla, errores de la ficha con su línea, mar activado y desactivado.

## 5. Informe

Un mapa sombreado de las semillas 1 a 4, sin y con erosión, como PGM/PPM en tu `mensajes/`.

**Paradas:** una regla de reproducibilidad que no se puede cumplir, o una sola causa que deje el tiempo por encima de 4 s. Nada más.

## 6. No hagas

Ni geología ni suelo (tarea 7), ni carretera, ni dibujo. No optimices con hilos ni con AVX.
