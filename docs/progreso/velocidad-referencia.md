## Fila del registro

| Fecha | Fase | Horas | Qué se hizo | Siguiente paso |
| --- | --- | --- | --- | --- |
| 2026-11-17 | 3 | | **Lote 8, `velocidad-referencia`.** Perfil de velocidad de referencia del tramo en `sim/reference_speed` (puro, por `rmath`, al cargar, rejilla de 1 m de −20 a L + 250): límite local único v_lim² = g·f/(\|κ\| + κ_v·f), con f = (μ + tan θ)/(1 − μ·tan θ), tan θ = −bank·signo(κ) y κ_v = max(0, −y''); pasadas hacia delante (parado en s = −5, a(v) = 4·(1 − v/58,37) m/s²) y hacia atrás (7 m/s², desde 0 en L + 250), con la elipse de adherencia; coche de referencia en constantes (μ 0,72 de la grava del 205 a F_z0, 210 km/h), no leído de `data/cars/`. Por cambio de dirección, `corner_speed(s0, s1)`: mínimo de v_lim (da la nota) y mínimo del perfil; `reference_grade(v, ángulo)` con la escala de `01` §5.1; lista de saltos (donde el tope de cresta es el límite activo); tiempo ∫ ds/v_ref. `lazadas`: notas 4, 2, 2, H, H, 4 (límites locales 90,1, 63,1, 63,1, 24,8, 24,8 y 98,6 km/h); tiempo de referencia 58,46 s (conductor de test 88,1 s); sin saltos; hash del perfil `0xcdcac1a5d50a96dc`, el mismo con `lazadas_irregular`. Coste al cargar: `lazadas` 0,34 ms (1422 muestras, 24 KiB); 30 km 8,3 ms (30 857 muestras, 0,5 MiB). Tests 832 → 844 (Release; Debug 820/820 sin los 20 excluidos). Huella `0x66c9e3a86632750e`, reservas 1990, telemetría `0xfe3c612ddcaa6805`, `kSimVersion` 5 y hashes de los tramos sin cambios (nada entra en el paso ni en `SimWorld`). Sin validar a ojo (no se conduce; lo juzga Lucas con el bot) | `irregularidad-b` y `bot-copiloto` (consumen la interfaz) |

## Hallazgos

| Fecha | Prueba | Resultado | Decisión afectada |
| --- | --- | --- | --- |
| 2026-11-17 | `velocidad-referencia`: notas de `lazadas` con la nota desde el límite local | Cambio 1 (R 80, −5 %): 90,1 km/h, nota 4 (Lucas cantó «6»: no coincide). Cambios 2 y 3 (R 40, ±4 %): 63,1 km/h, nota 2 («2» coincide; «1» no). Horquillas (R 6, ±6 %): 24,8 km/h, H. Cambio 6 (R 100, −3 %): límite local 98,6 km/h, nota 4; el mínimo del perfil es 70,8 km/h en s 907,7 (aún acelerando desde la horquilla), que daría un 3 | `05`, «Escala de notas»: «sobre el perfil» frente a «la geometría»; el carril da la nota con el límite local (decisión provisional) |
| 2026-11-17 | `velocidad-referencia`: el tiempo de referencia de `lazadas` | 58,46 s frente a 88,1 s del conductor de test: el conductor de test va a velocidades objetivo prudentes, y el perfil va al límite de la grava seca de referencia | Ninguna (el piloto IA de la fase 4 irá al 90 %) |
| 2026-11-17 | `velocidad-referencia`: curva sobre cresta | R 150 con peralte a favor del 2 % sobre una cresta de +8 % a −8 % en 60 m: 104,9 km/h (nota 4) con el límite único; por separado (el menor del lateral y del de cresta), 119,7 km/h (nota 5) | `05`, «Velocidad de referencia»: el tope de cresta y el giro se combinan |

## Ediciones de `docs/02`, `07` y `08`

### `docs/02-arquitectura.md` §6, al final de «### 6.6 Carga» (antes de «## 7. Red»), añadir la subsección:

> ### 6.7 Velocidad de referencia (lote 8)
>
> `sim/reference_speed.h`: un perfil `v_ref(s)` por tramo en grava seca de referencia, sacado del esqueleto (`StageAxis`, sin la irregularidad: la irregularidad no cambia las notas). Puro y determinista (por `rmath`), se calcula una vez al cargar y se guarda en una rejilla de 1 m (`kReferenceStep`) de −20 m a L + 250 m (las prolongaciones de `StageTrack`). No entra en el paso ni en `SimWorld`. Lo usan los límites de la irregularidad, el copiloto bot (la nota) y, en la fase 4, el piloto IA (al 90 %, §6.4).
>
> - **Coche de referencia** (`ReferenceCar`, constantes): μ = 0,72 (`[tire.gravel] mu_peak` de `mid_awd_turbo.car`, a F_z0), tope 58,37 m/s (210 km/h), aceleración 4·(1 − v/v_tope) m/s² (1,5 a 130 km/h), frenada 7 m/s², suelo 1 m/s, salida parada en s = −5. No se lee de `data/cars/`: v_ref, y con ella el suelo de un tramo con irregularidad, no depende del coche elegido ni de sus ajustes.
> - **Límite local** v_lim(s), uno solo para el giro y la cresta: v_lim² = g·f/(\|κ\| + κ_v·f), f = (μ + tan θ)/(1 − μ·tan θ), tan θ = −bank·signo(κ) (a favor de la curva > 0), κ_v = max(0, −y''). Con κ_v = 0 es la fórmula lateral; con κ = 0, v² = g/κ_v (no despegar). Guardas: 1 − μ·tan θ ≤ 0, sin término lateral; μ + tan θ ≤ 0, el suelo. Acotado a [1 m/s, v_tope]; en las prolongaciones, v_tope. No depende del sentido: es el que deben usar los límites que valen en las dos pasadas.
> - **Pasadas:** hacia delante desde la salida parada y hacia atrás desde 0 en L + 250; lo longitudinal se multiplica por √(1 − u²), con u = v²·(\|κ\| + κ_v·f)/(g·f), evaluado en la muestra de la que parte cada paso. En un arco a tope u = 1: ni se acelera ni se frena. v_ref = el menor de las dos. Cada muestra lleva su límite activo (salida, aceleración, frenada, lateral o cresta). No cuenta la pendiente (g·sen: ±0,78 m/s² al 8 %).
> - **Saltos:** el tope de cresta vale siempre. La lista de saltos son los tramos donde el perfil sin el término de cresta despegaría (v²·κ_v > g); el formato no marca saltos.
> - **Cambio de dirección:** `corner_speed(s0, s1)` da el mínimo de v_lim (en la rejilla y en los `breaks()` del eje) y el mínimo de v_ref. La nota sale del primero con `reference_grade(v, ángulo)`: 6 desde 130 km/h, 5 desde 105, 4 desde 85, 3 desde 65, 2 desde 45, si no 1; H con \|ángulo\| ≥ 135° y menos de 45 km/h (`01` §5.1). Su enum tiene los valores de `game::NoteGrade`.
> - **Tiempo de referencia:** ∫ ds/v_ref de 0 a L. En `lazadas`, 58,46 s.
> - **Coste:** `lazadas` 0,34 ms y 24 KiB; un tramo de 30 km, 8,3 ms y 0,5 MiB.
>
> **Para el depurador (F3), más adelante (plataforma):** en la s del coche, v_ref, v_lim y el límite activo, y su velocidad frente a v_ref; la nota de referencia del próximo cambio de dirección con sus dos mínimas; los saltos que vienen, con su s.

## Pide de lo compartido

- Al consultor: la fila de `05` «Escala de notas» dice «sobre el perfil de velocidad de referencia» y `docs/prompts/fase-3/bot-copiloto.md:15` dice «velocidad mínima del perfil». El carril da la nota desde el mínimo del límite local (la geometría, como `01` §5.1). Las dos líneas deberían decir lo mismo que el código (o el bot usa `profile_min`, que ya está en la interfaz).
