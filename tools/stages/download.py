"""Descarga opcional de un tramo: baja las carreteras de la zona de OpenStreetMap (Overpass),
sigue la carretera más corta por los controles y escribe un GPX. Las cotas opcionales se
toman a paso fijo. Cada respuesta se conserva en datos/cache/.

    python download.py --name medina_azahara --start 37.89028,-4.86194 --end 37.90139,-4.87056 \
        --out datos/medina_azahara.gpx [--elevation mdt05]

Necesita red salvo con --offline y caché completa. Solo biblioteca estándar.
Los datos son de OpenStreetMap (© colaboradores de OpenStreetMap, ODbL): el informe del
analizador lleva la atribución. Un GPX de más de 200 KB o de licencia dudosa no va a git:
se guarda el JSON de resultados y esta orden.

La salida y la meta se piden como latitud,longitud en grados decimales (37°53′25″ N =
37,89028; 4°51′43″ O = -4,86194). La ruta sigue las vías con highway=* que se pueden
conducir (no peatonales ni escaleras): cuando la salida o la meta no cae sobre un nodo,
se toma el nodo más cercano, así que conviene comprobar la longitud con el libro de ruta.
"""

import argparse
import heapq
import json
import math
import sys
import urllib.error
from pathlib import Path

import elevation
import sources

# Vías por las que no corre un coche.
EXCLUDED = "footway|path|steps|cycleway|pedestrian|bridleway|corridor|construction|proposed"


def haversine(a, b):
    r = 6371008.8
    la1, lo1, la2, lo2 = map(math.radians, (a[0], a[1], b[0], b[1]))
    h = math.sin((la2 - la1) / 2) ** 2 + math.cos(la1) * math.cos(la2) * math.sin((lo2 - lo1) / 2) ** 2
    return 2 * r * math.asin(math.sqrt(h))


def bbox_query(start, end, pad_deg, ref=None, via=()):
    points = [start, *via, end]
    s = min(p[0] for p in points) - pad_deg
    n = max(p[0] for p in points) + pad_deg
    w = min(p[1] for p in points) - pad_deg
    e = max(p[1] for p in points) + pad_deg
    refs = [ref] if isinstance(ref, str) else (ref or [None])
    queries = []
    for value in dict.fromkeys(refs):
        tag = '["ref"=' + json.dumps(value, ensure_ascii=False) + ']' if value else ""
        queries.append(f'way["highway"]["highway"!~"^({EXCLUDED})$"]'
                       f'["access"!~"^(private|no)$"]{tag}({s:.5f},{w:.5f},{n:.5f},{e:.5f});')
    return "[out:json][timeout:90];(" + "".join(queries) + ");(._;>;);out body;"


def structure(tags):
    return any(tags.get(k, "no") not in ("no", "0", "false") for k in ("bridge", "tunnel"))


def build_graph(data, segments=None):
    """Grafo no dirigido. segments guarda la vía y las etiquetas de cada arista."""
    nodes = {el["id"]: (el["lat"], el["lon"])
             for el in data.get("elements", []) if el.get("type") == "node"}
    adj = {}
    seen = set()
    for el in data.get("elements", []):
        tags = el.get("tags", {})
        if el.get("type") != "way" or any(tags.get(k) in ("private", "no")
                                           for k in ("access", "vehicle", "motor_vehicle", "motorcar")):
            continue
        ids = el.get("nodes", [])
        for a, b in zip(ids, ids[1:]):
            # Una referencia que falta corta la continuidad. No saltar hasta el nodo siguiente.
            key = min(a, b), max(a, b)
            if a not in nodes or b not in nodes or key in seen or a == b:
                continue
            seen.add(key)
            d = haversine(nodes[a], nodes[b])
            adj.setdefault(a, []).append((b, d))
            adj.setdefault(b, []).append((a, d))
            if segments is not None:
                segments[key] = {"way": el["id"], "tags": tags}
    return nodes, adj


def nearest_node(nodes, adj, point):
    best = None
    for i, p in nodes.items():
        if i not in adj:
            continue
        d = haversine(p, point)
        if best is None or d < best[0] or (d == best[0] and i < best[1]):
            best = (d, i)
    if best is None:
        raise ValueError("la zona no tiene carreteras")
    return best[1], best[0]


def shortest_path(adj, src, dst):
    """Dijkstra por longitud. Devuelve la lista de ids de nodo, o None si no hay camino."""
    dist = {src: 0.0}
    prev = {}
    heap = [(0.0, src)]
    while heap:
        d, u = heapq.heappop(heap)
        if u == dst:
            break
        if d > dist.get(u, math.inf):
            continue
        for v, w in adj.get(u, ()):
            nd = d + w
            if nd < dist.get(v, math.inf):
                dist[v] = nd
                prev[v] = u
                heapq.heappush(heap, (nd, v))
    if dst not in dist:
        return None
    path = [dst]
    while path[-1] != src:
        path.append(prev[path[-1]])
    return path[::-1]


def route_details(data, start, end, via=()):
    """Concatena caminos mínimos entre controles, sin duplicar la junta."""
    segments = {}
    nodes, adj = build_graph(data, segments)
    controls = [nearest_node(nodes, adj, p) for p in (start, *via, end)]
    path = [controls[0][0]]
    for dst, _ in controls[1:]:
        leg = shortest_path(adj, path[-1], dst)
        if leg is None:
            raise ValueError("no hay carretera continua entre controles")
        path.extend(leg[1:])
    if len(path) < 2:
        raise ValueError("la ruta se reduce a un punto")
    keys = [(min(a, b), max(a, b)) for a, b in zip(path, path[1:])]
    repeated = len(keys) != len(set(keys))
    if repeated:
        print("Aviso: la ruta repite una arista. Comprueba los puntos de paso.", file=sys.stderr)
    return dict(points=[nodes[i] for i in path], nodes=path, repeated=repeated,
                offsets_m=[d for _, d in controls], segments=[segments[k] for k in keys])


def route_between(data, start, end, via=()):
    """Puntos del eje y distancia desde la salida y la meta al nodo más próximo."""
    route = route_details(data, start, end, via)
    return route["points"], route["offsets_m"][0], route["offsets_m"][-1]


def gpx_text(name, points):
    """GPX 1.1 con una traza. points = [(lat, lon, ele|None)] o [(lat, lon)]."""
    esc = name.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
    lines = ['<?xml version="1.0" encoding="UTF-8"?>',
             '<gpx version="1.1" creator="rally-stage-tools" xmlns="http://www.topografix.com/GPX/1/1">',
             f"<trk><name>{esc}</name><trkseg>"]
    for p in points:
        ele = p[2] if len(p) > 2 else None
        if ele is None:
            lines.append(f'<trkpt lat="{p[0]:.7f}" lon="{p[1]:.7f}"/>')
        else:
            lines.append(f'<trkpt lat="{p[0]:.7f}" lon="{p[1]:.7f}"><ele>{ele:.3f}</ele></trkpt>')
    lines.append("</trkseg></trk></gpx>")
    return "\n".join(lines) + "\n"


def fetch_overpass(start, end, pad_deg=0.01, ref=None, via=(), offline=False):
    return sources.overpass(bbox_query(start, end, pad_deg, ref, via), offline)


def elevated_route(route, source, offline=False):
    pts, s, node_s = elevation.sample_route(route["points"], source)
    runs = elevation.exclusions(node_s, [structure(seg["tags"]) for seg in route["segments"]])
    z = elevation.route_heights(pts, s, route["points"][-1], node_s[-1], runs, source, offline)
    route.update(height_source=source, resolution_m=elevation.RESOLUTION[source], excluded_m=runs)
    return [(p[0], p[1], h) for p, h in zip(pts, z, strict=True)]


def parse_latlon(text):
    lat, lon = (float(x) for x in text.split(","))
    if not (-90 <= lat <= 90 and -180 <= lon <= 180):
        raise ValueError("coordenadas fuera de rango")
    return lat, lon


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--name", required=True)
    ap.add_argument("--start", required=True, type=parse_latlon, help="lat,lon de la salida")
    ap.add_argument("--end", required=True, type=parse_latlon, help="lat,lon de la meta")
    ap.add_argument("--out", required=True, help="GPX de salida")
    ap.add_argument("--ref", action="append", help="ref de OSM permitida, repetible")
    ap.add_argument("--via", action="append", type=parse_latlon, default=[], help="lat,lon de paso")
    ap.add_argument("--via-source", action="append", default=[], help="fuente de cada punto de paso")
    ap.add_argument("--details", type=Path, help="JSON de controles, etiquetas y exclusiones")
    ap.add_argument("--pad", type=float, default=0.01, help="margen del recuadro, grados")
    ap.add_argument("--offline", action="store_true")
    ap.add_argument("--elevation", nargs="?", const="eudem25m", choices=elevation.RESOLUTION)
    args = ap.parse_args(argv)
    if args.via_source and len(args.via_source) != len(args.via):
        ap.error("indica una fuente por cada --via")
    try:
        data = fetch_overpass(args.start, args.end, args.pad, args.ref, args.via, args.offline)
        route = route_details(data, args.start, args.end, args.via)
        route.update(via=args.via, via_sources=args.via_source, refs=args.ref,
                     start=args.start, end=args.end, source=sources.OVERPASS,
                     date=data.get("osm3s", {}).get("timestamp_osm_base"))
        pts = route["points"]
        da, db = route["offsets_m"][0], route["offsets_m"][-1]
        out = elevated_route(route, args.elevation, args.offline) if args.elevation else pts
        if args.details:
            args.details.write_text(json.dumps(route, ensure_ascii=False), encoding="utf-8")
    except (urllib.error.URLError, OSError, ValueError, KeyError, RuntimeError) as e:
        print(f"descarga fallida: {e}", file=sys.stderr)
        return 1
    with open(args.out, "w", encoding="utf-8") as f:
        f.write(gpx_text(args.name, out))
    length = sum(haversine(a, b) for a, b in zip(pts, pts[1:]))
    print(f"{args.name}: {len(pts)} puntos, {length / 1000:.2f} km; el nodo de salida está a "
          f"{da:.0f} m y el de meta a {db:.0f} m de las coordenadas dadas -> {args.out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
