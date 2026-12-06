# Tarea `corregir-notas` (lote 10, carril juego): corregir una nota concreta

Reglas comunes: `docs/prompts/fase-2/comun.md` (§13 dentro del lote). Contratos: `mensajes/lote-10.md` §2. Autonomía: `mensajes/lote-8.md` §5.

## Por qué

Prueba del lote 9: «la opción de vaciar lista no funciona y no puedo corregir mis indicaciones». El registro del 2026-12-04 (`20261204-124401-notas.csv`) muestra que «vaciar» sí borra (3, 2 y 3 notas). El problema es otro: solo existen «borrar la última» y «vaciar todo». Para arreglar una nota cantada en el lado equivocado había que borrar de más y volver a cantar, y con el coche avanzando se perdieron curvas (s 995–1140). Decisión: `05`, 2026-12-04, «Corregir notas».

## Lo que hay hoy (comprobado en `integracion`, `2c7387c`)

- `NoteQueue::apply` (`src/game/notes.cpp`): «curva» siempre añade una nota nueva; la cola no sabe de cambios de dirección.
- La tablet decide que un cambio de dirección «tiene nota» si hay un ancla en [s_start − 20 m, s_end] (`kNoteSlackBefore`, `src/platform/tablet_cursor.h`). El ancla de una nota no tiene por qué ser el s_start: puede venir de un cursor deslizado o de un clic.
- `NotesState` (`src/net/notes_wire.h`) solo lleva las anclas y la última nota: la tablet no puede enseñar qué dice la nota que tiene debajo.
- Una orden que trae un campo que su clase no usa se rechaza (`decode_note_order`).

Por eso la corrección y el borrado van con **el ancla exacta de la nota**, y el estado de las notas lleva el contenido de cada una.

## Qué hacer (modelo y red; la interfaz es de `corregir-tablet`)

1. **Orden «corregir»:** el ancla de una nota (la de `NotesState`, en mm), el grado y el lado nuevos.
   - La nota con esa ancla cambia de grado y de lado, y pierde sus modificadores, su distancia y sus peligros. Conserva su ancla.
   - Cuenta como llegada nueva: pasa al final del orden de llegada. Así, al llenarse la cola, se va por su nueva hora de llegada (`notas-2`), y un modificador o una distancia que se canten después van a ella.
   - No es un borrado: no entra en la lista de borradas, y el panel no la tacha.
   - Sin una nota con esa ancla, «sin nota». Con el coche ya pasado el ancla, se rechaza con un resultado propio («ya pasada»).
   - Con varias notas con la misma ancla, la que llegó la última.
2. **Orden «borrar esta»:** el ancla de una nota. La quita (con varias, la que llegó la última), y sí cuenta como borrada. Sin una nota con esa ancla, «sin nota». «Borrar la última» y «vaciar» no cambian.
3. **«Curva» no cambia:** siempre añade. El host no busca la nota más cercana.
4. **La red: protocolo 6.**
   - Las dos órdenes nuevas, en los 14 B de hoy.
   - `NotesState` lleva, por nota: ancla, grado, lado, marcas y distancia.
   - El nuevo resultado «ya pasada».
5. **El registro de notas, `format=4`:** «corregir», con la nota vieja y la nueva, y el borrado con ancla.

## Criterios (`tests/game/`, `tests/net/` y `tests/io/`; Release y Debug)

1. «Corregir» sobre un ancla con nota: esa nota cambia de contenido y pasa al final de la llegada, ninguna otra cambia, y el registro dice «corregir» con la vieja y la nueva.
2. «Borrar esta» quita esa nota y no otra; «borrar la última», la última.
3. «Corregir» de una nota que el coche ya ha pasado se rechaza con «ya pasada»; sobre un ancla sin nota, «sin nota».
4. Las órdenes y el estado llegan iguales por la red; un copiloto del protocolo 5 se rechaza con su texto.
5. El estado con 256 notas cabe y se decodifica; su tamaño va en el informe.
6. Determinismo: dos pasadas con las mismas órdenes dejan la misma cola.

## Paradas

- Un test de otro carril falla.
