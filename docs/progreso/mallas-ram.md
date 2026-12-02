# Fragmento `mallas-ram` (lote 9, carril plataforma)

## Registro

| Fecha | Qué | Horas |
| --- | --- | --- |
| 2026-12-02 | Lote 9, `mallas-ram` (plataforma): las mallas del tramo se suben a la gráfica sin guardar copia en RAM de sus vértices (el `Mesh` apunta a nuestros búferes solo durante `UploadMesh`); de las baldosas se quedan los índices, que `DrawMesh` necesita. Memoria privada máxima en `--bench-stage`: `sierra` 607 → 489 MB (media de 3 pasadas por exe; working set 466 → 349 MB); sintético de 30 km 2203 → 1720 MB (working set 1587 → 1105 MB; 1 pasada). Índices que quedan: 9,8 MB y 71,2 MB. Tests: 1024 → 1024 en Release; sin test nuevo (los tests no enlazan raylib). Huella `0x66c9e3a86632750e`, reservas de Jolt 1990, telemetría `0xfe3c612ddcaa6805`, `kSimVersion` 8, `.rrec` 8 y protocolo 5: sin cambios. `golden/`: las 6 iguales byte a byte, y 3 capturas de `sierra` iguales antes y después. Sin validar a ojo. |  |

## Hallazgos

| Hallazgo | Detalle |
| --- | --- |
| raylib no guarda copia propia de las mallas | La «copia de raylib» eran nuestros arrays de `MemAlloc` colgados del `Mesh`. No hubo que tocar raylib. |
| Los índices sí hacen falta en RAM | `DrawMesh` de raylib 6.0 dibuja con índices solo si `mesh.indices != NULL` (`rmodels.c:1655`). Quedan los de las baldosas y, fuera del tramo, los de la rejilla de la zona. |
| Se libera más de lo que suman los arrays | En `sierra`, los arrays que ya no se guardan son unos 91 MB y los privados bajan unos 118 MB: el resto, montón y el pico de trozos cercanos. |
| El sintético de 30 km cabe de sobra | 1,7 GB privados con la parte B, bajo los 3 GB de `03`. Pero `StageDraw::build` tarda unos 34 s con 18,5 M de triángulos y sube 527 MB a la gráfica: antes de la fase 4 hará falta el dibujo por ventana (`02` §«Gráficos: mallas»). |
| El tiempo de construcción de `sierra` es bimodal | 1,3 s o 3–5 s en los dos exes, sin relación con el cambio. El pico de fotograma (0,16–0,98 s) también varía igual en los dos. Sin diagnosticar. |

## Ediciones propuestas (las aplica el integrador)

- `docs/02-arquitectura.md`, al final del párrafo «**Dibujo del tramo (lote 5, `platform/stage_draw`; bordes en el lote 7).**»: «Desde el lote 9, las mallas subidas no guardan copia en RAM de sus vértices, colores ni coordenadas (`upload_without_cpu_copy`): quien necesite la geometría parte de `StageGround`. Solo quedan los índices de las mallas indexadas, porque `DrawMesh` de raylib mira ese puntero para dibujar con índices.»
- `docs/07-entorno-y-portabilidad.md`: sin cambios.
- `docs/08-bitacora-de-desarrollo.md`: «Lote 9, `mallas-ram`: soltar las copias de CPU de las mallas del tramo ahorra unos 120 MB en `sierra` y unos 480 MB en 30 km. Se sube desde nuestros búferes sin copiar en lugar de copiar y liberar. Los índices se quedan; se descartó un puntero de pega de 2 bytes porque depende de detalles internos de raylib. Las mallas de la zona de pruebas y del bosque no se tocan.»

## Pide de lo compartido

- Nada para este lote. Si hace falta repetir la medida de 30 km (fase 4), llevar a `tools/` (carril herramientas) un generador que escriba el sintético de `tests/sim/common/stage_driver.h` a un `.stage`: el de esta tarea era de usar y tirar y no está en git.
