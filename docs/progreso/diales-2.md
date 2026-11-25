Fragmento de `diales-2` (lote 8, carril plataforma). Lo pasa el integrador a `progreso.md`.

## Fila del registro

| 2026-11-24 | 3 · lote 8 `diales-2` | | Distancia solo con el contador (0 se ve y se canta «y»; soltar sin tocar canta 50); se quitan la rueda de distancias, `DistanceForm`, F · Back y el botón derecho del ratón. El secundario queda en 3 (se cierra, se abre, larga; S y 1–3). Dial de peligros nuevo con los 8 (cresta, salto, cuidado, no cortes, baches, piedras, se estrecha, contraperalte): P y 1–8, Sur con el mando (leído de la tabla), clic izquierdo sobre su rueda con el ratón. Iconos de las 11 marcas en una sola geometría pura (`platform/note_icons`, triángulos antihorarios) que usan el panel del salpicadero y la rueda de peligros de la columna derecha; la fila de iconos sube de 15 a 26 mm. El tono de anulado ya no suena por cada orden con la cola llena. Sin cambios de simulación, huella, reservas, telemetría, `kSimVersion`, formato ni protocolo. Capturas de `golden/`: iguales byte a byte. | | |

## Hallazgos

| Fecha | Dónde | Hallazgo | Consecuencia |
| --- | --- | --- | --- |
| 2026-11-24 | `diales-2`, iconos | Los triángulos de `mark_icon` no tenían un sentido uniforme (`Tightens` y `Opens` eran opuestos): en 3D no importa (el interior no descarta caras) pero `DrawTriangle` de raylib sí lo pide | Todos antihorarios al construirlos (test); `dials_draw` ordena según el área en píxeles |
| 2026-11-24 | `diales-2`, panel | La fila de iconos medía unos 9 px a 1280×720 con el asiento peor; ocho siluetas a 9 px era poco | `kPanelStripHeight` 15 → 26 mm y `kPanelIconCell` 12,5 → 22 mm: 14 px (3 marcas) y 16 px (1) con el asiento peor, 20 px nominal. El número baja de unos 44 a 33 px con el asiento peor (mínimo 28) |
| 2026-11-24 | `diales-2`, tono de anulado | Con la cola llena cada orden sumaba un tono (hallazgo de `notas-2`) | Suena solo si alguna borrada estaba a la vista o tenía `s >= car_s` (tests) |
| 2026-11-24 | `diales-2`, `notes.h` | El bloque `// compat lote 8` ya no lo usa nada de `src/platform` ni `tests/platform` (grep a 0) | Lo borra el arreglo `notas-2-compat` (juego) |

## Decisiones provisionales del carril

- **Prioridad si coinciden dos diales en un fotograma:** distancia > peligros > secundario > principal. Alternativa descartada: peligros por encima de la distancia.
- **Peligro grande de una nota sin curva:** prioridad fija cuidado, salto, cresta, contraperalte, se estrecha, baches, piedras, no cortes. Alternativa descartada: el orden de los bits.
- **Orden de la rueda de peligros** (horario desde arriba): cresta, salto, cuidado, no cortes, baches, piedras, se estrecha, contraperalte. El secundario: se cierra arriba, se abre a 120°, larga a 240°.
- **Dónde va el peligro:** igual que hoy (a la última nota si el cursor no se movió a mano; si no, solo en el cursor). Poner el peligro en otra nota pediría una orden nueva en `src/game`.
- **Botones:** P, Sur y clic izquierdo; ninguno chocó (`count_key_conflicts` = 0). Las flechas pasan tal cual con P mantenida, como con S y D.
- **La tinta de una nota tachada** (la «!» del cuidado) no se atenúa, solo el cuerpo: así la tachada sigue legible. Alternativa: atenuar las dos.
- **Tamaños** (gusto): fila de iconos 26 mm de alto y 22 mm de celda; en la rueda, el icono mide un 40 % del radio (un 50 % el elegido).
- **Etiquetas de la columna derecha:** «marcas», «peligros» y «distancia».
- **`EraseEvent::ClearPending` pasa a `ClearAll`** (nombre de plataforma).

## Utilidades nuevas (qué se buscó y por qué no servía lo que había)

- `mark_icon_tris` / `icon_signed_area` (`platform/note_icons`): `mark_icon` era una función anónima de `panel_geometry.cpp`, metía los triángulos en el plano 3D y no tenía los 4 peligros nuevos; no había ninguna ayuda de área en `src/platform`. Ahora es una geometría pura 2D compartida.
- `distance_label` (`copilot_dials`): se monta sobre `game::distance_text` (no hay segunda regla de la «y») y añade « m».
- `kSecondaryWheel` (rueda de 3 sectores): `WheelSpec` ya servía; solo hacía falta la constante.
- `panel_row_icon_size`: el tamaño del icono de la fila estaba dentro de `draw_slot`; el test lo necesita.

## Ediciones propuestas

**`docs/02-arquitectura.md` (línea 391):** «vaciar las pendientes» pasa a «vaciar todas». La forma de la distancia sigue en la red hasta `notas-2-compat`. Añadir: «Iconos de las marcas: `platform/note_icons` da, para cada `NoteMark`, los triángulos 2D antihorarios en la caja unidad; el panel del salpicadero y la rueda de peligros del copiloto los comparten.»

**`docs/07` §8:** copiloto: «P (Sur en el mando) mantenida abre el dial de peligros (1–8, stick, o clic izquierdo sobre su rueda); S, el secundario con 1–3 (se cierra, se abre, larga); D, el contador (0 = «y»). F y Back quedan libres en el copiloto; no hay rueda de distancias.»

**`docs/08`:** `diales-2`: la fila de iconos del panel medía 9 px a 1280×720 con el asiento peor y se subió a 14 px; el número bajó de 44 a 33 px (mínimo 28). Si Lucas pide más tamaño, el siguiente paso es subir `kPanelHeightScale`.

## Pide de lo compartido

- La línea `- Arreglo notas-2-compat: carril-juego` en `mensajes/lote-8.md` (ya pedida por `notas-2`): tras este lote la plataforma no usa nada del bloque `// compat lote 8`.
- `docs/teclas.md` actualizado en esta rama.
