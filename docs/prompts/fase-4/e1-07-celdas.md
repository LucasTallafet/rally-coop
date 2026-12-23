# E1-7 · `celdas`: de qué está hecho el terreno

Carril **sim**. 3–5 h. Riesgo bajo. Depende de la tarea 1. No espera al hito 1, y **la 5 la espera a ella**. Antes, `e1-comun.md` y `docs/agentes/direccion-artistica.md`.

## 1. Qué hace

Cada celda de 16 m dice su geología, cuánta tierra tiene encima y cómo de húmeda es. Con eso, el talud sabe si es roca o tierra (tarea 5), las rocas y los bosques salen donde toca (8), y el dibujo tiene de dónde sacar variación natural (9) en vez de pintar por superficie.

## 2. Contrato

```cpp
struct TerrainCell { std::uint8_t geology; std::uint8_t soil; std::uint8_t moisture; bool sea; };
TerrainCell TerrainBase::cell(double x, double z) const;
double TerrainBase::cut_slope(double x, double z) const;   // tan de la pendiente estable del talud
```

- **Geología:** de 2 a 4 tipos por región, en la ficha, cada uno con su pendiente estable. Manchas de cientos de metros con bordes irregulares, y estratos por altura si el tipo lo dice. Córcega: granito rojizo, granito claro y esquisto.
- **Suelo:** fino en crestas y pendientes fuertes, grueso en vaguadas y pies de ladera. Sale de la pendiente y del agua que drena, no de otro ruido suelto.
- **Humedad:** del agua que drena, la orientación y la distancia al mar.
- **Mar:** por el nivel de la región. Hay costa si alguna orilla queda dentro del terreno; en Córcega, en parte de las semillas y no en todas.

**Ningún color, ni nombre de color, en `src/sim`, `src/gen` ni `data/regions`.** El aspecto va en `data/looks/`, de la plataforma.

## 3. Criterios

- `cell` y `cut_slope`: sin reservas y ≤ 0,2 µs. `kTerrainVersion` no sube, porque el relieve no cambia. La geología entra en los valores de la región y cambia el hash: se regeneran los `.stage` de formato 3 que haya. **Solo puede cambiar su `[terrain]`:** relieve y eje, los mismos bits que aprobó Lucas o que verá en el hito 1. Compruébalo con las semillas 1–10.
- Semillas 1–20 de Córcega: todos los tipos de geología ocupan entre el 10 y el 70 %; entre el 30 y el 70 % de las semillas tiene mar. Es la ficha la que se ajusta.
- Correlaciones que se comprueban: suelo medio en el 10 % más empinado menor que en el 10 % más llano; humedad media en vaguadas mayor que en crestas.
- Un mapa por capa, de las semillas 1 a 4, en tu `mensajes/`.

**Paradas:** ninguna.

## 4. No hagas

Ni vegetación ni objetos. No añadas campos «por si acaso»: si la tarea 8 o la 9 necesitan otro, lo piden.
