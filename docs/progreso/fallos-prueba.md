| 2026-12-01 | Lote 9, `fallos-prueba` (plataforma): los dos fallos de la prueba del lote 8. F1 (ajustes «solo parado» en el modo tramo): no reproducido; el guardián y su regla pasan a funciones puras de `rally_loop` (`make_key_gate(SimWorld, pausa)` y `key_press_outcome`, usadas por `DriveDemo::handle_keys` y `any_chord`) y un test con el mundo del tramo a 30 km/h comprueba que las 10 teclas con marca (1, 2, 3, F2, F5, F6, F8, K, U, Retroceso) salen bloqueadas. F2 (el bot vuelve al cerrar el copiloto): el test de conexión y desconexión ya existía; se amplía (la primera orden tras volver es el inicio de una nota del propio bot; apagado a mano no vuelve). Sin cambios de código de comportamiento. Huella, reservas, hashes, `kSimVersion`, formatos y protocolo sin cambios; capturas de `golden/` sin cambios. | |

## Hallazgos

| Hallazgo | Detalle |
| --- | --- |
| F1 no se reproduce por lógica | Con el mundo del tramo a 30 km/h (y tras 240 pasos sin acelerador) el guardián se cierra y las 10 teclas con marca válidas en el tramo se bloquean. Nadie fuera de `keys_raylib.cpp` lee teclas. Quedan sin cubrir el orden de llamadas de `main.cpp` y la lectura de raylib. Causa probable de lo que vio Lucas: coche parado (menos de 2 km/h) o en pausa en ese momento, o un ejecutable anterior. |
| M no vale en el modo tramo | Sus contextos son zona y a ciegas. La lista del prompt de F1 la incluía y no llevaba la U (irregularidad, que sí vale y lleva la marca). |
| F2: la premisa es dudosa | Lucas contestó «sí» a «¿se comporta así?» («si cierro el copiloto puedo darle a la F y funciona»). Si el bot estaba apagado al llegar el copiloto, F lo enciende: es lo diseñado. |
| `mensajes/lote-8/prueba.md` §1.1 | Mandaba pulsar K tras `--tramo`; con `--tramo` ya se arranca en el tramo y K lleva al recinto. La prueba del lote 9 debe decir «arranca con `--tramo`, no pulses K». |

## Ediciones propuestas (las aplica el integrador)

- `docs/02-arquitectura.md`, donde describe el guardián de los ajustes «solo parado» (lote 8, `controles`): añadir «La velocidad la da `make_key_gate(SimWorld, pausa)` y la regla `key_press_outcome`, ambas en `rally_loop` (lote 9) con test sobre el mundo del tramo.»
- Sin cambios en `docs/07` ni `docs/08`.

## Pide de lo compartido

- Nada. Para la prueba del lote 9 (integrador): paso de F2: bot encendido (`F`) y copiloto abierto; cerrar el copiloto con la X sin pulsar F; en menos de 6 s el mensaje pasa de «notas: bot en espera, hay un copiloto conectado» a «notas: bot activo (F lo apaga)» y se canta la nota siguiente. Paso de F1: arrancar con `--tramo` (sin pulsar K), ir a más de 2 km/h y pulsar 1, 2, 3, F2, F5, F6, F8, K, U y Retroceso: ninguna actúa y sale «Para cambiarlo, para el coche o pausa (P)».
