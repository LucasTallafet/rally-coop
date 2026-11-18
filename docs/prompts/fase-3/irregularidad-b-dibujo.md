# Tarea `irregularidad-b-dibujo` (lote 8, carril plataforma): baches y roderas que se ven

Reglas comunes: `docs/prompts/fase-2/comun.md`; su §13 vale dentro del lote. Contratos: `mensajes/lote-8.md` §2. Autonomía: `mensajes/lote-8.md` §5. Criterio de gusto: `docs/agentes/criterio-de-lucas.md`.

Sale con `irregularidad-b` fusionada y la plataforma libre.

## Por qué

La pregunta 1 de la prueba del lote 7 dice «se siente **y se ve** lisa». En low-poly con colores planos no hay nada que rompa la superficie de la calzada. El microrrelieve de milímetros no se ve, y el carril `bordes-dibujo` midió que dibujado cambiaba como mucho un nivel de color. `docs/01` §7.3 (editado al cierre del lote 7): «lo que se ve coincide con lo que se pisa a la escala que el ojo distingue: la malla del tramo lleva el trazado, la irregularidad y los baches».

## Qué hacer

1. **Los baches sueltos y las roderas de `irregularidad-b`, dibujados**, con la misma función de la que sale lo que la rueda nota. Así lo que se ve es lo que se pisa.
   - Las formas: geometría cerca del ojo (de partida, hasta unos 60 m) donde los centímetros se distinguen, y color más lejos.
   - El color: el hoyo, más oscuro; el lomo y el caballón, más claros; las rodadas, de un tono algo distinto. Colores planos del estilo de siempre, sin texturas.
   - La tabla de lavar: solo si se distingue a la velocidad de paso; si no, nada, y el informe lo dice.
2. **Las bandas que se dibujan:** elige tú las que se ven y dilo en el plan, con capturas de antes y después en 3 sitios de `sierra` (o de `lazadas_irregular` si `sierra` no está).
3. **La tecla U** las quita, como al resto de la capa.
4. **Coste:** la CPU del dibujo con `--bench-stage` a 60 y a 120 km/h, frente a hoy. Si sube más de 1 ms de media o el p99 pasa de 12 ms, es una parada (`03`: GTX 1060, y el lote 6 midió 3,0 ms de media). Memoria del proceso con `sierra`, frente a los 466 MB de `tramo-largo`: se informa; si pasa de 1 GB, es una parada (`03`: ≤ 3 GB).

## Criterios (tests en `tests/platform/`, sin ventana; Release y Debug)

1. La altura dibujada de un bache, en su centro, es la de la función de la rueda ±1 mm.
2. Sin la capa (U), el dibujo es el de hoy bit a bit.
3. Las capturas de `golden/`: solo cambian las que el plan diga.
4. Coste, como arriba.

## Paradas

- El coste del apartado 4.
- La función de `irregularidad-b` no se puede llamar desde el dibujo sin enlazar Jolt.
- Un test de otro carril falla.

Lo demás, decisiones tuyas con su línea en el informe.
