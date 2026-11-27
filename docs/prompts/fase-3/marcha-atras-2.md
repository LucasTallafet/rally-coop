# Tarea `marcha-atras-2` (lote 9, carril sim): control de tracción a baja velocidad y marcha atrás por debajo de 14 km/h

Reglas comunes: `docs/prompts/fase-2/comun.md` (§13 dentro del lote). Contratos: `mensajes/lote-9.md` §2. Autonomía: `mensajes/lote-8.md` §5.

## Por qué

- **Fallo conocido** (`marcha-atras`, lote 8). Con el control de tracción en «bajo» o en «alto», con el gas mantenido en N y la R engranada rodando hacia delante a 4–6 km/h:
  - el coche se queda casi quieto unos 15 s;
  - las ruedas giran hacia atrás con 5,4–5,7 m/s de deslizamiento;
  - el control corta el motor a 2260–2780 rpm.
  
  Ya pasaba en 1ª rodando hacia atrás. Lucas probó la marcha atrás con el control en «bajo» (`20261127-130129.rrec`) y notó que «le cuesta acelerar si no suelto el acelerador»: es este fallo.
- **Lucas pide el umbral en 14 km/h** (`05`, 2026-11-27).

## Parte 1: diagnóstico del control de tracción (su informe antes de cambiar nada; no es una parada)

1. Reproduce el fallo con una prueba guionizada: R engranada a 6 km/h hacia delante con gas a fondo, y 1ª engranada rodando hacia atrás a 6 km/h, con el control apagado, en «bajo» y en «alto».
   - Registra paso a paso el deslizamiento que ve el control (cociente y velocidad de deslizamiento), la velocidad de la carcasa, la fuerza longitudinal, el corte del motor y las rpm.
2. Di por qué el control corta sin parar. Hipótesis del consultor, sin medir: a velocidad casi nula, el cociente de deslizamiento no significa nada, y el amortiguamiento de la carcasa anula la fuerza.

## Parte 2: el arreglo

- Lo que salga del diagnóstico. La forma habitual: por debajo de unos 10 km/h, el control actúa sobre la velocidad de deslizamiento y no sobre el cociente, y no corta cuando la rueda gira en contra del sentido de la marcha (el coche va hacia un lado y la marcha hacia el otro).
- El valor de partida lo decides tú y lo justificas con las cifras.
- No cambia el control por encima de 20 km/h: un test lo fija comparando con el de hoy en una aceleración en grava.

## Parte 3: marcha atrás por debajo de 14 km/h

- La constante de `marcha-atras` pasa de 6 a 14 km/h: N → R en los dos modos, y 1ª → N en automático.
- **Las premisas se repiten a 14 km/h:**
  - engranar R rodando hacia delante a 14 km/h, con gas 0 y a fondo, y rodando hacia atrás, no lleva el motor por debajo de 0 ni por encima del limitador ni da NaN;
  - el embrague patina y para el coche.
- **Medir e informar:** cuánto tarda en pararse y empezar a ir hacia atrás, con el pico del par del embrague, a 6, 10 y 14 km/h.
- **Si a 14 km/h el pico del embrague o la deceleración pasan de lo que el coche aguanta** (fija tú el límite con lo medido), es una parada con las cifras. Lucas decide entonces entre bajar el umbral o aceptar el golpe.
- **El texto de «Bajar marcha»** (`drive_keys.cpp` y `docs/teclas.md`) es de plataforma. Si el hook no te deja, apúntalo en el informe; lo cambiará `ajustes-plataforma`.

## Contratos

- `kSimVersion` sube de 7 a 8.
- Si cambia la huella, actualízala y dilo en el commit.
- Si cambia el hash de alguna sesión de `docs/manejo/` además de `20261014-165348`, es una parada con las cifras.

## Criterios (`tests/sim/`, Release y Debug)

1. Con el control en «bajo» y en «alto», tras engranar R a 6 km/h hacia delante con gas a fondo, el coche empieza a ir hacia atrás en el mismo tiempo que con el control apagado, ±20 %.
2. Lo mismo en 1ª, rodando hacia atrás.
3. Por encima de 20 km/h, el control da lo mismo que hoy, dentro de la tolerancia que fijes.
4. A 13,9 km/h, N → R engrana; a 14,1 km/h, no (en los dos modos y en los dos sentidos). En automático, 1ª → N igual.
5. Reproducibilidad en verde.

Para la prueba de Lucas, deja dicho en el informe qué probar: la marcha atrás a 14 km/h con el control apagado y en «bajo», y si 14 km/h le parece bien.

## Paradas

- Las de la parte 3.
- Una sesión más de `docs/manejo/` cambia.
- Un test de otro carril falla.
