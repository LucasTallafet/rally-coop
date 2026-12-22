"""Perfil de ritmo v1. Construcción y lectura estricta sin red ni E/S de archivos."""
from bisect import bisect_right
from collections import defaultdict
import math
import re

import analyze
import vertical

SURFACES = ("all", "asphalt", "gravel", "dirt")
PERSONALITIES = ("technical", "mixed", "fast")
VERTICAL = ("grade", "grade_abs", "vertical_radius_convex_m", "vertical_radius_concave_m")
LIMITS = {"grade_abs_p99", "grade_abs_p99_source", "vertical_radius_convex_p1_m",
          "vertical_radius_concave_p1_m", "vertical_stages", "plan_separation_min_m",
          "plan_separation_p5_m", "plan_separation_stages"}
GAPS = [0, 5, 10, 20, 40, 60, 80, 120, 160, 250, 400, 600, 1000]
RADII = [0, 10, 15, 20, 25, 30, 40, 50, 60, 80, 100, 150, 200, 300, 500, 1000]
VERTICAL_RADII = [0, 25, 50, 75, 100, 125, 150, 200, 250, 300, 400, 600, 800, 1000, 1500, 2000, 3000, 5000]
ANGLE_EDGES = [12, 20, 30, 45, 60, 90, 120, 150, 180, 210, 270]
GRADE_EDGES = [0, .01, .02, .03, .04, .05, .06, .07, .08, .09, .10, .12, .14, .16, .18, .20, .25, .30, .40, .50]
EDGES = {
    "turn_angle_deg": ANGLE_EDGES,
    "turn_radius_min_m": RADII,
    "curve_gap_m": GAPS,
    "curves_per_km": [0, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 14, 16],
    "pair_pattern": [0, 1, 2],
    "pair_same_gap_m": GAPS[4:],
    "pair_opposite_gap_m": GAPS,
    "trio_pattern": [0, 1, 2, 3, 4],
    "grade": [-x for x in GRADE_EDGES[:0:-1]]+GRADE_EDGES,
    "grade_abs": GRADE_EDGES,
    "vertical_radius_convex_m": VERTICAL_RADII,
    "vertical_radius_concave_m": VERTICAL_RADII,
}
for left in "os":
    for right in "os":
        for index, sense in enumerate((left, right), 1):
            EDGES[f"trio_{left}{right}_gap{index}_m"] = GAPS[4:] if sense == "s" else GAPS
for floor in (12, 45, 90, 150):
    EDGES[f"turn_radius_from_{floor}_m"] = RADII


def samples(rows):
    """Los pares y tríos se forman dentro de cada traza. Se conserva el vínculo giro-radio."""
    values = defaultdict(list)
    for row in rows:
        changes = row["changes"]
        values["curves_per_km"].append(row["curves_per_km"])
        for c in changes:
            angle = abs(c["angle_deg"])
            values["turn_angle_deg"].append(angle)
            if row["spacing"]["valid"]:
                values["turn_radius_min_m"].append(c["radius_min_m"])
                floor = max(x for x in (12, 45, 90, 150) if angle >= x)
                values[f"turn_radius_from_{floor}_m"].append(c["radius_min_m"])
        pairs, trios = analyze.sequences(changes)
        for p in pairs:
            values["curve_gap_m"].append(p["gap_m"])
            values["pair_pattern"].append(int(p["same"]))
            key = "pair_same_gap_m" if p["same"] else "pair_opposite_gap_m"
            values[key].append(p["gap_m"])
        for t in trios:
            first, second = t["first_same"], t["second_same"]
            key = ("s" if first else "o")+("s" if second else "o")
            values["trio_pattern"].append(2*int(first)+int(second))
            values[f"trio_{key}_gap1_m"].append(t["first_m"])
            values[f"trio_{key}_gap2_m"].append(t["second_m"])
    return values


def heights(rows):
    grades = [v/1e6 for r in rows for v in r["grade_ppm"]]
    return {"grade": grades, "grade_abs": list(map(abs, grades)),
            **{f"vertical_radius_{k}_m": [v for r in rows for _, v in r[k]]
               for k in ("convex", "concave")}}


def histogram(items, initial):
    """Clases [a,b). Acumula clases adyacentes hasta tener cinco y une la cola escasa."""
    if not items:
        return None
    if not all(math.isfinite(x) for x in items):
        raise ValueError("valor no finito")
    edges = list(initial)
    # La pendiente firmada puede tener cola negativa fuera del rango previsto.
    if initial[0] < 0 and min(items) < edges[0]:
        edges[0] = math.floor(min(items)*100)/100
    if max(items) >= edges[-1]:
        edges.append(math.floor(max(items))+1)
    counts = [0]*(len(edges)-1)
    excluded = 0
    for value in items:
        i = bisect_right(edges, value)-1
        if i < 0:
            excluded += 1
        else:
            counts[i] += 1
    n = sum(counts)
    if n < 5:
        return None
    bounds, bins, acc = [edges[0]], [], 0
    for stop, count in zip(edges[1:], counts):
        acc += count
        if acc >= 5:
            bounds.append(stop)
            bins.append(acc)
            acc = 0
    bins[-1] += acc
    bounds[-1] = edges[-1]
    return dict(n=n, edges=bounds, counts=bins, excluded=excluded)


def source_stats(rows):
    out = {}
    for source in sorted({r["height_source"] for r in rows}):
        part = [r for r in rows if r["height_source"] == source]
        z = heights(part)
        out[source] = dict(stages=len(part), resolution_m=part[0]["resolution_m"],
                           step_m=part[0]["height_step_m"], sigma_m=part[0]["sigma_m"],
                           grade_abs_p99=vertical.quantile(z["grade_abs"], .99),
                           vertical_radius_convex_p1_m=vertical.quantile(z["vertical_radius_convex_m"], .01),
                           vertical_radius_concave_p1_m=vertical.quantile(z["vertical_radius_concave_m"], .01),
                           histograms={key:histogram(values, EDGES[key]) for key, values in z.items()})
    return out


def limits(rows, sources, best):
    distances = [r["plan_separation"]["distance_m"] for r in rows]
    # Todas las bases son múltiplos de 2,5 m. Ponderar por longitud evita que un km de
    # MDT05 (400 pendientes) pese cinco veces más que un km de EU-DEM (80 pendientes).
    grades = [abs(g)/1e6 for r in rows for g in r["grade_ppm"]
              for _ in range(round(r["height_step_m"]/2.5))]
    result = dict(plan_separation_min_m=min(distances),
                  plan_separation_p5_m=vertical.quantile(distances, .05),
                  plan_separation_stages=len(rows), vertical_stages=0)
    if grades:
        result.update(grade_abs_p99=vertical.quantile(grades, .99),
                      grade_abs_p99_source="+".join(sorted(sources)))
    if best:
        result["vertical_stages"] = sources[best]["stages"]
        for key in ("vertical_radius_convex_p1_m", "vertical_radius_concave_p1_m"):
            if sources[best][key] is not None:
                result[key] = sources[best][key]
    return result


def describe(rows):
    if not rows:
        return {"stages": 0, "km": 0}
    changes = [c for r in rows for c in r["changes"]]
    return dict(stages=len(rows), km=round(sum(r["length_m"] for r in rows)/1000, 6),
                density_median=vertical.quantile([r["curves_per_km"] for r in rows], .5),
                angle_median=vertical.quantile([abs(c["angle_deg"]) for c in changes], .5),
                radius_median=vertical.quantile([c["radius_min_m"] for r in rows if r["spacing"]["valid"]
                                                 for c in r["changes"]], .5),
                turns=len(changes), hairpins=sum(abs(c["angle_deg"]) >= 150 for c in changes),
                grade_abs_p99=vertical.quantile([abs(v)/1e6 for r in rows for v in r["grade_ppm"]
                                                for _ in range(round(r["height_step_m"]/2.5))], .99))


def aggregate(rows, checks):
    mountain = [r for r in rows if r["mountain"]]
    north = [r for r in rows if not r["mountain"]]
    if not mountain:
        raise ValueError("sin carreteras de montaña")
    sources = source_stats(mountain)
    good = [c for c in checks if c["passed"] and c["source"] in sources]
    best = min(good, key=lambda c: c["resolution_m"])["source"] if good else None
    profiles, skipped = [], []

    def group(part, prefix, surface):
        data = samples(part)
        eligible = [r for r in part if r["height_source"] == best]
        if eligible and prefix != "finland_":
            data.update(heights(eligible))
        for key in EDGES:
            if key not in data:
                continue
            h = histogram(data[key], EDGES[key])
            if not h:
                skipped.append(dict(name=prefix+key, surface=surface, cases=len(data[key])))
                continue
            h.update(name=prefix+key, surface=surface)
            if key in VERTICAL:
                h.update(source=best, resolution_m=sources[best]["resolution_m"], stages=len(eligible))
            profiles.append(h)

    for surface in SURFACES:
        group([r for r in mountain if surface == "all" or r["surface"] == surface], "", surface)
    groups = {k:[r for r in mountain if r["personality"] == k] for k in PERSONALITIES}
    summary = {k:describe(v) for k, v in groups.items()}
    # Exigir contraste en otra magnitud además de la que define la categoría.
    angles = [d["angle_median"] for d in summary.values() if d["stages"] >= 5 and d["angle_median"]]
    separate = len(angles) >= 2 and max(angles) >= 1.20*min(angles)
    if separate:
        for key, part in groups.items():
            group(part, key+"_", "all")
    if north:
        for surface in SURFACES[1:]:
            group([r for r in north if r["surface"] == surface], "finland_", surface)
    return dict(format=1, environment="mountain", stages=len(mountain), km=describe(mountain)["km"],
                population=describe(rows), mountain=describe(mountain), finland=describe(north),
                surfaces={s:describe([r for r in mountain if r["surface"] == s])
                          for s in ("asphalt", "gravel", "dirt", "unknown")},
                canary=describe([r for r in mountain if r["box"] == "canary"]),
                rest=describe([r for r in mountain if r["box"] != "canary"]),
                personalities=summary, separate=separate, best=best, sources=sources,
                finland_sources=source_stats(north), limits=limits(mountain, sources, best),
                histograms=profiles, skipped=skipped)


def render(result):
    lines = [
        "# © colaboradores de OpenStreetMap (ODbL), https://www.openstreetmap.org/copyright",
        "# Obra derivada de MDT05 (WCS 18-12-2026), CC BY 4.0 scne.es, IGN/CNIG.",
        "# EU-DEM modificado, Copernicus / EEA, vía OpenTopoData.",
        "# Estadísticas del banco de Rally Coop. Fuentes, condiciones y bases en informe.md.",
        "# stages, km, all y limits son de montaña. finland_ va aparte.",
        "# El analizador omite giros <12° y une curvas del mismo sentido a <=40 m.",
        "# Se excluyen valores bajo la primera arista por esos suelos, ajenos a la carretera.",
        "# El radio en planta de la horquilla sintética sale ×1,4–1,6.",
        "# Las distancias de eje a eje tienen ruido OSM de ±2 m. |Δs| > 50 m.",
        "# grade en m/m. Su p99 en limits pondera por longitud todas las fuentes de montaña.",
        "# Pares o=contraria (0), s=misma (1). Tríos oo=0, os=1, so=2, ss=3.",
        "# turn_radius_from_ agrupa por giro [12,45), [45,90), [90,150), [150,+inf).",
        "format = 1", "environment = mountain", f"stages = {result['stages']}",
        f"km = {result['km']:.6f}", "", "[limits]"]
    for k, v in result["limits"].items():
        value = f"{v:.9f}" if isinstance(v, float) else str(v)
        lines.append(f"{k} = {value}")
    for h in result["histograms"]:
        lines += ["", f"[histogram {h['name']}]", f"surface = {h['surface']}", f"n = {h['n']}"]
        if "source" in h:
            lines += [f"{k} = {h[k]}" for k in ("source", "resolution_m", "stages")]
        if h["excluded"]:
            lines.append(f"# Por debajo del umbral del analizador se excluyen {h['excluded']} casos.")
        lines.append("edges = "+" ".join(map(str, h["edges"])))
        lines.append("p = "+" ".join(f"{n/h['n']:.12f}" for n in h["counts"]))
    return "\n".join(lines)+"\n"


def parse(text):
    """Lector v1 para las pruebas de contrato y comprobación previa a la escritura."""
    header, limits_section, sections = {}, None, []
    current = header
    for line_no, line in enumerate(text.splitlines(), 1):
        line = line.partition("#")[0].strip()
        if not line:
            continue
        if line == "[limits]" and limits_section is None:
            current = limits_section = {}
        elif match := re.fullmatch(r"\[histogram ([a-z0-9_]+)\]", line):
            current = {}
            sections.append((match[1], current))
        else:
            key, eq, value = (piece.strip() for piece in line.partition("="))
            if not eq or not value or key in current or not re.fullmatch("[a-z0-9_]+", key):
                raise ValueError(f"línea {line_no} no válida o duplicada")
            current[key] = value

    def number(x):
        value = float(x)
        if not math.isfinite(value):
            raise ValueError("valor no finito")
        return value

    if (header.keys() != {"format", "environment", "stages", "km"} or header["format"] != "1"
            or header["environment"] != "mountain" or int(header["stages"]) <= 0
            or number(header["km"]) <= 0):
        raise ValueError("cabecera no válida")
    if limits_section is None or limits_section.keys()-LIMITS:
        raise ValueError("sección limits ausente o con clave desconocida")
    for k, v in limits_section.items():
        if k == "grade_abs_p99_source":
            if set(v.split("+"))-vertical.VPARAMS.keys():
                raise ValueError("fuente desconocida")
        elif k.endswith("stages"):
            if not 0 <= int(v) <= int(header["stages"]):
                raise ValueError("número de tramos no válido")
        elif number(v) < 0:
            raise ValueError("límite negativo")
    if not sections:
        raise ValueError("sin distribuciones")
    seen = set()
    for name, h in sections:
        key = name
        for prefix in (*PERSONALITIES, "finland"):
            if name.startswith(prefix+"_"):
                key = name[len(prefix)+1:]
                break
        if key not in EDGES:
            raise ValueError(f"histograma desconocido {name}")
        required = {"surface", "n", "edges", "p"}
        if key in VERTICAL:
            required.update(("source", "resolution_m", "stages"))
        if h.keys() != required:
            raise ValueError(f"faltan o sobran claves en {name}")
        if key in VERTICAL:
            if (h["source"] not in vertical.VPARAMS or number(h["resolution_m"]) <= 0
                    or not 1 <= int(h["stages"]) <= int(header["stages"])):
                raise ValueError("base vertical no válida")
        pair = (name, h["surface"])
        if h["surface"] not in SURFACES or pair in seen:
            raise ValueError("superficie no válida o histograma duplicado")
        seen.add(pair)
        n = int(h["n"])
        edges = list(map(number, h["edges"].split()))
        probs = list(map(number, h["p"].split()))
        if n < 5 or len(probs) != len(edges)-1 or not probs:
            raise ValueError("número de casos o de clases no válido")
        if any(a >= b for a, b in zip(edges, edges[1:])):
            raise ValueError("aristas desordenadas")
        if EDGES[key][0] >= 0 and edges[0] != EDGES[key][0]:
            raise ValueError("arista inferior incorrecta")
        if abs(sum(probs)-1) > 1e-6:
            raise ValueError("la suma de probabilidades no es 1")
        for p in probs:
            if not 0 <= p <= 1 or (p and p*n < 5-1e-6):
                raise ValueError("clase con pocos casos o probabilidad fuera de rango")
    return header, limits_section, sections
