| 2026-11-27 | Lote 9, `dos-ventanas` (plataforma): conductor y copiloto en un PC, cada ventana lee su mando sin foco. Aviso `SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS` en marcha (`Gamepads::set_shared`). Un mando por papel con un orden sin estado por `SDL_GetGamepadPathForID` (`platform/pad_roles`, pura, en `rally_loop`): conductor = posición 1, copiloto = posición 2, el tercero sin uso; con un solo mando, el conductor. `--mando <n>` elige por posición (`parse_pad_arg`). El filtro va antes de `PadTracker`, así que vibración, nombre y tipo salen del mando del papel. Puertas del foco separadas (`pad_counts`): con dos papeles el mando del papel actúa siempre; teclado y ratón, con el foco. Línea «mando N» en F3 del conductor y del copiloto y mensaje al cambiar. Tests: ver informe. Huella, reservas, hashes y `kSimVersion` sin cambios; capturas de `golden/` sin cambios. Sin validar a ojo (con dos mandos reales, pasos en el informe). | |

## Hallazgos

| Hallazgo | Detalle |
| --- | --- |
| Con la red entre casas (lote 10), `copilot_connected()` ya no basta para saber si hay dos papeles | El host necesitará saber si el copiloto es local. Hoy el host solo escucha en 127.0.0.1. |
| Las rutas XInput van delante de las HID | `'X'` < `'\\'`: con un Xbox y un PlayStation conduce el Xbox, llegue antes o después; y un mando que llega con una ruta menor quita la posición 1 al conductor en mitad de la pasada. `--mando` lo arregla a mano. |
| Fallos de `fallos-prueba` (F2) | Si `copilot_connected()` no cae al cerrar el copiloto, el conductor sigue en dos papeles hasta el corte de ENet. |

## Ediciones propuestas (las aplica el integrador)

- `docs/02-arquitectura.md` línea 60, donde dice «Mando activo = el último que ha movido un eje o pulsado un botón; si se desconecta, sus ejes pasan a 0 en ese fotograma.», añadir detrás: «Con el conductor y el copiloto en el mismo PC (lote 9) hay dos papeles: el conductor usa el primer mando en el orden por ruta de SDL (`SDL_GetGamepadPathForID`, y por id sin ruta) y el copiloto el segundo; con un solo mando, lo usa el conductor. `--mando <n>` elige la posición. Cada proceso lee su mando aunque su ventana no tenga el foco (`SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS`, que solo se enciende con dos papeles); el teclado y el ratón siguen siendo de la ventana con el foco. Sin copiloto conectado, todo como antes (último usado).»
- `docs/02-arquitectura.md` línea 430, donde dice «Solo con la ventana con el foco.» (cámara del asiento), sustituir por: «Con el foco, y el stick derecho también sin él cuando el conductor está en el mismo PC (dos papeles).»
- `docs/07-entorno-y-portabilidad.md` línea 212, en «el stick derecho del mando mira siempre, solo con la ventana con el foco (lote 4)», sustituir la parte final por «solo con la ventana con el foco, o siempre con dos papeles (lote 9)».
- `docs/07-entorno-y-portabilidad.md` línea 234 (tabla de opciones): nueva fila `| --mando <n> | Elige el mando de esta ventana por su posición (desde 1) en el orden de las rutas de SDL, la que enseña el overlay (F3 y un mensaje al cambiar). Vale con o sin --copiloto. Para intercambiar los mandos hace falta la opción en las dos ventanas (los procesos no se hablan). Con dos ventanas en un PC, sin la opción: el conductor el 1 y el copiloto el 2. Prueba con Steam cerrado (Steam Input reasigna los mandos). |`. En la fila de `--copiloto`, «solo con el foco» del stick derecho pasa a «con el foco, o siempre con el conductor en el mismo PC».

## Pide de lo compartido

- Nada de código. Nota para el consultor: la fila «Entrada» de `docs/05-decisiones.md` (provisional, «mando activo = último usado») necesita la excepción de los dos papeles; no la propongo (`comun.md` §13).
