# E1-8 · `objetos`: rocas y bosques que esconden curvas

Carril **sim**. 4–8 h. Riesgo medio. Depende de las tareas 5 y 7. Antes, `e1-comun.md`, `docs/02` §6.5 y `docs/agentes/direccion-artistica.md`.

## 1. Qué hace

Coloca lo que **tapa la vista o se puede tocar**: rocas grandes, masas de bosque y muros. Es lo que hace que el copiloto sirva de algo, y tiene que ser igual en los dos PC. La hierba, los matorrales y los árboles sueltos que solo adornan no son de esta tarea: los pone la plataforma y no entran en la simulación.

## 2. Contrato

```cpp
struct StageObject { ObjectKind kind; double x, y, z, heading; float size[3]; std::uint8_t variant; };
```

- **Tipos:** `Rock`, `Forest` y `Wall`. Cada uno, con una forma sencilla de ocultación y otra de choque.
- Se calculan al cargar, a partir de la semilla y las celdas. **No van en el archivo.** Entran en el hash del suelo del formato 3.
- **Choque:** cuerpos estáticos en el mismo lote que el tramo, antes de `seal()` y en orden de `s`. La masa de bosque choca por su borde.
- **La forma de ocultación es un mínimo garantizado, no un modelo:** el dibujo puede ser tan rico como quiera mientras tape al menos eso (`02` §6.5). **Lo dibuja la tarea 9:** déjale una función que dé los objetos con sus dos formas.

## 3. Colocación

- **Por la naturaleza primero:** rocas donde hay poco suelo y pendiente; bosque donde hay suelo y humedad; muros en el borde de caída.
- **Por el juego después:** en el interior de las curvas se elige, entre los sitios naturales, el que más tapa. No se inventa un bosque en una pared de roca.
- **Una vista larga del valle puede convivir con una curva que no se ve.** No tapes el lado de la caída por sistema.
- Ninguno a menos de 1,5 m del arcén, ni sobre la carretera de otra pasada, ni a menos de 40 m de la salida o de la meta en la calzada.

## 4. Criterios

| Criterio | Valor |
| --- | --- |
| Semillas 1–100: siguen siendo válidas | Las mismas que antes de la tarea |
| Distancia al arcén de cualquier pasada | ≥ 1,5 m, en todas |
| Mismo hash en Release y Debug | Igual |
| Paso de simulación, media / p99 en las semillas 1 a 3 | Sin pasar de 0,5 ms; se da la diferencia con y sin objetos |
| Reservas en el paso | 0 |
| Carga | ≤ 0,5 s más |

**Medida, sin aprobado:** a 1,10 m de altura del ojo, cada 10 m y en los dos sentidos, metros de carretera visibles y fracción de curvas cuya salida no se ve al empezar a frenar, con y sin objetos. El límite lo pondrá E2; esta cifra sirve para fijarlo. Sale de un diagnóstico de esta tarea a un CSV y al informe; el visor no se toca.

Prueba de choque: el coche contra una roca, un muro y un borde de bosque a 60 km/h, sin atravesarlos ni quedarse dentro.

**Paradas:** que el choque con objetos estáticos cambie la huella de los tramos sin objetos.

## 5. No hagas

Ni objetos que se rompen (fase 6), ni público, ni modelos: hasta la tarea 9 no se ven, y **esta no se enseña a Lucas sola**. No uses la medida de vista para rechazar semillas.
