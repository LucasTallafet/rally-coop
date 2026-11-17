Registro:

| 2026-11-17 | 3 | | Lote 8, `camara-sacudida`. Sacudida del ojo (`platform/body_shake`, en `rally_loop`): paso alto de 2.º orden a 4 Hz más paso bajo a 16 Hz, por paso de 1/240 s, sobre la aceleración vertical en bruto (recortada a ±4 g), con cabeceo y alabeo de la velocidad de la suspensión; límite suave ±1,5 cm y ±0,6°. Ganancia 3,2 mm por m/s² (≈3 mm rms a 8 Hz con 1 m/s² rms). Va con F9; a ciegas y con `--golden` se dibuja la cabeza sola (`eye_offset`, bit a bit), así que las 6 capturas no cambian. `soft_limit` pasa a `head_motion.h`. Sin cambios de simulación, huella, kSimVersion, telemetría, formato ni protocolo. | |

Hallazgos:

| 2026-11-17 | camara-sacudida | A ciegas no hay sacudida: el microrrelieve (λ 2–8 m, 2,8–11 Hz a 80 km/h) delataría la superficie; la cabeza filtra esa banda y la sacudida la amplificaría unas 10 veces. | `eye_offset` devuelve la cabeza tal cual con `blind`. |
| 2026-11-17 | camara-sacudida | Paso bajo en 16 Hz y no en 25: el modo de 30 fps solo muestra hasta 15 Hz; a 20 Hz aún pasa el 53 % de la amplitud (28 % de la energía) y se dobla a 10 Hz. Se reduce, no se quita. | Decisión provisional del carril. |
| 2026-11-17 | camara-sacudida | La grava de hoy (0,45–0,64 m/s²) da ≈0,5 mm rms en el ojo contra ≈0,3 mm en asfalto (`measure_straight`, 80 km/h): casi invisible hasta `irregularidad-b`. Con 3 m/s² de banda 4–16 Hz saldrían ≈9 mm rms: hay que revisar la ganancia con `irregularidad-b` dentro. | La ganancia es una sola constante (`kShakeIntensity`). |

Ediciones propuestas:

- `docs/02` (sección de la cámara/cabeza, si existe): añadir «Sacudida del ojo (`platform/body_shake`): paso alto 4 Hz + paso bajo 16 Hz sobre la aceleración vertical de la carrocería y la velocidad de la suspensión, por paso, sumada a la cabeza; solo con F9, no a ciegas ni en `--golden`.»
- `docs/08`: «Camara-sacudida: a 30 fps el techo útil de la banda es 15 Hz; se eligió 16 Hz. Con 25 Hz el 20 Hz se vería como 10 Hz.»

Pide de lo compartido: nada. (`docs/teclas.md` sin cambios: va con F9.)
