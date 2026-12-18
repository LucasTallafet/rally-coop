"""Convierte una selección en mediciones por carretera. No agrega distribuciones."""
import collections
import hashlib
import json
import math
from pathlib import Path

import analyze
import download
import elevation
import geo
import measure
import roads
import vertical
from sources import CACHE


def read_selection(key):
    return json.loads((CACHE/(key+".json")).read_text(encoding="utf-8"))


def contrast(row, offline):
    """Solo la segunda fuente es opcional. Si falta, se anota y no se interpola el hueco."""
    primary = row["height"]
    if primary["source"] != "mdt05":
        return None
    secondary = "eudem25m"
    pts, s, node_s = elevation.sample_route(row["points"], secondary)
    try:
        z = elevation.route_heights(pts, s, row["points"][-1], node_s[-1],
                                    primary["exclusions"], secondary, offline)
    except elevation.NoHeight as err:
        return {"sources": ["mdt05", secondary], "excluded": str(err)}
    return vertical.compare(primary["z"], "mdt05", z, secondary)


def spacing_check(node_s, changes):
    d = analyze.node_spacing(node_s, changes)
    if not d:
        return {"n": 0, "valid": False}
    result = dict(n=d["n"], median_m=round(d["median"], 4), p90_m=round(d["p90"], 4),
                  valid=True)
    if d["p90"] > 20:
        lo, hi = math.floor(d["median"]*10)/10, math.ceil(d["p90"]*10)/10
        expected, bad, errors, ratios = measure.measure(2, 40, lo, hi)
        result.update(min_m=lo, max_m=hi, bad=bad, seeds=40, valid=bad == 0,
                      max_angle_error_deg=round(max(errors), 3) if bad < 40 else None,
                      radius_ratios=[[round(x, 4) for x in pair] for pair in ratios] if bad < 40 else [],
                      expected=len(expected))
    return result


def personality(density):
    # Incluso con una planta poco densa se puede aplicar sin depender del radio estimado.
    return "technical" if density >= 8 else "fast" if density < 6 else "mixed"


def fingerprint(points):
    order = [f"{p[0]:.7f},{p[1]:.7f}" for p in points]
    return hashlib.sha256("|".join(min(order, order[::-1])).encode("ascii")).hexdigest()


def measure_road(row, a2):
    plan, height = row["plan"], row["height"]
    source, node_s = height["source"], height["node_s"]
    changes = plan["changes"]
    xy, _ = geo.project([(p[0], p[1], None) for p in row["points"]])
    axis, _, s = geo.resample(xy, None, 1.)
    if node_s[-1] > s[-1]+1e-6:
        s.append(node_s[-1])
        axis.append(xy[-1])
    profile = analyze.vertical_analysis(height["z"], source)
    edges = [round(b-a, 4) for a, b in height["exclusions"]]
    result = {k: row[k] for k in ("id", "name", "box", "region", "mountain", "type", "surface",
                                  "surface_tags", "source", "date", "ways", "nodes", "distance_m")}
    result.update(start=row["points"][0], end=row["points"][-1], fingerprint=fingerprint(row["points"]),
                  length_m=round(node_s[-1], 3), curves_per_km=row["density"],
                  personality=personality(row["density"]), official_m=row.get("official_m"),
                  plan_separation=analyze.plan_separation(axis, s),
                  spacing=spacing_check(node_s, changes), changes=changes,
                  relief_m=round(height["relief_m"], 3), comparison=a2,
                  structures_m=[[round(a, 4), round(b, 4)] for a, b in height["exclusions"]],
                  excluded_m=round(sum(edges), 4), longest_m=max(edges, default=0),
                  **profile)
    return result


def measure_all(offline):
    """Ensayos de fuentes primero. El agregado solo usa los resultados de esta etapa."""
    checks = [vertical.evaluate_source(source) for source in vertical.VPARAMS]
    selection = [read_selection(key) for key in roads.BOXES]
    selected = [row for group in selection for row in group.pop("chosen")]
    a2 = {}
    for row in selected:
        a2[row["id"]] = contrast(row, offline)
    results = []
    for row in selected:
        result = measure_road(row, a2[row["id"]])
        print(row["id"], result["spacing"].get("bad", "-"), flush=True)
        results.append(result)
    return dict(a1=checks, selection=selection), results


def local_track(path, key, surface, origin, official_m=None):
    """Entrada del director. Los puntos son el eje completo, no unos pocos controles."""
    path = Path(path)
    route = {}
    if path.suffix.lower() == ".json":
        route = json.loads(path.read_text(encoding="utf-8-sig"))
        points = route["points"]
        if (len(route["segments"]) != len(points)-1 or len(route["nodes"]) != len(points)
                or route.get("repeated")):
            raise ValueError("aristas repetidas o incompletas en la ruta")
    elif path.suffix.lower() == ".gpx":
        points = [p[:2] for p in geo.read_track(path)]
    else:
        points = [download.parse_latlon(line) for line in path.read_text(encoding="utf-8-sig").splitlines()
                  if line.strip() and not line.lstrip().startswith("#")]
    if len(points) < 2:
        raise ValueError("traza vacía")
    if surface != "unknown" and not origin:
        raise ValueError("falta la fuente del firme")
    if official_m is not None and (not (official_m > 0) or not origin
                                   or not origin.startswith(("https://", "http://"))):
        raise ValueError("falta longitud oficial positiva o URL de la edición")
    region = roads.BOXES[key][0]
    if not all(-90 <= lat <= 90 and -180 <= lon <= 180 for lat, lon in points):
        raise ValueError("coordenadas fuera de rango")
    segments = route.get("segments", [])
    tags = [seg["tags"] for seg in segments]
    if surface == "unknown" and tags:
        firms = {roads.surface(t) for t in tags}
        if len(firms) == 1:
            surface = firms.pop()
    distance = sum(download.haversine(a, b) for a, b in zip(points, points[1:]))
    if official_m is not None and abs(distance/official_m-1) > .05+1e-12:
        raise ValueError("difiere más de ±5 % de la longitud oficial")
    if not 3000 <= distance <= 25000:
        raise ValueError("traza local fuera de 3–25 km")
    return dict(id="local-"+fingerprint(points)[:16], name=path.stem, box=key, region=region,
                mountain=key != "finland", surface=surface,
                surface_tags=sorted(set(t.get("surface", "-") for t in tags)),
                type="cronometrado" if official_m else "referencia", official_m=official_m,
                source=origin or route.get("source") or path.name, date=route.get("date"),
                ways=list(dict.fromkeys(seg["way"] for seg in segments)),
                nodes=route.get("nodes", []), points=points,
                flags=[download.structure(t) for t in tags] if tags else [False]*(len(points)-1),
                distance_m=round(distance, 3))


def validate(rows):
    by_region = collections.Counter()
    seen, edges = set(), set()
    for r in rows:
        if r["fingerprint"] in seen:
            raise ValueError(f"{r['id']} duplica una traza")
        seen.add(r["fingerprint"])
        for a, b in zip(r["nodes"], r["nodes"][1:]):
            key = roads.edge(a, b)
            if key in edges:
                raise ValueError(f"{r['id']} solapa una arista OSM")
            edges.add(key)
        if r["type"] == "cronometrado":
            if (not r["official_m"] or abs(r["distance_m"]/r["official_m"]-1) > .05+1e-12
                    or not r["source"].startswith(("http://", "https://"))):
                raise ValueError("cronometrado sin longitud válida o URL")
        if not 3000 <= r["length_m"] <= 25000 or (r["mountain"] and r["relief_m"] < 150):
            raise ValueError(f"{r['id']} fuera de los límites de longitud o desnivel")
        if r["mountain"] != (r["box"] != "finland"):
            raise ValueError("sección de montaña incorrecta")
        if (r["excluded_m"] > r["length_m"]*roads.MAX_EXCLUDED_FRACTION
                or r["longest_m"] > roads.MAX_SINGLE_M):
            raise ValueError("exceso de puentes o túneles en una carretera")
        by_region[r["region"]] += r["length_m"]
    if sum(r["excluded_m"] for r in rows) > sum(by_region.values())*roads.MAX_TOTAL_FRACTION:
        raise ValueError("exceso de puentes o túneles en el banco")
    return by_region
