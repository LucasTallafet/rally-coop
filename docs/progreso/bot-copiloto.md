Fragmento de `bot-copiloto` (lote 8, carril juego). Lo pasa el integrador a `progreso.md`.

## Fila del registro

| Fecha | Fase | Horas | Qué se hizo | Siguiente paso |
| --- | --- | --- | --- | --- |
| 2026-11-18 | 3 · lote 8 `bot-copiloto` | | `game::CopilotBot` (`src/game/copilot_bot.{h,cpp}`): copiloto bot de desarrollo, puro (sin red ni plataforma, sin reloj, sin reservas por llamada). Plan de notas al construir (tramo, cambios de dirección y perfil de `velocidad-referencia`) y `update(step, car_s, speed, out)` con una orden como mucho por llamada, una cada 96 pasos (0,4 s). Canta grado (`reference_grade` sobre el límite local), lado, «se cierra/abre» (cociente de giros de las dos mitades ≥ 1,7), «cresta» (por visibilidad, desde todas las distancias de 60 a 100 m, ojo 1,05 m, punto 0,5 m; o por límite del perfil), «salto» (zonas de `jumps()`, como peligro solo si no cae en una curva) y la distancia (de 10 en 10, «y» bajo 20 m). Sale a 5 s del ancla y nunca a menos de 60 m. Sin cambios en registro, sim, protocolo, `kSimVersion`, huella ni telemetría. | `conexiones`: `--bot-copiloto`, llamando a `update()` cada fotograma desde `NotesSession::pump` (solo si no hay copiloto conectado). |

## Hallazgos

| Fecha | Dónde | Hallazgo | Consecuencia |
| --- | --- | --- | --- |
| 2026-11-18 | Lote 8, `bot-copiloto`, registro | El registro de notas es `format=2` sin columna de origen, y con el bot activo no canta ninguna persona: ese registro es entero del bot | Si `conexiones` quiere marcarlo, que sea en el nombre del archivo (plataforma). Una columna de origen sería el formato 3: para el lote 9 si hace falta |
| 2026-11-18 | Lote 8, `bot-copiloto`, `sierra` | La cresta de 690 está en una recta; el autor escribió «se canta 6 sobre cresta». El bot no canta un 6 sin cambio de dirección: sale «4 derecha cresta» en la curva de 738, con margen de 0,155 m | Pregunta 4 de la prueba: comparar con lo que canta una persona |
| 2026-11-18 | Lote 8, `bot-copiloto`, `lazadas` | El cambio 6 (cresta PIV 900) se ve desde 60 m por 0,056 m: no sale cresta (con «desde alguna distancia» saldría) | Caso frágil: si Lucas la quiere cantada, se cambia el criterio de visibilidad |
| 2026-11-18 | Lote 8, `bot-copiloto`, límite de un ulp | `s_end − s_start` son sumas de longitudes: en `sierra` hay rectas de 20 m (límite de «y») y de 35, 45, 55 y 95 m (mitad del redondeo) que con un ulp cambiarían de nota | La distancia del bot lleva tolerancia de 1e-6 (`bot_distance_metres`) |

## Ediciones propuestas

**`docs/02-arquitectura.md`, §10 (copiloto bot de desarrollo, después de la frase de la fase 3).** Añadir:

> El bot (`game/copilot_bot`, lote 8) es un objeto puro: construye el plan de notas al cargar (grado de la velocidad límite local de cada curva, lado, «se cierra/abre» por el cociente de giros de las dos mitades, «cresta» por visibilidad o por el límite del perfil, «salto» de `jumps()`, distancia de 10 en 10) y `update(step, s, v, out)` da como mucho una orden por llamada, una cada 0,4 s, a 5 s del ancla y nunca a menos de 60 m. El host aplica sus órdenes a la `NoteQueue` por el camino de las del copiloto; con un copiloto conectado, no lo llama. No canta piedras, baches, se estrecha, contraperalte, no cortes, cuidado ni «larga».

## Pide de lo compartido

- Nada. `conexiones` lo conecta (plataforma); no se ha tocado `src/platform`.
