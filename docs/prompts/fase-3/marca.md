# marca (lote 11, carril plataforma)

Del consultor, 2026-12-16 (`mensajes/investigacion-herramientas-2026-12.md` §2.8).

## Para qué

Lucas pulsa una tecla cuando algo le parece raro al volante y sigue conduciendo. Después el agente abre la grabación en ese paso exacto. Así lo que nota queda ligado a un momento concreto en vez de a una descripción.

## Qué

- Una tecla y un botón del mando del conductor que estén libres (los eliges tú con `docs/teclas.md`; criterio en `docs/agentes/criterio-de-lucas.md`). Funcionan en zona, en tramo, con perfiles y en pausa. No en la ventana del copiloto. No en modo a ciegas, si ahí la tecla ya tiene uso.
- Cada pulsación añade una fila a `<grabación>-marcas.csv`, junto al `.rrec` en `grabaciones/` (misma carpeta y mismo nombre base). Columnas: `paso` (el último paso de simulación completo), `s`, `t`, `kmh`, `perfil` (el nombre, o vacío) y `numero` (1, 2, 3…). Cabecera con `# format=1`.
- Aviso de 1 s en pantalla, «marca N», y un tono corto que ya exista.
- No toca la simulación ni el `.rrec`: la marca no entra en la grabación ni en el `SaveState`.
- La ruta se resuelve como las grabaciones (`GetApplicationDirectory()`). Ojo con las tildes en la ruta (aviso de `perfiles-prueba`).

## Rutas

`src/platform/**`, `src/main.cpp`, `tests/platform/**` y `docs/teclas.md` (generado).

## Criterios

1. Una función pura decide la fila a partir del estado (paso, `s`, `t`, velocidad, perfil, contador), con su test.
2. Test de escritura: dos marcas en una grabación dan dos filas, con la cabecera una sola vez; una grabación nueva empieza otro archivo con el contador en 1.
3. Sin marcas, no se crea el archivo.
4. La ayuda (H) lista la marca. `docs/teclas.md` regenerado.
5. Release y Debug en verde. La captura de la ayuda solo cambia si la fila nueva lo pide: en ese caso, la pareja para Lucas.

Fragmento en `docs/progreso/marca.md`, con la edición propuesta de `docs/07` (qué es el archivo y cómo se usa con `rally_replay`).
