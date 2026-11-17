# Tarea `marcha-atras` (lote 8, carril sim): test de 2 µs a relativo y marcha atrás por debajo de 6 km/h

Reglas comunes: `docs/prompts/fase-2/comun.md`; su §13 vale dentro del lote. Contratos: `mensajes/lote-8.md` §2. Autonomía: `mensajes/lote-8.md` §5. Criterio de gusto: `docs/agentes/criterio-de-lucas.md`.

Sale con `irregularidad-b` fusionada, porque las dos tocan `kSimVersion` y van en serie.

## Parte 0: el test de 2 µs, a relativo (su propio commit, el primero de la rama)

`stage_track`, «a step costs at most 2 us…», usa un umbral absoluto de tiempo que falla cuando otra copia está compilando. Ya ha parado dos verificaciones. Va contra la lección «los umbrales de rendimiento se comparan con una referencia medida en la misma pasada».

Pásalo a relativo: frente a la carretera de prueba de la 2.6b, medida en la misma ejecución. El margen lo fijas tú y lo justificas con lo medido. Si no hay una referencia razonable, pásalo al grupo de pruebas de rendimiento, el que no corre con otra compilación en marcha.

## Parte 1: marcha atrás yendo muy despacio (P12 de la revisión de controles)

**Hoy** (`update_gearbox`): bajar de N a R exige `in.stopped`, es decir, \|v\| < 2 km/h (`kGearStopSpeed`). En automático, bajar de 1ª a N también. Subir de R a N no tiene límite.

**Qué cambia:**
- N → R en los dos modos, y 1ª → N en automático, con \|v\| (el mismo módulo de la velocidad del cuerpo que hoy) **por debajo de 6 km/h** en lugar de 2. Vale rodando hacia delante o hacia atrás.
- El resto de la caja no cambia:
  - en secuencial, 1ª → N sigue sin límite;
  - las marchas hacia delante siguen con `fits`;
  - R → N sigue sin límite.
- Los 6 km/h son un valor de partida sin medir (lo que Lucas llama «muy despacio»). Es una constante de la simulación: no va en el archivo del coche ni es un ajuste del jugador. Tú eliges si reutilizas `kGearStopSpeed` con otro valor o creas una constante nueva. Comprueba antes dónde se usa.
- El texto de «Bajar marcha» en `drive_keys.cpp` cambia con el umbral nuevo. Es de plataforma: si el hook no te deja, apúntalo en el informe para `limpieza`.

**Premisas (se comprueban antes de cambiar nada):**

| Premisa | Cómo se comprueba | Si es falsa |
| --- | --- | --- |
| Engranar R rodando hacia delante a 6 km/h no lleva el motor por debajo de 0 ni por encima del limitador, ni da NaN: el embrague (`Launch`) patina y frena el coche | Prueba guionizada en la carretera de prueba: 6 km/h hacia delante, N → R con acelerador 0 y a fondo, registrando `engine_omega`, el par del embrague y la velocidad paso a paso | Parada, con las cifras |
| Rodando hacia atrás a 6 km/h, engranar R no pasa el motor del limitador | La misma prueba, hacia atrás | Parada |

**Medir e informar (no son paradas):** el tiempo hasta pararse y empezar a ir hacia atrás tras engranar R a 6 km/h hacia delante, con acelerador 0 y a fondo, y el pico del par del embrague.

## Contratos

- Si cambia la huella, la actualizas y lo dices en el commit. Si cambia el resultado de alguna simulación, `kSimVersion` sube uno más (de 6 a 7).

## Criterios (tests en `tests/sim/`, Release y Debug)

1. A 5,9 km/h, N → R engrana; a 6,1 km/h, no. En los dos modos, hacia delante y hacia atrás.
2. En automático, a 5,9 km/h, 1ª → N engrana; a 6,1 km/h, no.
3. En secuencial, 1ª → N sigue sin límite de velocidad.
4. La reproducibilidad, en verde.

## Paradas

- Las premisas.
- Un test de otro carril falla.

Lo demás, decisiones tuyas con su línea en el informe. Para la prueba de Lucas (5 min), deja dicho en el informe qué probar: salirse en una horquilla y dar marcha atrás sin esperar a pararse del todo, en automático y en secuencial, y decir si 6 km/h es «muy despacio».
