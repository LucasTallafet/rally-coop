# Tarea `diagnostico-manejo` (lote 9, carril sim): medir el subviraje a baja velocidad y la caída del motor

Reglas comunes: `docs/prompts/fase-2/comun.md` (§13 dentro del lote). Contratos: `mensajes/lote-9.md` §2. Autonomía: `mensajes/lote-8.md` §5.

**Solo se mide y se informa: no se cambia nada del coche.** Los cambios van en la fase 2.10, con este informe, y los valora Lucas jugando (`CLAUDE.md`).

## Por qué

Lucas, en la prueba del lote 8 (sierra), sobre el manejo:
- **M1:** «según el tipo de suelo, hay veces que el coche casi se hace un recto en segunda marcha, bajo de velocidad»; «se siente bastante ligero»; «me cuesta bastante coger las horquillas por cómo se maneja el coche».
- **M2:** «se ahoga cuando cambio de marchas a bajas velocidades, no se siente creíble».

## Qué hacer

1. **Repite con `rally_replay ... --telemetry` las pasadas de Lucas** en `sierra` del 2026-11-27. Están en la carpeta del exe de la copia principal (`D:\Proyectos\RallyCoop\Rally\build\windows-release\src\Release\grabaciones\`): `20261127-130437.rrec`, `-130840`, `-131740` y `-132911`.
   - Son de la versión 7 de la simulación: repítelas con el `rally_replay` de `integracion` **antes** de que entre `marcha-atras-2`, o con la opción de comparar otra versión si ya ha entrado.
   - Los CSV, en `mensajes/` de tu copia.
2. **M1, subviraje:** en cada horquilla y en cada curva lenta (por debajo de 50 km/h) de las cuatro pasadas, mide:
   - el ángulo de deriva delante y detrás y el ángulo de giro;
   - la carga y el deslizamiento de cada rueda;
   - la superficie;
   - el freno de mano, el gas y el freno.
   
   Di dónde se va el agarre delantero:
   - saturación del neumático delantero;
   - poca transferencia de carga al eje delantero;
   - diferencial central o trasero;
   - o la ayuda de dirección.
   
   Compáralo con lo que daría un coche de rally de tracción total en grava. De referencia: rota con la transferencia de carga al frenar y con el freno de mano; el subviraje a baja velocidad es normal si se entra con gas.
3. **«Ligero»:** la carga por eje al frenar y al acelerar, el cabeceo y el alabeo, frente a un 205 de 1180 kg. Di qué haría que el coche «pese» más: masas, inercias, transferencia o la sensación de la cámara.
4. **M2, caída del motor:** en cada cambio por debajo de 60 km/h, mide rpm, presión del turbo, par del motor, embrague y gas, desde 0,5 s antes hasta 2 s después del cambio.
   - Di qué parte es el turbo que tarda en soplar, que en un Grupo B es real y forma parte de su carácter, y qué parte es el embrague, el corte de gas del cambio o la caja.
5. **Informe:** `mensajes/diagnostico-manejo-informe.md` con tablas y figuras (`tools/telemetry/plot.py`).
   - Para cada hallazgo, la causa más probable, cómo comprobarla y 1–3 cambios posibles para la 2.10, con su riesgo para la reproducibilidad y para el resto del manejo.
   - Ninguna cifra inventada: lo que no se pueda medir con lo que hay, dilo.

## Contratos

- Sin cambios en `src/sim` ni en la huella.
- Una herramienta de medida nueva, si hace falta, va en `tools/telemetry/` (carril herramientas: dilo en el plan y el director decide si va como tarea aparte) o en un test que no fije cifras del coche.

## Paradas

- Las grabaciones no se pueden repetir.
- Un test de otro carril falla.
