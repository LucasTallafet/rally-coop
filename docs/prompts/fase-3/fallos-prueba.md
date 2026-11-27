# Tarea `fallos-prueba` (lote 9, carril plataforma): dos fallos de la prueba del lote 8

Reglas comunes: `docs/prompts/fase-2/comun.md` (§13 dentro del lote). Contratos: `mensajes/lote-9.md` §2. Autonomía: `mensajes/lote-8.md` §5.

## 1. Los ajustes «solo parado» no se bloquean en el juego

Lucas, en la prueba del lote 8 (§1.1): «no aparece el mensaje, puedo cambiar los ajustes en el juego». Lo hizo en `sierra`, en el modo tramo. Los tests de `controles` pasan. Las teclas 1, 2 y 3 reconstruyen el mundo y empiezan otra grabación, y están encima de Q, W y E (`05`, 2026-11-16).

1. **Primero, reprodúcelo** con un test del modo tramo con el coche en marcha (de partida, a 30 km/h en `lazadas`): 1, 2, 3, F2, F5, F6, F8, K, M y Retroceso no deben hacer nada y deben dar el mensaje.
2. **Después, arréglalo** en el único guardián común. Busca el camino del modo tramo, o la velocidad que el guardián no ve. Si un ajuste del modo tramo pasa por otra función, que pase también por el guardián.
3. El informe dice la causa en una línea.

## 2. El bot no vuelve solo al cerrarse el copiloto

Lucas (§2.1): «si cierro el copiloto, puedo darle a la F y funciona». Según `conexiones`, el bot debería volver solo y empezar en la nota siguiente.

1. Test: bot activo, se conecta un copiloto (el bot calla), el copiloto se desconecta, y el bot vuelve a cantar en la nota siguiente sin pulsar F.
2. Si Lucas apagó el bot a mano con F, no vuelve solo: solo vuelve si estaba activo cuando llegó el copiloto.

## Criterios

Los dos tests de arriba, en verde en Release y Debug; `count_key_conflicts` da 0.

## Paradas

- Un test de otro carril falla.
