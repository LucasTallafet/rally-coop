# `medir-tiempos`: a dónde se va el tiempo cada semana

Carril: **herramientas** (Codex). 3–5 h. Riesgo bajo. Lee `docs/09-agentes.md` §3 y `docs/prompts/fase-2/comun.md`.

## 1. Para qué

Lucas ha aprobado la cola de tareas con una condición: medir si sirve antes de pensar en otro plan de uso. Hace falta una tabla por semana, no un sistema de métricas.

## 2. Qué hace

`python tools/metrics/week.py [AAAA-MM-DD]` (sin fecha, la semana actual) lee en la copia principal:
- las tablas `| Tarea | Paso | Inicio | Fin | Causa de la espera |` de `mensajes/lote-*/estado.md`;
- los `comprobar-ctest.xml` que existan en las carpetas de compilación, solo para la duración de la última pasada.

Escribe `mensajes/metricas/semana-<AAAA>-<WW>.md`:
1. horas de trabajo y de espera, y espera por causa;
2. las cinco esperas más largas, con su tarea;
3. tareas terminadas y aparcadas;
4. filas que no ha podido leer, con su archivo y su línea.

## 3. Reglas

- Hora local, `AAAA-MM-DD HH:MM`. La semana ISO, de lunes a domingo. Un paso que cruza el domingo se reparte.
- Las siete causas de `09` §3. Una causa por fila; otra cosa va a «sin clasificar» y se lista.
- **Los tests no se cuentan dos veces:** si `estado.md` ya tiene el intervalo, el XML solo informa.
- Dos tareas a la vez son dos esperas: se da la suma y, aparte, el tiempo de reloj con alguna espera.
- Lo que falta queda en blanco y se cuenta como «sin dato». Nunca se estima.
- Python estándar, sin red y sin escribir fuera de `mensajes/metricas/`.

`mensajes/codex/metricas/medir.py` analiza el histórico: míralo por si sirve alguna función, pero no lo amplíes.

## 4. Criterios

Tests en `tests/tools/` con textos pequeños escritos en el propio test: semana normal, paso que cruza el domingo, solape, fila mal escrita, causa desconocida, fin vacío y carpeta sin XML. Los totales se comprueban contra cuentas hechas a mano en el test.

**Paradas:** ninguna.
