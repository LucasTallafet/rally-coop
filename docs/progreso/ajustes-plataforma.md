| 2026-12-02 | Lote 9, `ajustes-plataforma` (plataforma): sacudida de cámara a la mitad (intensidad 0,5; topes 1 cm y 0,4°; a 8 Hz, 1,49 mm por 1 m/s² rms, antes ≈ 3,0); los botones del mando con el nombre de su familia en la ayuda (Xbox, PlayStation, Switch Pro; Back y Start también por modelo) y los tres nombres en `docs/teclas.md`; destello de 150 ms en la posición confirmada de los diales de la tablet y en la fila «última: …» al entrar una nota; aviso en el salpicadero: la «N» parpadea a 4 Hz con la caja en N, más de 5 km/h y el gas pisado; «Bajar marcha» dice 14 km/h. Tests: 1020/1020 en Release (los de esta tarea están en `keys`, `body_shake`, `cockpit`, `copilot_dials` y `screen_layout`). Huella `0x66c9e3a86632750e`, reservas de Jolt 1990, telemetría `0xfe3c612ddcaa6805`, `kSimVersion` 8, `.rrec` 8 y protocolo 5: sin cambios. Captura de `golden/`: solo `interior_ayuda.png`. Sin validar a ojo. |  |

## Hallazgos

| Hallazgo | Detalle |
| --- | --- |
| Los nombres de Back y Start dependen del modelo | `xbox360`: Back/Start; `xboxone`: View/Menu; `ps3`: Select/Start; `ps4`: Share/Options; `ps5`: Create/Options. La ayuda usa el nombre por modelo; el documento, «View (Back en el 360)», «Share/Create (Select en el PS3)», «Menu (Start en el 360)» y «Options (Start en el PS3)». |
| El copiloto no puede avisar de la «N» | `net::SampledState` no lleva el acelerador y el protocolo (5) está congelado en el lote: en su ventana la marcha va fija. |
| `docs/01:218` sigue diciendo 6 km/h | Lo dice `marcha-atras-2` §6 (texto del consultor o integrador): la caja engrana R por debajo de 14 km/h. |
| La sacudida se juzga conduciendo | No se ha cortado una banda: no hay forma de medir cuál marea. Con la intensidad 0,5 el rms vertical de la sacudida a 80 km/h en asfalto es de 0,158 mm (ya con la banda media un 25 % más baja de `sim-menores`; las dos bajadas se suman). |

## Ediciones propuestas (las aplica el integrador)

- `docs/02-arquitectura.md`, donde describe la sacudida del ojo (`camara-sacudida`): «Desde el lote 9, intensidad 0,5 (la mitad de la del lote 8) y topes de ±1 cm y ±0,4°.»
- `docs/02-arquitectura.md`, donde describe la ayuda (H) y las teclas: «La ayuda enseña el nombre de cada botón del mando según la familia del mando activo de cada papel (`platform/keys`: `PadFamily`, `pad_family_from_type`; Xbox si no hay mando); el ancho de su columna cabe en las tres.»
- `docs/02-arquitectura.md`, donde describe los diales de la tablet: «Al confirmar una orden, la posición elegida da un destello de 150 ms (`CopilotDials`, `DialsView::flash*`) y la fila «última: …» se marca 150 ms cuando entra una nota en la cola del host (`ArrivalFlash`).»
- `docs/07-entorno-y-portabilidad.md` §8 (teclas): sin cambios en las teclas; los nombres de los botones del mando están en `docs/teclas.md`.
- `docs/08-bitacora-de-desarrollo.md`: «Lote 9, `ajustes-plataforma`: la sacudida se bajó a la mitad por la prueba del lote 8 (`05`, 2026-11-27); no se cortó ninguna banda porque el carril no puede medir qué marea. La «N» parpadeante avisa de que bajar en 1.ª rodando deja la caja en N (diagnóstico del manejo); la regla se cambia en la 2.10.»
- `docs/01-diseno-de-juego.md:218` y `docs/05-decisiones.md:73`: «6 km/h» → «14 km/h» (los textos exactos están en el informe de `marcha-atras-2` §6; no son de este carril).

## Pide de lo compartido

- Nada. Para la prueba del lote 9 (integrador): sacudida, con el `rally.exe` de `master` (intensidad 1,0) al lado; en el mismo ejecutable no hay interruptor (`05:190` lo deja para un ajuste del jugador en la fase 5). Nombres de los botones: abrir la ayuda (H) con un mando Xbox, uno PlayStation y uno Switch Pro (o ninguno: Xbox). Destello: en la tablet, confirmar una nota, un modificador, un peligro y una distancia con el mando, el teclado y el ratón. «N»: en el tramo, bajar de 1.ª rodando a más de 5 km/h y pisar el gas.
- Origen del registro (`origen-registro`, en serie después de esta tarea): toca `notes_host.cpp`, `demo_world_keys.cpp` y `docs/teclas.md`; esta rama ya ha regenerado la tabla.
