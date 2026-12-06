# Tarea `manejo-1` (lote 10, carril sim): primer paquete de la 2.10

Reglas comunes: `docs/prompts/fase-2/comun.md` (§13 dentro del lote). Contratos: `mensajes/lote-10.md` §2. Autonomía: `mensajes/lote-8.md` §5. **Riesgo alto:** cambia el manejo, y lo juzga Lucas jugando (`CLAUDE.md`).

Sale cuando `grabaciones-v9` y `manejo-medida` estén fusionadas y el consultor haya escrito `mensajes/lote-10/manejo-medida-respuesta.md`. **Esa respuesta fija los criterios y manda sobre este prompt;** las cifras de aquí son de partida.

**Lee antes:**
- el informe de `manejo-medida` y la respuesta del consultor;
- el informe de `diagnostico-manejo` (`mensajes/lote-9/diagnostico-manejo/`);
- el de la parada de `marcha-atras-2` (`mensajes/lote-9/marcha-atras-2/marcha-atras-2-informe-parada.md`), con el prototipo A;
- `05`, desde el 2026-11-28, y las filas «Dirección» y «Freno de mano y marcha atrás».

## Qué hacer: una rama, cinco partes, un commit por parte, y **una sola subida** de `kSimVersion` (8 → 9) y de la huella, al final

1. **El ciclo de periodo 2 de la carcasa del neumático,** con el prototipo A de `marcha-atras-2` u otra solución si al medir sale mejor. Criterios de partida:
   - en el arnés `traction control diagnosis…`, 0 pasos nulos, y con el control en «bajo» y en «alto» el coche avanza en el mismo tiempo que sin el control, ±20 % (`marcha-atras-2`), tras engranar R a 6 y a 13,9 km/h hacia delante con gas, y al salir en 1ª desde parado en asfalto y en grava;
   - en las cuatro pasadas de Lucas de `sierra` del 27 de noviembre, repetidas con la versión 9: los pasos con el **módulo** de la fuerza por debajo de la mitad del de la «pura», con más de 1 m/s de deslizamiento y la pura ≥ 300 N (`diagnostico-manejo` §6), **medir e informar** frente a `trampa.csv`. Las pasadas ya no siguen la misma trayectoria, así que no deciden;
   - la prueba de derrape de la 2.x sigue pasando.
2. **El embrague que vuelve a «arranque» rodando** (causa 4 de M2):
   - rodando por encima de la velocidad que fije la respuesta (de partida, unos 10 km/h) con una marcha metida, el embrague no vuelve al modo de arranque: cierra a la velocidad de la caja;
   - **el freno de mano echado en 4×4 sigue abriendo el embrague** (`05`, «Freno de mano y marcha atrás»); al soltarlo rodando, cierra a la velocidad de la caja;
   - criterio de partida: 0 s de «débil con gas» a más de 15 km/h en los casos guionizados de `manejo-medida`, sin calar; en las pasadas de Lucas (`embrague.csv`), medir e informar.
3. **La ayuda de dirección en las horquillas** (`05`, 2026-12-04):
   - más giro permitido a baja velocidad (hoy la mezcla va de 15 a 30 km/h, `kAssistStartSpeed` y `kAssistFullSpeed`) y con el freno de mano, y sin recortar cuando la guiñada del coche ya sigue al giro;
   - lo que no cambia: activable, registrada como ayuda, nunca gira más de lo pedido ni cruza el 0, sin recorte en contravolante; y por encima de la banda nueva, lo mismo que hoy (un test que lo compare);
   - criterio: el que fije la respuesta con las cifras de la horquilla guionizada de `manejo-medida`;
   - **la fila «Dirección» de `05` es provisional hasta la fase 2: tu fragmento propone su texto nuevo** (la banda y lo del freno de mano) para el consultor.
4. **El alabeo,** solo si `manejo-medida` confirmó un fallo en la conversión de las barras a Jolt (y la respuesta lo pide):
   - corrige la conversión;
   - deja `data/cars/mid_awd_turbo_alabeo_antes.car`, con las barras que dan el alabeo de hoy, para que Lucas compare con `--car`;
   - si la corrección cambia el reparto de la transferencia lateral más de un 20 %, es una parada: va con M1.
5. **Dos variantes del turbo para comparar** (`05`, 2026-12-01, «Turbo (umbral)»), en `data/cars/`, sobre `mid_awd_turbo.car` ya con las partes 1–4:
   - `mid_awd_turbo_umbral3000.car`: `threshold_rpm` 3000 y `full_rpm` 4500;
   - `mid_awd_turbo_marchas_cortas.car`: 1ª y 2ª más cortas, en lo que diga la respuesta (de partida, un 10–15 %), con el umbral de hoy.
   
   Se cargan con `rally.exe --car data/cars/<archivo>` (ya existe, `src/main.cpp`), y F5 recarga el archivo.

## Contratos

- `kSimVersion` 9, huella, hash de la telemetría y las grabaciones de `tests/data/recordings/`: se actualizan en el último commit, que lo dice.
- Las grabaciones de formato < 8 se reescriben **sin cambiar de formato**, con la orden que dejó `grabaciones-v9` en su informe. `stage_lazadas.rrec`, como siempre.
- Las sesiones de `docs/manejo/` no se tocan: desde la versión 9 no tienen hash esperado (`grabaciones-v9`). Informa cuáles de las 55 cambian.
- Al terminar, todos los tests en verde, también los de otros carriles.
- Las reglas de la simulación, sin excepción: 240 Hz, `rmath`, nada que se añada ni se quite durante una pasada y sin reservas en el paso.

## Informe

Por cada parte:
- el antes y el después, con las cifras de `manejo-medida` y de `diagnostico-manejo`;
- el efecto en las pasadas de Lucas repetidas con la versión 9: tiempo, deriva sin pedales en las horquillas y tiempo «ahogado».

Para la prueba de Lucas, deja dicho qué probar:
- la ayuda encendida y apagada en la horquilla de R 17;
- el control de tracción en «bajo» y en «alto»;
- las dos variantes del turbo y, si existe, la del alabeo de antes;
- si se siente más «pesado» y si rota mejor.

## Paradas

- La de la parte 4.
- La prueba de derrape deja de pasar.
- Una parte obliga a cambiar una decisión **cerrada** de `05`.
- Un test de otro carril falla.
