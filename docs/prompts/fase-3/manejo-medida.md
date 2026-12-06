# Tarea `manejo-medida` (lote 10, carril sim): parte A de `manejo-1`, solo medir

Reglas comunes: `docs/prompts/fase-2/comun.md` (§13 dentro del lote). Contratos: `mensajes/lote-10.md` §2. Autonomía: `mensajes/lote-8.md` §5.

`manejo-1` es de riesgo alto: sus premisas se comprueban con cifras antes de construir, y el consultor fija sus umbrales con ellas (`claude/consultor-forma-de-trabajo.md` §3.1, reglas 1, 4 y 9). Esta tarea es esa parte A.

**Solo medida:**
- Nada que cambie la huella, la telemetría, las grabaciones o `kSimVersion` llega al commit final.
- Los prototipos se prueban en la copia y se quitan antes del commit, como en `marcha-atras-2`.
- Los tests nuevos que sirven de instrumento se quedan en `tests/sim`, pero no fijan cifras del coche que `manejo-1` vaya a cambiar: informan con `MESSAGE`.

**Lee antes:**
- el informe de `diagnostico-manejo` (`mensajes/lote-9/diagnostico-manejo/`), sobre todo §3, §4, §5 y §6;
- el de la parada de `marcha-atras-2` (`mensajes/lote-9/marcha-atras-2/marcha-atras-2-informe-parada.md`), con el prototipo A;
- `05`: las filas «Dirección» y «Freno de mano y marcha atrás», y el registro desde el 2026-11-28.

## Premisas de `manejo-1`: cómo se comprueban

| # | Premisa | Cómo se comprueba | Si es falsa |
| --- | --- | --- | --- |
| 1 | El prototipo A (sin amortiguamiento de la carcasa en el subpaso en que la huella se recorta) sigue quitando el ciclo con el código de hoy (umbral de 14 km/h, `kSimVersion` 8) | El arnés `traction control diagnosis…` de `marcha-atras-2`, con el prototipo puesto: pasos nulos, y el tiempo hasta 0,5 m/s con el control en «bajo» y en «alto» frente a apagado (R a 6 y a 13,9 km/h hacia delante con gas; 1ª desde parado; asfalto y grava). Y los hashes de las 13 grabaciones de los tests (6 sesiones y 7 de `tests/data`), con y sin él | Lo dices; el consultor decide antes de `manejo-1` |
| 2 | El embrague vuelve a «arranque» rodando cuando el motor baja de `open_rpm`, y cerrarlo a la velocidad de la caja no cala | Casos guionizados: 2ª a 30 km/h en grava, freno de mano 1 s y soltarlo con gas; frenada fuerte en 3ª hasta 15 km/h y gas. Tiempo «débil con gas» (la definición de `embrague.csv`) y rpm mínimas, hoy y con un prototipo. El freno de mano en 4×4 sigue desacoplando el embrague mientras está echado (`05`, «Freno de mano y marcha atrás») | Ídem |
| 3 | En la horquilla de R 17 de `sierra` (s 1263), la ayuda recorta lo que midió `diagnostico-manejo` (40–43 % con el mando a tope) | Un recorrido guionizado, con el conductor de test que ya haya, con el mando a tope, la ayuda encendida y apagada: recorte, ángulo aplicado, velocidad de entrada, deriva delantera y trasera, guiñada, y por dónde sale (`t` a la salida). Repite con la entrada frenando 1 s antes | Ídem |
| 4 | El alabeo es unas 4 veces menor que la cuenta por la conversión de las barras a Jolt | Círculo cuasiestático de 0,3 a 0,6 g, con las barras a 0 y a su valor, frente a m·a·h/K_φ, separando muelles y barras. Y el reparto de la transferencia lateral delante/detrás, hoy y con la conversión corregida | Si con las barras a 0 cuadra y con ellas no, es la conversión. Si no cuadra ni sin barras, es otra cosa: dila |
| 5 | Las dos variantes del turbo dan lo que se busca | Velocidad por marcha a 3000 y a 3500 rpm, con las relaciones de hoy y con la 1ª y la 2ª un 10 y un 15 % más cortas; y la marcha y las rpm de la salida de la horquilla de R 17 en cada caso | — |

## Informe

Para cada premisa:
- la cifra de hoy y la del prototipo, si lo hay;
- **una propuesta de criterio para `manejo-1`, con su fuente** (una medida de aquí, de `diagnostico-manejo` o de `marcha-atras-2`).

Con eso el consultor escribe `mensajes/lote-10/manejo-medida-respuesta.md`, que fija los criterios de `manejo-1`.

## Criterios (Release y Debug)

1. En verde, con huella, telemetría, reservas y `kSimVersion` sin cambios.
2. Cada premisa con sus cifras; ningún prototipo en el commit final.

## Paradas

- Un test de otro carril falla.
