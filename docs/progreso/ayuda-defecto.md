# Ayuda de dirección por defecto · Lote 12 · Plataforma

## Fila del registro

| Fecha | Fase | Horas | Qué se hizo | Siguiente paso |
| --- | --- | --- | --- | --- |
| 2026-12-19 | 3 | | Lote 12, `ayuda-defecto`. La ayuda de dirección arranca desactivada si no hay `ajustes.txt` o falta `ayuda_direccion`. Se respeta el valor guardado y se mantiene F6. | Revisar la decisión en la 2.10. |

## Hallazgos de las pruebas

| Fecha | Prueba | Resultado | Decisión afectada |
| --- | --- | --- | --- |
| 2026-12-19 | Ajustes del jugador y ayudas del mundo | Un archivo antiguo que solo guarda el asiento conserva su altura y deja la ayuda desactivada. Con `ayuda_direccion = 1` la ayuda se activa y se conserva al guardar y volver a leer. F3 refleja ambos estados. | Valor inicial de la ayuda de dirección. |

## Pide de lo compartido

**Para el consultor**

- En `01` §7.1, «Dirección», sustituir «La ayuda es un ajuste de cada jugador: activada o desactivada, activada por defecto, y se registra con la pasada como las demás ayudas.» por «Cada jugador puede activar o desactivar la ayuda. Por defecto está desactivada, de forma provisional hasta la 2.10. La elección se registra con la pasada como las demás ayudas.»
- En `05`, «Diseño de juego», fila «Dirección», sustituir solo «(activada por defecto)» por «(desactivada por defecto hasta la 2.10)». Añadir la siguiente fila en «Cambios».

| Fecha | Decisión | Antes | Después | Motivo |
| --- | --- | --- | --- | --- |
| 2026-12-18 | Ayuda de dirección (valor por defecto) | Activada | Desactivada, provisional hasta la 2.10 | Prueba del lote 11: “no ayuda, zona muerta, pierde y gana agarre”; falla en la horquilla en los lotes 9, 10 y 11 |

**Para el integrador**

En `07` §8, sustituir «La ayuda de dirección (F6, activada por defecto)» por «La ayuda de dirección (F6, desactivada por defecto hasta la 2.10)». El apartado de ajustes de `02` no cita el valor inicial de esta ayuda.
