# `banco-manejo`: maniobras repetibles antes de cada prueba de Lucas

Carril: **herramientas** (Codex). 6–10 h. Riesgo bajo. Antes, `docs/prompts/fase-2/comun.md`.

## 1. Para qué

El 2026-12-23 Lucas jugó con el coche sin control de tracción, sin ABS y con la suspensión blanda sin saberlo, y le pareció incontrolable. Unas maniobras medidas de diez minutos lo habrían enseñado antes. Es la primera parte del pase previo (`09-agentes.md` §5, paso 9).

## 2. Qué es

`tools/handling/`, ejecutable `rally_handling` (C++, enlaza `rally_sim` y `rally_io`, sin ventana), y `tools/handling/report.py` (Python estándar).

`rally_handling --car <archivo> [--car <archivo>] --out <carpeta>` recorre maniobras × superficies × ajustes y escribe un CSV con una fila por caso. `report.py` hace un `informe.md`: la tabla de cada maniobra, coche contra coche, con lo que empeora arriba.

**Punto de partida:** `banco-recta.cpp`, `banco-giro.cpp`, `banco-direccion.cpp` y `banco-mano.cpp`, de `mensajes/manejo-2026-12-23/`. Son del consultor y van sin limpiar: sirven las maniobras y las medidas, no el código. `mensajes/` no viaja en git: léelos en la copia principal.

## 3. Maniobras

| Maniobra | Qué se mide |
| --- | --- |
| Recta: 0–100, 100–0, y frenadas al 50, 75 y 100 % | Tiempo, metros, g y tiempo con ruedas bloqueadas |
| Volante al 25, 50, 75 y 100 %, sin gas | g laterales, guiñada, y qué porcentaje de volante da más agarre |
| Medio volante y gas a fondo | β máxima y a los cuántos segundos pasa de 35° |
| Giro y freno a fondo | g laterales, metros y β |
| **Pulso de volante y soltar,** con y sin gas | β máxima y a los 3 s: ¿se recoge solo? |
| Freno de mano de 0,15 a 0,5 s y soltar, sin gas, con medio y a fondo | Cuántas veces se endereza, ángulo girado y velocidad de salida |
| Cambio de lado (izquierda, derecha y centro) | β máxima y lo que tarda en volver a menos de 5° |

A 50, 80, 110 y 130 km/h donde tenga sentido; en asfalto, tierra, grava, nieve y arena; en llano y en una rampa del 8 %. Ajustes: control no, bajo y alto; ABS sí y no; suspensión blanda, media y dura; F6 sí y no; los tres modos de dirección.

**No es el producto de todo.** Los ajustes por defecto, con todas las maniobras; de cada uno de los demás, solo las maniobras a las que afecta. Menos de cinco minutos en total.

El modo de dirección vive en `rally_loop` (`manejo-3b`). Si aún no está fusionada, deja el parámetro fuera y añádelo después: no copies la fórmula.

## 4. Criterios

- Dos ejecuciones dan el mismo CSV.
- Reproduce las cifras de los bancos del consultor con un 10 % de margen, o explica por qué no. Los míos son de gcc.
- Cada fila lleva coche, ajustes, `kSimVersion` y commit.
- `report.py` tiene tests en `tests/tools/` con datos escritos a mano: mejora, empeora, igual, caso que falta.
- **No hay umbrales de «bueno» o «malo»:** enseña cambios. Decidir es cosa del consultor.

**Paradas:** ninguna.

## 5. No hagas

Ni un conductor automático, ni tramos reales, ni un ajuste automático de parámetros.
