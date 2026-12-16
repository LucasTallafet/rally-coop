# Fragmento `perfiles-prueba` (lote 10, carril plataforma)

## Registro

| Tarea | Fecha | Horas | Resultado |
|---|---|---|---|
| lote-10 `perfiles-prueba`: `rally.exe --perfiles <carpeta>` (perfiles de prueba como páginas, teclas 8 / 9, aviso grande y indicador fijo, `grabaciones/perfiles.csv`), `--car` resuelto como `--tramo` y rutas siempre absolutas, argumentos y carpeta del exe en UTF-8 | 2026-12-14 | | Lista (ver informe) |

## Hallazgos

| Fecha | Hallazgo | Estado |
|---|---|---|
| 2026-12-14 | `GetApplicationDirectory` de raylib y el `argv` de `main` llegan en la página de códigos ANSI, no en UTF-8 (`rcore.c`, `WideCharToMultiByte(0, …)`): con una tilde en la ruta, `utf8_path` las leía mal. Ahora la búsqueda de datos y los argumentos de ruta salen de `GetModuleFileNameW` y `GetCommandLineW` (`platform/utf8_args`). Las escrituras (grabaciones, `ajustes.txt`, notas) siguen con `GetApplicationDirectory`: con una tilde en la carpeta del exe pueden fallar o ir a otra carpeta. | Informado; sin arreglar |
| 2026-12-14 | `resolve_data_path` devolvía el argumento tal cual si existía respecto a la carpeta actual: `--tramo data/stages/x.stage` lanzado desde la raíz dejaba `ctx.stage.path` relativo y K (o F5) dependía de la carpeta actual. Ahora devuelve la ruta absoluta (también para `--tramo`). | Arreglado |
| 2026-12-14 | `find_upwards` mira dos veces la carpeta del exe (la barra final de `GetApplicationDirectory` hace que `parent_path` la devuelva igual): ocho vueltas son siete carpetas. No se ha cambiado (desde una copia de trabajo, la copia principal queda a una vuelta de alcance). | Informado |
| 2026-12-14 | Una clave de perfil nunca se resuelve desde la carpeta del perfil: con la carpeta actual en la del propio perfil, un `data/cars/x.car` que haya allí gana al del repositorio (regla 1 de `resolve_data_path`, probado). | Documentado |

## Ediciones propuestas

- `docs/07-entorno-y-portabilidad.md` §8, fila nueva de opciones: «`--perfiles <carpeta>` | Perfiles de prueba: cada `.txt` de la carpeta (por orden de nombre) es una configuración completa (coche, mundo, tramo, ayudas, suspensión, caja, sensibilidad…) escrita por el consultor. Al arrancar se aplica el primero; **8** pasa al anterior y **9** al siguiente, en bucle, solo con el coche parado (< 2 km/h) o en pausa. Aplicar un perfil deja el juego como si se hubieran pulsado sus teclas, con una sola reconstrucción y una sola grabación. Unos segundos en grande «Perfil k/N: nombre» y qué mirar, y después un indicador fijo (con «\*» si se ha cambiado algo a mano). Cada grabación queda apuntada en `grabaciones/perfiles.csv` (junto a las grabaciones: fecha, archivo `.rrec`, perfil, nombre, modificado). Lo que fija un perfil no se guarda en `ajustes.txt`. La carpeta, `--car` y las claves `coche` y `tramo` se resuelven como `--tramo` (tal cual si existe; si no, hacia arriba desde la carpeta del exe). Sin efecto en el modo a ciegas ni con `--bench-*`.»
- `docs/07` §8, teclas que piden coche parado: añadir **8 / 9**.
- `docs/07` §8, `--car`: «se resuelve como `--tramo`; el mensaje de error dice la ruta buscada, la carpeta actual y la carpeta del exe».
- `docs/07`, formato de un perfil (por si se quiere describir): `clave = valor`, `#` comentario; claves `nombre` (obligatoria), `mirar`, `coche`, `mundo` (`zona`/`tramo`/`recinto`), `tramo`, `irregularidad`, `carretera`, `salida`, `abs`, `control_traccion`, `suspension`, `caja`, `ayuda_direccion`, `sensibilidad` (múltiplos de 10, 50 a 150), `bot_copiloto`. Una clave que falta deja ese valor como esté; `tramo`, `irregularidad` y `bot_copiloto` exigen `mundo = tramo`; `carretera` y `salida`, `mundo = zona`.
- `docs/08` (bitácora): «Los perfiles de prueba comparan configuraciones sin teclear: el estado de cada perfil se compara con la foto tomada al aplicarlo (también G, O y F8), no con las pulsaciones; el «\*» no sale si se pulsa 2 tres veces.»

## Pide de lo compartido

Nada. (Nada en `src/sim`, `src/gen`, `src/net`, `src/game` ni `src/io`.)
