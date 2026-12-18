"""Selección regional de carreteras OSM para el banco. Coordenadas en orden latitud, longitud."""
import argparse
import collections
import json
import math

import analyze
import download
import elevation
import geo
from sources import CACHE, OVERPASS, overpass

# Sur, oeste, norte, este. El identificador de caja se conserva en cada resultado.
BOXES = {
    "wales": ("Gales", (52.19, -3.91, 52.53, -3.48)),
    "peloponnese": ("Peloponeso", (37.68, 22.30, 37.98, 22.68)),
    "corsica": ("Córcega", (41.98, 8.86, 42.36, 9.30)),
    "alps": ("Alpes marítimos", (43.84, 7.07, 44.12, 7.55)),
    "finland": ("Finlandia central", (61.72, 24.79, 62.08, 25.45)),
    "canary": ("Canarias", (27.79, -15.79, 28.12, -15.42)),
    "cordoba": ("Sierras de Andalucía", (37.91, -5.08, 38.20, -4.64)),
    "sevilla": ("Sierras de Andalucía", (37.76, -6.02, 38.07, -5.57)),
}


def query(bounds):
    bbox = "(" + ",".join(str(x) for x in bounds) + ")"
    access = '["access"!~"^(private|no)$"]'
    return ('[out:json][timeout:90];('
            'way["highway"~"^(tertiary|unclassified|service)$"]' + access + bbox + ';'
            'way["highway"="track"]["tracktype"~"^grade[123]$"]' + access + bbox + ';);out geom;')


def fetch(key, offline=False):
    """En caso de 504, conserva las respuestas válidas y biseca solo la caja fallida."""
    from urllib.error import HTTPError

    if not offline:
        try:
            return fetch(key, True)
        except FileNotFoundError:
            pass
    rows, dates = {}, set()

    def collect(bounds, depth):
        try:
            data = overpass(query(bounds), offline or depth == 0)
        except (FileNotFoundError, HTTPError) as err:
            if depth >= 4 or isinstance(err, HTTPError) and err.code != 504:
                raise
            s, w, n, e = bounds
            if depth % 2:
                m = round((w+e)/2, 6)
                parts = [(s, w, n, m), (s, m, n, e)]
            else:
                m = round((s+n)/2, 6)
                parts = [(s, w, m, e), (m, w, n, e)]
            for box in parts:
                collect(box, depth+1)
        else:
            dates.add(data["osm3s"]["timestamp_osm_base"])
            rows.update((el["id"], el) for el in data["elements"])

    collect(BOXES[key][1], 0)
    return {"elements": list(rows.values()), "osm3s": {"timestamp_osm_base": " / ".join(sorted(dates))}}



def eligible(tags):
    kind = tags.get("highway")
    return (kind in ("tertiary", "unclassified", "service", "track")
            and (kind != "track" or tags.get("tracktype") in ("grade1", "grade2", "grade3"))
            and not any(tags.get(k) in ("private", "no") for k in ("access", "vehicle", "motor_vehicle", "motorcar"))
            and tags.get("service") not in ("driveway", "parking_aisle", "drive-through")
            and tags.get("area") != "yes")


def surface(tags):
    value = tags.get("surface")
    if value == "asphalt":
        return "asphalt"
    if value in ("gravel", "fine_gravel"):
        return "gravel"
    if value in ("dirt", "earth", "soil", "ground"):
        return "dirt"
    return "unknown"


def edge(a, b):
    return (min(a, b), max(a, b))


def network(data, bounds):
    """Deduplica segmentos OSM por sus dos nodos. No crea aristas entre puntos cercanos."""
    s, w, n, e = bounds
    coords, links = {}, {}
    for way in sorted(data["elements"], key=lambda el:el["id"]):
        tags = way.get("tags", {})
        if not eligible(tags):
            continue
        prev = None
        for node, pos in zip(way["nodes"], way["geometry"], strict=True):
            if not pos or not (s <= pos["lat"] <= n and w <= pos["lon"] <= e):
                prev = None
                continue
            point = (pos["lat"], pos["lon"])
            coords[node] = point
            if prev is not None and node != prev:
                dist = download.haversine(coords[prev], point)
                if dist >= .05:
                    links.setdefault(edge(prev, node), (way["id"], tags, dist))
            prev = node
    return coords, links


def chains(coords, links):
    """Empareja ramales por continuidad. Cada arista pertenece como máximo a una cadena."""
    adj = collections.defaultdict(list)
    for a, b in links:
        adj[a].append(b)
        adj[b].append(a)
    def bearing(node, other):
        lat, lon = coords[node]
        lat2, lon2 = coords[other]
        return math.atan2((lon2-lon)*math.cos(math.radians(lat)), lat2-lat)

    following = {}
    for node, neighbours in adj.items():
        choices = []
        for i, a in enumerate(neighbours):
            wa, ta, _ = links[edge(a, node)]
            for b in neighbours[i+1:]:
                wb, tb, _ = links[edge(b, node)]
                if surface(ta) != surface(tb):
                    continue
                turn = abs(abs(bearing(node, a)-bearing(node, b))-math.pi)
                shared = any(ta.get(k) and ta.get(k) == tb.get(k) for k in ("ref", "name"))
                if turn > math.pi/2 and not (shared or wa == wb):
                    continue
                choices.append(((wa != wb, not shared, ta["highway"] != tb["highway"], turn), a, b))
        for _, a, b in sorted(choices):
            if (a, node) not in following and (b, node) not in following:
                following[a, node] = b
                following[b, node] = a

    used = set()
    ends = sorted((a, b) for a in adj for b in adj[a] if (b, a) not in following)
    # Las componentes sin extremos son circuitos. El banco busca recorridos punto a punto.
    for a, b in ends:
        if edge(a, b) in used:
            continue
        path, seen = [a], {a}
        while b is not None and b not in seen and edge(a, b) not in used:
            path.append(b)
            seen.add(b)
            used.add(edge(a, b))
            a, b = b, following.get((a, b))
        yield path


def split(path, links):
    """Divide cadenas largas en partes aproximadamente iguales de hasta 25 km."""
    lengths = [links[edge(a, b)][2] for a, b in zip(path, path[1:])]
    total = sum(lengths)
    if total < 3000:
        return
    count = math.ceil(total/24500)
    start, passed = 0, 0.
    for i, dist in enumerate(lengths, 1):
        passed += dist
        if count > 1 and passed >= total/count:
            yield path[start:i+1]
            total -= passed
            count -= 1
            start, passed = i, 0.
    yield path[start:]


def candidates(key, data):
    region, bounds = BOXES[key]
    coords, links = network(data, bounds)
    for path in chains(coords, links):
        for part in split(path, links):
            pieces = [links[edge(a, b)] for a, b in zip(part, part[1:])]
            length = sum(p[2] for p in pieces)
            if not 3000 <= length <= 25000:
                continue
            ids = list(dict.fromkeys(p[0] for p in pieces))
            tags = [p[1] for p in pieces]
            points = [coords[n] for n in part]
            names = [t.get("ref") or t.get("name") for t in tags]
            label = collections.Counter(v for v in names if v).most_common(1)
            yield dict(id=f"{key}-{part[0]}-{part[-1]}", box=key, region=region, type="referencia",
                       name=label[0][0] if label else f"OSM {ids[0]}",
                       mountain=key != "finland", surface=surface(tags[0]), ways=ids,
                       surface_tags=sorted(set(t.get("surface", "-") for t in tags)),
                       date=data["osm3s"]["timestamp_osm_base"], source=OVERPASS,
                       points=points, flags=[download.structure(t) for t in tags], nodes=part,
                       distance_m=round(length, 3))


# En cada caja, (firme, cupo, plazas reservadas a >= 8 km). Los firmes más escasos
# se piden primero. Si no alcanzan su cupo, el sobrante se cubre por densidad.
QUOTAS = {
    "wales": [("gravel", 9, 5)],
    "peloponnese": [("dirt", 3, 1), ("gravel", 3, 2), ("asphalt", 4, 2)],
    "corsica": [("asphalt", 9, 5)],
    "alps": [("asphalt", 9, 5)],
    "canary": [("asphalt", 9, 5)],
    "cordoba": [("dirt", 2, 1), ("asphalt", 3, 2)],
    "sevilla": [("dirt", 3, 1), ("asphalt", 2, 1)],
    "finland": [("gravel", 6, 3)],
}
SPAIN = {"canary", "cordoba", "sevilla"}
MAX_EXCLUDED_FRACTION = .05
MAX_TOTAL_FRACTION = .01
MAX_SINGLE_M = 150


def rank(rows):
    for row in rows:
        xy, _ = geo.project([(p[0], p[1], None) for p in row["points"]])
        plan = analyze.analyze(xy, None, analyze.PARAMS["map"])
        row["plan"] = plan
        row["density"] = plan["direction_changes_per_km"]
    return sorted(rows, key=lambda row: (-row["density"], row["id"]))


def acquire(row, source, offline):
    """Descarta por propiedades de la traza, nunca por un fallo transitorio de la red."""
    points, s, node_s = elevation.sample_route(row["points"], source)
    runs = elevation.exclusions(node_s, row["flags"])
    lengths = [b-a for a, b in runs]
    if sum(lengths) > MAX_EXCLUDED_FRACTION * node_s[-1] or max(lengths, default=0) > MAX_SINGLE_M:
        raise elevation.NoHeight("exceso de puentes o túneles")
    if not 3000 <= node_s[-1] <= 25000:
        raise elevation.NoHeight("fuera de 3–25 km tras el remuestreo")
    z = elevation.route_heights(points, s, row["points"][-1], node_s[-1], runs, source, offline)
    relief = max(z)-min(z)
    if row["mountain"] and relief < 150:
        raise elevation.NoHeight(f"desnivel de {relief:.2f} m")
    return dict(source=source, node_s=node_s, z=z, exclusions=runs, relief_m=relief)


def choose(key, rows, offline=False):
    """El orden depende solo del firme, la longitud, los cambios por km y el id."""
    source = "mdt05" if key in SPAIN else "eudem25m"
    chosen, used = [], set()

    def fill(firm, count, minimum_m):
        for row in rows:
            if count == 0:
                break
            if "result" in row or row["distance_m"] < minimum_m:
                continue
            if firm and row["surface"] != firm:
                continue
            edges = {edge(a, b) for a, b in zip(row["nodes"], row["nodes"][1:])}
            if edges & used or len(edges) != len(row["nodes"])-1:
                row["result"] = "solape de aristas"
                continue
            print(key, row["id"], row["surface"], row["distance_m"], row["density"], flush=True)
            try:
                row["height"] = acquire(row, source, offline)
            except elevation.NoHeight as err:
                row["result"] = str(err)
                print("  -", err, flush=True)
                continue
            row["result"] = "seleccionada"
            chosen.append(row)
            used.update(edges)
            count -= 1
            print("  +", round(row["height"]["relief_m"], 1), flush=True)
        return count

    vacant = 0
    for surface_name, total, long_count in QUOTAS[key]:
        missing = fill(surface_name, long_count, 8000)
        vacant += fill(surface_name, total-long_count+missing, 3000)
    fill(None, vacant, 3000)
    return chosen


def prepare(key, offline=False):
    data = fetch(key, offline)
    rows = rank(list(candidates(key, data)))
    print(key, len(rows), collections.Counter(r["surface"] for r in rows), flush=True)
    chosen = choose(key, rows, offline)
    audit = [[r["id"], r["surface"], r["distance_m"], r["density"], r.get("result", "cupo")]
             for r in rows]
    return dict(box=key, ways=len(data["elements"]), audit=audit, chosen=chosen)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("boxes", nargs="+", choices=BOXES)
    parser.add_argument("--offline", action="store_true", help="usar solo respuestas de la caché")
    args = parser.parse_args()
    for key in args.boxes:
        result = prepare(key, args.offline)
        path = CACHE / (key+".json")
        path.write_text(json.dumps(result, ensure_ascii=False, allow_nan=False), encoding="utf-8")
        print(key, len(result["chosen"]), sum(r["distance_m"] for r in result["chosen"]), flush=True)


if __name__ == "__main__":
    main()
