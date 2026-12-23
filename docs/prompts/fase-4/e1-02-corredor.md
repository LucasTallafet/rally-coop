# E1-2 · `corredor`: por dónde pasa la carretera

Carril **sim**. 8–13 h. Riesgo alto. Depende de la tarea 1. Antes, `e1-comun.md` y `mensajes/e1/contraste-codex/informe.md` §2.

## 1. Qué hace

Sube a un collado por una vertiente y baja por otra, con **la longitud pedida, sin cruzarse y sin pasar dos veces por el mismo sitio.** Es la condición que Lucas ha puesto por delante de todas.

## 2. Contrato

`src/gen/corridor.h`:

```cpp
struct CorridorRequest { double length_m; double turn_cost; double smoothing_m; std::uint64_t seed; };
struct CorridorResult {
    Reject reject;                       // None si hay corredor
    std::vector<PlanPoint> points;       // cada 4 m, ya suavizado; si falla, lo último que haya
    double pass_s;                       // dónde queda el collado
};
class CorridorSearch {
public:
    CorridorSearch(const sim::TerrainBase&, const CorridorRequest&);
    CorridorResult attempt(int k);       // k = 0…7; el mismo k da siempre lo mismo
};
```

- **Cada llamada prueba un candidato y no reintenta.** El bucle está en `generate_stage` (`e1-comun` §3). Lo caro que comparten dos intentos, como la primera bajada de un collado, se puede guardar mientras no cambie el resultado.
- `points` mide **la longitud pedida más 40 m** de recorte para el ajuste.

## 3. Cómo (lo que ha funcionado)

1. **Collados:** nodos con dos sectores que suben y dos que bajan, por encima de la mediana de cota, separados entre sí. Se ordenan y se prueban en orden.
2. **Primera bajada:** búsqueda de menor coste desde el collado, con estado (celda, dirección de 16). Se guarda lo recorrido. **La meta no se fija antes:** es el primer punto bajo que se alcanza con los metros que tocan.
3. **Zona prohibida:** las celdas a menos de unos 50 m de la primera bajada, salvo los primeros 90 m junto al collado.
4. **Segunda bajada:** sale en dirección contraria. Hasta 15 km, su meta queda a 100° o más de la primera, vista desde el collado. Por encima, el ángulo solo se mide y se informa.
5. **Suavizado** de la polilínea y **ventana** de la longitud pedida, deslizándola sobre el trazado sobrante (§3b).
6. **Comprobación final** sobre lo suavizado: longitud, cruces, separación y vertiente.

**Coste:** longitud, pendiente (barata hasta el límite de la región, cara después, porque la carretera puede cortar el terreno), ladera transversal y giro. Un límite duro de pendiente dejaba sin ruta a la mitad de las semillas.

**El collado del prototipo sale siempre en el centro** (entre el 49 y el 51 % en 80 de 100 semillas): todos los tramos se parecerían. Sortea el reparto entre el 35 y el 65 %.

### 3b. Los extremos del tramo

El motor prolonga el tramo **en recta**: 20 m antes de la salida y 250 m tras la meta para frenar (`docs/02` §6.1). El prototipo no lo miraba, y con la ventana centrada **22 de 50 semillas** meterían la frenada en la ladera, con más de 15 m de desmonte.

- Busca una ventana cuyos **dos** extremos admitan 250 m rectos, porque en E9 el tramo se corre también de vuelta: a 14 m o más del resto de la carretera, y con ≤ 15 m entre el terreno y la mejor pendiente constante de hasta el 14 %. Entre las que valen, la de menos desmonte.
- **Comprobado con reintentos en 100 semillas** (`mensajes/e1/prototipo-2-extremos.cpp` y `prototipo-2-100-semillas-extremos.csv`): **valen las 100, en 7 intentos como mucho, y 79 al primero.** Tres fallaron por los extremos y se recuperaron: la 22 al quinto, la 45 al tercero y la 88 al segundo. Peor desmonte de la frenada: 7,5 m en la mitad de los casos y 13,7 el máximo.
- Hace falta trazado de sobra: pide a las bajadas alrededor de un 12 % más.
- Si ninguna ventana vale, `BadEnds`.

La puntuación por vistas y por curva oculta espera a la tarea 8 y a E2.

## 4. Criterios

| Criterio | Valor | Origen |
| --- | --- | --- |
| Semillas **originales** 1–100 a 15 km, en 8 intentos o menos: 15 040 m ± 10, sin cruces, ángulo ≥ 100° y los dos extremos del §3b | ≥ 95; intenta 98, porque el eje perderá alguna | Condición de Lucas. Prototipo: 100, con los extremos |
| Separación entre pasadas (\|Δs\| > 60 m), con los extremos del §3b | ≥ 14 m de eje a eje | Núcleo de 8 m, los 3,11 m de la capa 1 y 2,9 m para el ajuste del eje |
| 30 km, malla de 768, semillas 1–24, sin exigir vertientes opuestas | ≥ 22 sin cruces | Prototipo: 24. Exigiéndolas, 2 fallos en las 7 primeras y hasta 150 s |
| Cambios/km al pasar `turn_cost` y `smoothing_m` de técnico a rápido | De ≥ 7,5 a ≤ 4,5 | Prototipo: 7,66 y 4,28 |
| Posición del collado | Entre 35 y 65 %, y más de 10 puntos entre el primer y el último decil | Variedad |
| Tiempo, con los reintentos dentro | ≤ 3 s en todas | `e1-comun` §6. El prototipo no lo cumple |

**Para el tiempo:** cola por cubetas con el coste entero, parar en la primera meta válida, y descartar pronto los collados sin salida. Si no basta, búsqueda en 32 m y afinado en 16 m, midiendo que no cambia el resto de la tabla.

Los cambios por km se miden exportando los puntos y pasándolos por `tools/stages/analyze.py` con el perfil `map`. **No escribas otro contador de curvas:** el mío daba 9,9 donde el del banco da 7,4.

## 5. Tests

Cruce a propósito, pasada pegada, ruta corta y misma vertiente: cada uno da su motivo. `attempt(3)` da lo mismo pidiéndolo solo que después de los anteriores. Resultado idéntico en Release y Debug. 8 semillas en ctest; las 100, en un diagnóstico aparte cuyo CSV va al informe: semilla, motivo, intentos, contadores, longitud, separación, ángulo, reparto y tiempo.

**Paradas:** menos de 95 semillas válidas tras dos enfoques, o una premisa de la tarea 1 que no se cumple.

## 6. No hagas

Ni cornisa ni valle como formas aparte: vienen después. Ni ramales. No llames a `validate_geometry`: pide un eje y es de la tarea 3. No bajes la separación para llegar a 95.
