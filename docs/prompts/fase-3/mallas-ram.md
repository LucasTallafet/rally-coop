# Tarea `mallas-ram` (lote 9, carril plataforma): las copias en RAM de las mallas ya subidas a la gráfica

Reglas comunes: `docs/prompts/fase-2/comun.md` (§13 dentro del lote). Contratos: `mensajes/lote-9.md` §2. Autonomía: `mensajes/lote-8.md` §5.

## Por qué

Con `sierra`, el proceso usa 604 MB privados. Unos 138 MB son de la parte B del dibujo, y la sospecha es que son la copia que guarda raylib en RAM de cada malla después de subirla a la gráfica. El presupuesto de `03` es de 3 GB, así que no corre prisa, pero el generador (fase 4) hará tramos de 30 km.

## Qué hacer

1. **Medir** cuánta memoria de CPU ocupan las mallas del tramo después de subirlas: los vértices, los índices y las copias de raylib. Hazlo con `sierra` y con el sintético de 30 km.
2. **Si nada las vuelve a leer** (ni la reconstrucción por ventana, ni la recolocación, ni la tecla U, ni la depuración), soltar las copias de CPU después de subirlas y quedarse solo con lo que está en la gráfica.
3. **Si algo sí las lee,** decir qué, y soltar solo lo que no haga falta.

## Criterios

- La memoria privada del proceso con `sierra`, antes y después, sin umbral, en el informe.
- Las capturas de `golden/` no cambian.
- La U, la recolocación y el cambio de ventana del tramo siguen funcionando, con sus tests.
- Release y Debug en verde.

## Paradas

- Soltar las copias obliga a tocar raylib.
- Un test de otro carril falla.
