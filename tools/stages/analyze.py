"""Analizador reducido de tramos reales: curvas por kilómetro, radios, rectas y pendientes.

    python analyze.py trazo1.gpx trazo2.geojson --out salida/

Escribe un JSON por tramo (<nombre>.json), la lista de cambios de dirección de cada tramo
(dentro del JSON y en <nombre>.cambios.csv, el guion para escribir un .stage a mano) y un
informe en Markdown que compara los tramos. Solo biblioteca estándar y sin red.

Qué NO da, porque los datos abiertos no tienen esa precisión: la irregularidad (centímetros),
el ancho ni el peralte. Esos valores salen de docs/01 §7.3 y de la prueba de Lucas.

Cambio de dirección: el mismo criterio que src/game/direction_changes.h. Un tramo de curvatura
de un solo signo con 5° o más de giro; dos curvas del mismo sentido con una recta en medio son
dos cambios; una clotoide de inflexión da dos, uno a cada lado de donde la curvatura pasa por 0.
En datos medidos hay ruido, así que el «signo» se decide con una histéresis (ver PARAMS).
"""

import argparse
import csv
import json
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import geo  # noqa: E402

MIN_ANGLE_DEG = 5.0  # = kDirectionChangeMinAngle del juego
HAIRPIN_DEG = 150.0

# Perfiles de parámetros. step = paso del remuestreo (m); sigma = suavizado gaussiano de las
# posiciones y de la curvatura (m); k_on / k_off = histéresis de curvatura (1/m): un cambio
# se abre donde |kappa| supera k_on y se extiende hasta k_off (o hasta el cambio de signo);
# merge_gap = dos cambios del mismo signo con menos de esta recta entre ellos se unen (m).
PARAMS = {
    # Puntos sin ruido (un .stage convertido): sin suavizado, umbral del juego (1e-9) casi.
    "clean": dict(step=1.0, sigma=0.0, k_sigma=0.0, k_on=1 / 2000.0, k_off=1 / 4000.0,
                  merge_gap=0.0, noise_floor_deg=MIN_ANGLE_DEG, k_tail=1e-4, plateau_m=0.0, ele_sigma=0.0),
    # Trazados de mapa (OSM, GPX): puntos cada 10-20 m con ruido de metros. Valores medidos
    # con el caso sintético (test_stages.py, `measure`).
    "map": dict(step=5.0, sigma=14.0, k_sigma=5.0, k_on=1 / 350.0, k_off=1 / 800.0,
                merge_gap=40.0, noise_floor_deg=12.0, k_tail=0.0, plateau_m=40.0, ele_sigma=100.0),
}


def headings_and_curvature(xy, step, k_sigma):
    """Rumbo desenrollado (rad, horario desde el norte) y curvatura (1/m, + derecha)."""
    n = len(xy)
    theta = []
    prev = None
    for i in range(n):
        a = xy[max(i - 1, 0)]
        b = xy[min(i + 1, n - 1)]
        t = math.atan2(b[0] - a[0], b[1] - a[1])
        if prev is not None:
            while t - prev > math.pi:
                t -= 2 * math.pi
            while t - prev < -math.pi:
                t += 2 * math.pi
        theta.append(t)
        prev = t
    kappa = []
    for i in range(n):
        a = max(i - 1, 0)
        b = min(i + 1, n - 1)
        kappa.append((theta[b] - theta[a]) / ((b - a) * step) if b > a else 0.0)
    if k_sigma > 0:
        kappa = geo.smooth(kappa, k_sigma, step)
    return theta, kappa


def find_changes(s, kappa, theta, p):
    """Cambios de dirección: lista de dicts con s_start, s_end, angle (rad, + derecha) y
    radius_min (m)."""
    n = len(s)
    k_on, k_off = p["k_on"], p["k_off"]
    sign = [0] * n
    for i in range(n):
        if kappa[i] > k_off:
            sign[i] = 1
        elif kappa[i] < -k_off:
            sign[i] = -1
    # Núcleos: tramos contiguos del mismo signo (por encima de k_off) con algún |kappa| >= k_on.
    runs = []
    i = 0
    while i < n:
        if sign[i] == 0:
            i += 1
            continue
        j = i
        while j + 1 < n and sign[j + 1] == sign[i]:
            j += 1
        if max(abs(kappa[m]) for m in range(i, j + 1)) >= k_on:
            runs.append([i, j, sign[i]])
        i = j + 1
    # Se extienden hasta el paso por 0 de la curvatura: toman las colas de las clotoides.
    for run in runs:
        a, b, sg = run
        while a > 0 and kappa[a - 1] * sg > p["k_tail"]:
            a -= 1
        while b < n - 1 and kappa[b + 1] * sg > p["k_tail"]:
            b += 1
        run[0], run[1] = a, b
    # Con ruido, el signo de la curvatura baila en las rectas y salen cambios pequeños que no
    # existen: los de menos de min_angle (el 5° del juego en puntos limpios; más en un mapa) se
    # descartan antes de unir. Luego se unen los del mismo signo con una recta de menos de
    # merge_gap entre ellos (las colas se extendieron hasta kappa = 0 y pueden tocarse).
    min_angle = math.radians(max(p["noise_floor_deg"], MIN_ANGLE_DEG))
    runs = [r for r in runs if abs(theta[r[1]] - theta[r[0]]) >= min_angle]
    merged = []
    for run in runs:
        if merged:
            last = merged[-1]
            if run[2] == last[2] and s[run[0]] - s[last[1]] <= p["merge_gap"]:
                last[1] = max(last[1], run[1])
                continue
            if run[0] <= last[1]:
                run[0] = last[1] + 1
        merged.append(run)
    out = []
    win = int(round(p["plateau_m"] / (s[1] - s[0]))) if p["plateau_m"] > 0 else 0
    for idx, (a, b, sg) in enumerate(merged):
        theta_a, theta_b = theta[a], theta[b]
        if win >= 3:
            # El rumbo antes y después del cambio es una meseta (recta): se promedia en una
            # ventana que no entre en el cambio vecino, y así el ruido de los extremos no
            # mueve el ángulo.
            lo = merged[idx - 1][1] + 1 if idx > 0 else 0
            hi = merged[idx + 1][0] - 1 if idx + 1 < len(merged) else n - 1
            pre = range(max(lo, a - win), a + 1)
            post = range(b, min(hi, b + win) + 1)
            if len(pre) >= 3:
                theta_a = sum(theta[m] for m in pre) / len(pre)
            if len(post) >= 3:
                theta_b = sum(theta[m] for m in post) / len(post)
        angle = theta_b - theta_a
        if abs(angle) < min_angle:
            continue
        ks = sorted(abs(kappa[m]) for m in range(a, b + 1))
        k_peak = ks[int(0.9 * (len(ks) - 1))]
        core = [k for k in ks if k >= 0.75 * k_peak]
        k_core = sum(core) / len(core) if core else k_peak
        out.append({
            "s_start": s[a],
            "s_end": s[b],
            "angle": angle,
            "radius_min": 1.0 / k_core if k_core > 0 else float("inf"),
        })
    return out


def distribution(values):
    """n, mínimo, p10, mediana, p90, máximo y media; None si no hay valores."""
    if not values:
        return None
    v = sorted(values)

    def pct(q):
        pos = q * (len(v) - 1)
        lo = int(math.floor(pos))
        hi = min(lo + 1, len(v) - 1)
        return v[lo] + (v[hi] - v[lo]) * (pos - lo)

    return {
        "n": len(v),
        "min": v[0],
        "p10": pct(0.10),
        "median": pct(0.50),
        "p90": pct(0.90),
        "max": v[-1],
        "mean": sum(v) / len(v),
    }


def slope_stats(s, ele, step, p):
    """Pendiente (%) cada `step` m con la altura suavizada, y desnivel acumulado."""
    z = geo.smooth(ele, p["ele_sigma"], step) if p["ele_sigma"] > 0 else list(ele)
    slopes = []
    ascent = descent = 0.0
    for i in range(1, len(z)):
        dz = z[i] - z[i - 1]
        slopes.append(100.0 * dz / (s[i] - s[i - 1]))
        if dz > 0:
            ascent += dz
        else:
            descent -= dz
    return {
        "slope_percent": distribution([abs(x) for x in slopes]),
        "slope_signed_percent": distribution(slopes),
        "ascent_m": ascent,
        "descent_m": descent,
        "height_min_m": min(z),
        "height_max_m": max(z),
    }


def analyze(xy, ele, params, name="tramo"):
    """Análisis de un trazado ya proyectado. `ele` puede ser None."""
    p = dict(params)
    rxy, rele, s = geo.resample(xy, ele, p["step"])
    sxy = geo.smooth_xy(rxy, p["sigma"], p["step"])
    theta, kappa = headings_and_curvature(sxy, p["step"], p["k_sigma"])
    changes = find_changes(s, kappa, theta, p)
    length = s[-1]
    km = length / 1000.0
    deg = math.degrees
    straights = []
    prev_end = 0.0
    for c in changes:
        straights.append(c["s_start"] - prev_end)
        prev_end = c["s_end"]
    straights.append(length - prev_end)
    entries = [{
        "s_start": round(c["s_start"], 1),
        "s_end": round(c["s_end"], 1),
        "angle_deg": round(deg(c["angle"]), 1),
        "direction": "derecha" if c["angle"] > 0 else "izquierda",
        "radius_min_m": round(c["radius_min"], 1),
        "length_m": round(c["s_end"] - c["s_start"], 1),
    } for c in changes]
    res = {
        "name": name,
        "length_m": round(length, 1),
        "input_points": len(xy),
        "params": p,
        "direction_changes": len(changes),
        "direction_changes_per_km": round(len(changes) / km, 2) if km > 0 else None,
        "hairpins": sum(1 for c in changes if abs(deg(c["angle"])) >= HAIRPIN_DEG),
        "radius_min_m": distribution([c["radius_min"] for c in changes]),
        "angle_deg": distribution([abs(deg(c["angle"])) for c in changes]),
        "change_length_m": distribution([c["s_end"] - c["s_start"] for c in changes]),
        "straights_m": distribution(straights),
        "share_straight": round(sum(straights) / length, 3) if length > 0 else None,
        "changes": entries,
    }
    res["pairs"], res["triples"] = sequences(entries)
    if rele is not None:
        res["height"] = slope_stats(s, rele, p["step"], p)
    return res


def sequences(changes):
    """Rectas interiores y transiciones, en el orden de la marcha, sin cruzar metas."""
    pairs = []
    for a, b in zip(changes, changes[1:]):
        gap = b["s_start"] - a["s_end"]
        if gap < 0:
            raise ValueError("cambios solapados")
        pairs.append(dict(same=a["direction"] == b["direction"], gap_m=round(gap, 3)))
    triples = [dict(first_same=a["same"], second_same=b["same"],
                    first_m=a["gap_m"], second_m=b["gap_m"])
               for a, b in zip(pairs, pairs[1:])]
    return pairs, triples


def node_spacing(node_s, changes):
    """Distancia en s de los nodos originales. Asigna cada cuerda por su punto medio."""
    steps = []
    i = 0
    for a, b in zip(node_s, node_s[1:]):
        mid = (a+b)/2
        while i < len(changes) and changes[i]["s_end"] < mid:
            i += 1
        if i < len(changes) and changes[i]["s_start"] <= mid:
            steps.append(b-a)
    return distribution(steps)


def plan_separation(xy, s):
    """Mínimo continuo en dos cuerdas de la polilínea, con |Δs| > 50 m.

    La desigualdad abierta puede tener ínfimo sin mínimo. Reservamos 1 mm en s.
    Un árbol de cajas descarta intervalos por longitud de arco o cota de distancia.
    """
    apart = 50.001
    if len(xy) != len(s) or len(s) < 2 or s[-1]-s[0] < apart:
        raise ValueError("eje insuficiente para medir la separación")

    def tree(lo, hi):
        if hi-lo == 1:
            (x0, y0), (x1, y1) = xy[lo], xy[hi]
            return lo, hi, min(x0, x1), min(y0, y1), max(x0, x1), max(y0, y1), ()
        mid = (lo+hi)//2
        a, b = tree(lo, mid), tree(mid, hi)
        return (lo, hi, min(a[2], b[2]), min(a[3], b[3]),
                max(a[4], b[4]), max(a[5], b[5]), (a, b))

    def search(a, b):
        nonlocal best
        if s[b[1]]-s[a[0]] < apart:
            return
        dx = max(0, a[2]-b[4], b[2]-a[4])
        dy = max(0, a[3]-b[5], b[3]-a[5])
        if dx*dx+dy*dy >= best[0]:
            return
        if a[6] or b[6]:
            if a[1]-a[0] >= b[1]-b[0]:
                for child in a[6]:
                    search(child, b)
            else:
                for child in reversed(b[6]):
                    search(a, child)
            return
        i, j = a[0], b[0]
        u0, u1, v0, v1 = s[i], s[i+1], s[j], s[j+1]
        ax, ay = xy[i]
        bx, by = xy[j]
        ux, uy = (xy[i+1][0]-ax)/(u1-u0), (xy[i+1][1]-ay)/(u1-u0)
        vx, vy = (xy[j+1][0]-bx)/(v1-v0), (xy[j+1][1]-by)/(v1-v0)
        rx, ry = ax-bx, ay-by

        # Función convexa ||P(u)-Q(v)||² sobre un rectángulo recortado por v-u >= apart.
        # Solo puede tener mínimo en un cruce interior o en una de las cinco fronteras.
        det = ux*vy-uy*vx
        if abs(det) > 1e-14:
            u = u0+(ry*vx-rx*vy)/det
            v = v0+(ry*ux-rx*uy)/det
            if u0 <= u <= u1 and v0 <= v <= v1 and v-u >= apart:
                best = (0., u, v)
                return

        def boundary(u, v, du, dv, length):
            nonlocal best
            if length < 0:
                return
            x = rx+(u-u0)*ux-(v-v0)*vx
            y = ry+(u-u0)*uy-(v-v0)*vy
            dx, dy = du*ux-dv*vx, du*uy-dv*vy
            d2 = dx*dx+dy*dy
            t = min(length, max(0., -(x*dx+y*dy)/d2)) if d2 else 0.
            dist = (x+t*dx)**2 + (y+t*dy)**2
            if dist < best[0]:
                best = (dist, u+t*du, v+t*dv)

        for u in (u0, u1):
            v = max(v0, u+apart)
            boundary(u, v, 0, 1, v1-v)
        for v in (v0, v1):
            boundary(u0, v, 1, 0, min(u1, v-apart)-u0)
        u = max(u0, v0-apart)
        boundary(u, u+apart, 1, 1, min(u1, v1-apart)-u)

    best = math.inf, None, None
    root = tree(0, len(xy)-1)
    search(root, root)
    return dict(distance_m=round(math.sqrt(best[0]), 5),
                s1_m=round(best[1], 5), s2_m=round(best[2], 5))


def vertical_analysis(z, source):
    """Perfil con cotas cada media celda. La admisión en el .pace depende del ensayo A1."""
    from elevation import RESOLUTION
    from vertical import VPARAMS, detect

    slopes, curves = detect(z, source)
    return dict(height_source=source, resolution_m=RESOLUTION[source],
                height_step_m=RESOLUTION[source]/2, sigma_m=VPARAMS[source],
                grade_ppm=[round(g*1e6) for g in slopes],
                convex=[[c["s_m"], c["radius_m"]] for c in curves if c["kind"] == "convex"],
                concave=[[c["s_m"], c["radius_m"]] for c in curves if c["kind"] == "concave"])


def analyze_file(path, params, name=None, height_source=None):
    pts = geo.read_track(path)
    xy, ele = geo.project(pts)
    base = name or os.path.splitext(os.path.basename(path))[0]
    res = analyze(xy, ele, params, base)
    if height_source:
        from elevation import RESOLUTION
        step = RESOLUTION[height_source]/2
        if not ele or any(abs(math.dist(a, b)-step) > .05*step+.02 for a, b in zip(xy, xy[1:])):
            raise ValueError("se requieren cotas a media celda de la fuente, como las de download.py")
        res["vertical"] = vertical_analysis(ele, height_source)
    res["source_file"] = os.path.basename(path)
    return res


def _f(d, key, fmt="{:.0f}"):
    return "-" if d is None else fmt.format(d[key])


def report_markdown(results, notes=""):
    lines = ["# Informe del analizador de tramos", ""]
    lines.append(
        "Cifras sacadas de trazados abiertos (precisión de metros en planta; de decenas de "
        "metros en altura). **No dan irregularidad, ancho ni peralte**: esos valores salen "
        "de `docs/01` §7.3 y de la prueba. Cambio de dirección: tramo de curvatura de un "
        "solo signo con 5° o más (el criterio de `src/game/direction_changes.h`)."
    )
    lines.append("")
    lines.append("| Tramo | Long. (km) | Cambios | Cambios/km | Horquillas | Radio mín. mediana (m) "
                 "| Radio mín. p10 (m) | Ángulo mediana (°) | Recta mediana (m) | Recta p90 (m) "
                 "| Pendiente mediana (%) | Pendiente p90 (%) | Desnivel + / - (m) |")
    lines.append("|" + " --- |" * 13)
    for r in results:
        h = r.get("height")
        slope_med = _f(h["slope_percent"], "median", "{:.1f}") if h else "-"
        slope_p90 = _f(h["slope_percent"], "p90", "{:.1f}") if h else "-"
        gain = f"{h['ascent_m']:.0f} / {h['descent_m']:.0f}" if h else "-"
        lines.append(
            f"| {r['name']} | {r['length_m'] / 1000:.2f} | {r['direction_changes']} "
            f"| {r['direction_changes_per_km']} | {r['hairpins']} "
            f"| {_f(r['radius_min_m'], 'median')} | {_f(r['radius_min_m'], 'p10')} "
            f"| {_f(r['angle_deg'], 'median')} | {_f(r['straights_m'], 'median')} "
            f"| {_f(r['straights_m'], 'p90')} | {slope_med} | {slope_p90} | {gain} |"
        )
    lines.append("")
    if notes:
        lines.append(notes)
        lines.append("")
    lines.append("## Parámetros del análisis")
    lines.append("")
    for r in results:
        p = r["params"]
        lines.append(
            f"- {r['name']}: paso {p['step']} m, suavizado {p['sigma']} m, histéresis de "
            f"curvatura 1/{1 / p['k_on']:.0f} a 1/{1 / p['k_off']:.0f}, unión de rectas "
            f"menores de {p['merge_gap']} m, {r['input_points']} puntos de entrada."
        )
    lines.append("")
    lines.append("## Atribución")
    lines.append("")
    lines.append(
        "Los trazados descargados con `download.py` vienen de OpenStreetMap "
        "(© colaboradores de OpenStreetMap, licencia ODbL, https://www.openstreetmap.org/copyright). "
        "El JSON registra la fuente de las cotas declaradas con --height-source. Las cotas sin "
        "declarar requieren comprobar la procedencia del fichero original."
    )
    lines.append("")
    sources = {r["vertical"]["height_source"] for r in results if "vertical" in r}
    if "mdt05" in sources:
        lines.append("Obra derivada de MDT05, servicio WCS del IGN/CNIG. CC BY 4.0 scne.es.")
    if "eudem25m" in sources:
        lines.append("EU-DEM modificado, Copernicus / EEA, vía OpenTopoData.")
    if "openmeteo" in sources:
        lines.append("Open-Meteo, Copernicus DEM GLO-90. CC BY 4.0.")
    return "\n".join(lines)


def write_outputs(results, out_dir, notes=""):
    os.makedirs(out_dir, exist_ok=True)
    for r in results:
        with open(os.path.join(out_dir, r["name"] + ".json"), "w", encoding="utf-8") as f:
            json.dump(r, f, ensure_ascii=False, indent=2)
        with open(os.path.join(out_dir, r["name"] + ".cambios.csv"), "w", encoding="utf-8",
                  newline="") as f:
            w = csv.writer(f)
            w.writerow(["s_start_m", "s_end_m", "angle_deg", "direction", "radius_min_m"])
            for c in r["changes"]:
                w.writerow([c["s_start"], c["s_end"], c["angle_deg"], c["direction"],
                            c["radius_min_m"]])
    with open(os.path.join(out_dir, "informe.md"), "w", encoding="utf-8") as f:
        f.write(report_markdown(results, notes))


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("tracks", nargs="+", help="trazados .gpx o .geojson")
    ap.add_argument("--out", required=True, help="carpeta de salida")
    ap.add_argument("--profile", choices=sorted(PARAMS), default="map")
    ap.add_argument("--height-source", choices=("mdt05", "eudem25m", "openmeteo"),
                    help="fuente de cotas ya muestreadas cada media celda")
    ap.add_argument("--step", type=float)
    ap.add_argument("--sigma", type=float)
    args = ap.parse_args(argv)
    params = dict(PARAMS[args.profile])
    if args.step:
        params["step"] = args.step
    if args.sigma is not None:
        params["sigma"] = args.sigma
        params["k_sigma"] = args.sigma
    results = [analyze_file(t, params, height_source=args.height_source) for t in args.tracks]
    write_outputs(results, args.out)
    for r in results:
        print(f"{r['name']}: {r['length_m'] / 1000:.2f} km, {r['direction_changes']} cambios "
              f"({r['direction_changes_per_km']}/km), {r['hairpins']} horquillas")
    print(f"escrito: {os.path.join(args.out, 'informe.md')}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
