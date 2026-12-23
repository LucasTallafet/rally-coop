# E1-6 · `formato-3`: el tramo lleva su terreno

Carril **sim** (5–9 h) y un encargo corto a **juego** (1–2 h, §4b). Riesgo medio. Depende de las tareas 1 y 3. No espera al hito 1: no cambia la física. Antes, `e1-comun.md` y `docs/02` §6.1.

## 1. Qué hace

Añade al `.stage` la sección que dice de qué montaña sale, y el hueco para los ramales de E5.

## 2. Formato

Lo del formato 2, más:

```text
format = 3

[terrain]                 # opcional: sin ella, el terreno sale de los bordes, como en 1 y 2
source generated          # único valor en E1. «file» llegará con las carreteras reales (E8)
region corsica
cells 512                 # 512 o 768
seed <entero de 64 bits>
version 1                 # kTerrainVersion
<los valores de la región que cambian el terreno, como los escribe write_region>
hash <16 hex>             # TerrainBase::hash()

[branches]                # opcional. Gancho de E5: hoy solo vale vacía
```

- **El archivo guarda la carretera entera,** no «semilla y ya está»: así una generada, una a mano y una real se cargan por el mismo sitio, y cambiar el generador no cambia los tramos guardados. El terreno, que pesa demasiado, se rehace desde la semilla.
- **El tramo lleva dentro los valores de su región** (`amplitud`, erosión, mar…), copiados al generarlo. `region` es solo un nombre. Así no hace falta la ficha para cargarlo: una grabación o un copiloto con otra `corsica.region`, o sin ella, reconstruyen la misma montaña, y afinar la región no rompe los tramos guardados.
- `[terrain]` o `[branches]` en un formato 1 o 2 es un error. Una línea dentro de `[branches]`, también: «ramales: llegan en E5».
- Hash o versión distintos, o un valor que falta o sobra: **error al cargar que dice cuál y qué hacer**, nunca un terreno parecido.
- El generador escribe formato 3 desde aquí.

## 3. Lo que no entra, y por qué

**El identificador de eje no se añade al estado de la pasada.** Valdría siempre cero y cambiaría la huella y todas las grabaciones a cambio de nada. En la API de `StageAxis`, los nombres y comentarios nuevos hablan de «eje principal»; el campo llega con E5.

## 4. Contrato

`StageAxis::parse` lee la sección en una `TerrainRef`. **`StageTrack::build(text, out)` sigue valiendo como está:** el texto basta. Por eso siguen valiendo tal cual `io::parse_world`, `SimWorld::build`, la repetición y el mundo que se manda al copiloto.

**El relieve se calcula una sola vez, de la generación a la carga.** Hay dos sitios donde se repetiría:

1. **Al generar.** `generate_stage` ya tiene el relieve, y cada intento llama a `build` con un texto que lo describe: serían hasta ocho relieves de más por semilla. `build` admite un tercer parámetro opcional, `std::shared_ptr<const TerrainBase> terrain = nullptr`: si su región, semilla, tamaño, versión y hash son los de `[terrain]`, se usa; si no lo son, error, porque es un fallo de quien llama. Sin él, se calcula.
2. **Al cargar.** Hoy el mismo tramo se lee dos veces: quien lo elige o `parse_world` (`src/io/recording.cpp:552`), y `SimWorld::build` (`src/sim/sim_world.cpp:274`). Añade a `WorldDesc` un `std::shared_ptr<const StageTrack> stage_track`, opcional y **que no se serializa**: si está y su texto es el mismo, `SimWorld` lo usa; si no está, hace lo de hoy. Con él y sin él, mismo suelo y misma huella.

`StageTrack` guarda un `TerrainBase` compartido. En esta tarea, el suelo **aún no lo usa**: un formato 3 con `[terrain]` se lee, se comprueba y da el suelo de siempre. Un aviso en el registro lo dice hasta que llegue la tarea 5.

## 4b. Encargo corto a juego (1–2 h), con esto fusionado

`parse_world` deja en `desc.stage_track` el tramo que ya ha leído. Tests en `tests/io`: grabar y repetir un formato 3 da la misma huella; lo mismo **sin la ficha de la región y con ella cambiada**, siempre en una copia temporal (`e1-comun` §9.2); y `[terrain]` con el hash cambiado da el error, no una huella distinta. Las grabaciones de formatos 1 y 2, como están.

## 5. Criterios

- `lazadas` y `sierra`: hash de eje y de suelo iguales. Grabaciones de tests: iguales.
- `kStageFormatVersion` = 3. `StageAxis::hash()` de los formatos 1 y 2, el de siempre; en el 3 acaba con la sección.
- Ida y vuelta: lo que escribe el generador se lee y da los mismos bits.
- Un test por cada error, con su línea y su texto.
- Tiempo añadido a cargar: el de `TerrainBase::build` y nada más de 0,1 s.
- `TerrainBase::builds()` sube **uno** en cada uno de estos tres casos: generar con reintentos, cargar un archivo hasta tener el mundo, y generar y cargar seguido.

**Paradas:** que una grabación vieja deje de leerse.

## 6. No hagas

No leas `source file`. No metas en el archivo la malla del terreno. No cambies el protocolo de red: no hace falta.
