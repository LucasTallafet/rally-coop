# Tarea `limpieza-2` (lote 9, carril juego): origen en el registro de notas, comentarios viejos y un test del bot

Reglas comunes: `docs/prompts/fase-2/comun.md` (§13 dentro del lote). Contratos: `mensajes/lote-9.md` §2. Autonomía: `mensajes/lote-8.md` §5.

1. **Columna de origen en el registro de notas** (hallazgo de `bot-copiloto`): cada orden dice si viene de una persona (`copiloto`) o del bot (`bot`). Hoy el bot escribe otro archivo, `…-notas-bot.csv`. Con la columna:
   - un solo archivo por pasada, salvo que el plan justifique mantener los dos;
   - `format=3`;
   - el lector acepta también el 2.
2. **Comentarios que nombran las teclas 7, 8 y 9 del conductor,** que ya no existen: `src/game/actions.h:201` y `tests/game/test_tablet_toggle.cpp`. Se reescriben con la orden de la tablet del copiloto (T y Norte).
3. **Un test que fije `kBotOrderGapSteps == 96`** (hueco señalado por el verificador de `bot-copiloto`). El test comprueba lo que significa: una orden cada 0,4 s como mucho, no la cifra copiada.

## Criterios

- Release y Debug en verde.
- El registro de una pasada con el bot y con una persona tiene las dos clases de origen.

## Paradas

- Un test de otro carril falla.
