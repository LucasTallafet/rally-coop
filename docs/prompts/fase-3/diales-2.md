# Tarea `diales-2` (lote 8, carril plataforma): solo el contador, dial de peligros e iconos en el panel

Reglas comunes: `docs/prompts/fase-2/comun.md`; su §13 vale dentro del lote. Contratos: `mensajes/lote-8.md` §2. Autonomía: `mensajes/lote-8.md` §5. Criterio de gusto: `docs/agentes/criterio-de-lucas.md` (colores, tamaños e iconos los decides tú con él).

Sale con `notas-2` fusionada y después de `controles`, porque es el mismo carril y la misma tabla de teclas. Usa el modelo de nota que deja `notas-2`.

## Por qué

Prueba del lote 7 y su cierre (`05`, 2026-11-17):
- **Distancia:** solo el contador, y bajar a 0 canta «y».
- **Peligros:** van en su propio dial de 8: cresta, salto, cuidado, no cortes, baches, piedras, se estrecha y contraperalte. Cada uno con su icono plano en el panel del salpicadero, porque las notas solo van en el panel (`CLAUDE.md`).
- **Secundario:** se queda con los modificadores (se cierra, se abre y larga).

## Qué hacer

1. **Distancia, solo el contador** (`docs/01` §5.3, editado en el cierre del lote 7).
   - Se quitan la rueda de distancias, su dibujo y el cambio de forma (F, Back y Share; con ratón, el clic en «dist.: …»).
   - El contador baja hasta 0, que se ve y se canta como «y».
   - Soltar sin tocar [−] ni [+] sigue cantando 50 m.
   - Las teclas que quedan libres se quitan de la tabla y de `teclas.md`.
2. **El secundario**, sin «y» ni «no cortes».
3. **Dial de peligros**, como los demás diales: se abre manteniendo, se elige y se canta al soltar; el centro cancela.
   - Botones de partida:
     - mando: **Sur** mantenido y el stick izquierdo (Sur está libre en el copiloto tras `controles`);
     - teclado: **P** mantenida y 1–8;
     - ratón: el botón izquierdo sobre una rueda de peligros en la tablet, con el puntero fuera.
   - Si alguno choca, eliges otro y lo dices.
   - El peligro va a la nota del cambio de dirección al que cae, o solo si no hay ninguna, como hoy (pregunta 11 del lote 7).
4. **Iconos de los 8 peligros en el panel** (`docs/01` §5.4).
   - Planos y dibujados con geometría; nada de emojis ni fuentes de color, por el estilo low-poly.
   - Se leen a 1280×720 en el hueco izquierdo junto a la nota, y en un hueco propio si el peligro va solo.
   - Accesibilidad: el color nunca va solo; cada peligro tiene su forma.
   - Los mismos iconos van en la tablet, en la rueda de peligros.
5. **Lo que `notas-2` dejó como compatibilidad** para que compilara la plataforma: se quita.

## Criterios (tests en `tests/platform/`, sin ventana; Release y Debug)

1. Contador: de 50 baja a 0 y canta «y»; de 0 sube a 10. Soltar sin tocar canta 50.
2. Dial de peligros con mando, ratón y teclado: cada una de las 8 posiciones canta su peligro; el centro cancela; con otro dial abierto no se abre.
3. `count_key_conflicts` da 0, y `teclas.md` coincide con la tabla.
4. Panel: cada peligro tiene un icono distinto en forma, no solo en color (test sobre la geometría: ningún par igual).
5. Capturas de `golden/`: solo cambian las que el plan diga.

## Paradas

- El modelo de `notas-2` no da lo que hace falta.
- Un test de otro carril falla.

Lo demás, decisiones tuyas con su línea en el informe. Para la prueba de Lucas, deja dicha en el informe una pregunta: «¿se entienden el dial de peligros y sus iconos en el panel?».
