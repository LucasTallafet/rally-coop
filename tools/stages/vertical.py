"""Ensayos y análisis de acuerdos verticales. s y z en metros, pendientes en m/m."""
from bisect import bisect_right
from collections import defaultdict
import math
from pathlib import Path
from statistics import fmean

import elevation
import geo
import stagepath

STAGES = Path(__file__).resolve().parents[2] / "data" / "stages"
# Sigma en metros de la gaussiana de altura. La base de las diferencias es media celda.
VPARAMS = {"mdt05": 3, "eudem25m": 15, "openmeteo": 54}


def quantile(values, q):
    if not values:
        return None
    v = sorted(values)
    i = (len(v)-1)*q
    a = int(i)
    return v[a] + (v[min(a+1, len(v)-1)]-v[a])*(i-a)


def derivatives(z, source):
    step = elevation.RESOLUTION[source]/2
    filtered = geo.smooth(z, VPARAMS[source], step)
    slopes = [(b-a)/step for a, b in zip(filtered, filtered[1:])]
    kappa = [(b-a)/step for a, b in zip(slopes, slopes[1:])]
    return slopes, kappa


def interpolate(s, values, distance):
    i = max(0, min(len(s)-2, bisect_right(s, distance)-1))
    w = (distance-s[i])/(s[i+1]-s[i])
    return values[i]+(values[i+1]-values[i])*w


def simulate(prims, heading, pivots, cell):
    """Malla plana a lo ancho. Cada vértice toma la cota del eje más cercano en planta."""
    xy, s = stagepath.integrate(prims, heading, .5)
    # Una celda tocada por el eje solo puede necesitar los cuatro nodos que la delimitan.
    # El segmento más cercano a cada nodo está a menos de la diagonal de una celda.
    index = defaultdict(list)
    for k, (x, y) in enumerate(xy[:-1]):
        index[math.floor(x/cell), math.floor(y/cell)].append(k)

    def closest_s(i, j):
        x, y = i*cell, j*cell
        best = math.inf, None
        for u in range(i-2, i+2):
            for v in range(j-2, j+2):
                for k in index[u, v]:
                    x0, y0 = xy[k]
                    dx, dy = xy[k+1][0]-x0, xy[k+1][1]-y0
                    a = min(1., max(0., ((x-x0)*dx+(y-y0)*dy)/(dx*dx+dy*dy)))
                    d2 = (x0+a*dx-x)**2 + (y0+a*dy-y)**2
                    best = min(best, (d2, s[k]+(s[k+1]-s[k])*a))
        return best[1]

    refs, samples = set(), []
    xs, ys = zip(*xy)
    step = cell/2
    for k in range(math.floor((s[-1]+1e-8)/step)+1):
        x = interpolate(s, xs, k*step)/cell
        y = interpolate(s, ys, k*step)/cell
        i, j = math.floor(x), math.floor(y)
        weights = [((a, b), (1-abs(x-a))*(1-abs(y-b)))
                   for a in (i, i+1) for b in (j, j+1)]
        samples.append(weights)
        refs.update(key for key, _ in weights)
    ordered = sorted((closest_s(*key), key) for key in refs)
    z = stagepath.profile_heights(pivots, [p for p, _ in ordered])
    grid = {key:h for (_, key), h in zip(ordered, z)}
    return [sum(grid[key]*w for key, w in weights) for weights in samples]


def detect(z, source):
    """Un pico por lóbulo de z'' del mismo signo con cambio de pendiente >= 0,8 puntos."""
    slopes, kappa = derivatives(z, source)
    step = elevation.RESOLUTION[source]/2
    curves = []
    i = 0
    while i < len(kappa):
        crest = kappa[i] < 0
        j = i+1
        while j < len(kappa) and (kappa[j] < 0) == crest:
            j += 1
        if abs(slopes[j]-slopes[i]) >= .008:
            peak = max(range(i, j), key=lambda k: abs(kappa[k]))
            curves.append(dict(s_m=(peak+1)*step, kind="convex" if crest else "concave",
                               radius_m=round(1/abs(kappa[peak]), 4)))
        i = j
    return slopes, curves


def evaluate_source(source):
    """A1. Un máximo del signo correcto en el acuerdo, con margen de media muestra."""
    cell = elevation.RESOLUTION[source]
    observations, profiles = [], []
    for name in ("lazadas", "sierra"):
        text = (STAGES / (name+".stage")).read_text(encoding="utf-8")
        prims, heading, _ = stagepath.parse_stage_plan(text)
        pivots = stagepath.parse_stage_profile(text)
        z = simulate(prims, heading, pivots, cell)
        slopes, curves = detect(z, source)
        profiles.append(dict(stage=name, grade_abs_p99=round(quantile(list(map(abs, slopes)), .99), 7),
                             peaks=len(curves)))
        used = set()
        for s, _, length, g0, g1 in stagepath.vertical_curves(pivots):
            kind = "convex" if g1 < g0 else "concave"
            expected = length/abs(g1-g0)
            matches = [c for c in curves if c["kind"] == kind and c["s_m"] not in used
                       and abs(c["s_m"]-s) <= length/2+cell/4]
            found = min(matches, key=lambda c: c["radius_m"], default=None)
            if found:
                used.add(found["s_m"])
            observations.append(dict(stage=name, s_m=s, kind=kind, length_m=length,
                                     real_m=round(expected, 5), tested=expected <= 300,
                                     measured_m=found["radius_m"] if found else None,
                                     peak_m=found["s_m"] if found else None,
                                     ratio=round(found["radius_m"]/expected, 6) if found else None))
    ratios = [r["ratio"] for r in observations if r["tested"]]
    passed = bool(ratios) and all(q is not None and .5 <= q <= 1.7 for q in ratios)
    return dict(source=source, resolution_m=cell, sigma_m=VPARAMS[source], passed=passed,
                observations=observations, profiles=profiles)


def compare(z_a, source_a, z_b, source_b):
    """A2. Diferencias absolutas a s común. Cada pendiente conserva su propia base."""
    da, db = (elevation.RESOLUTION[name]/2 for name in (source_a, source_b))
    ga, _ = derivatives(z_a, source_a)
    gb, _ = derivatives(z_b, source_b)

    def errors(a, b, offset):
        xa = [(k+offset)*da for k in range(len(a))]
        xb = [(k+offset)*db for k in range(len(b))]
        grid = [s for s in (xb if db >= da else xa)
                if max(xa[0], xb[0]) <= s <= min(xa[-1], xb[-1])]
        delta = [abs(interpolate(xa, a, s)-interpolate(xb, b, s)) for s in grid]
        p95 = quantile(delta, .95)
        return dict(n=len(delta), mean=round(fmean(delta), 7), p95=round(p95, 7),
                    p95_s_m=grid[min(range(len(delta)), key=lambda i: abs(delta[i]-p95))],
                    maximum=round(max(delta), 7), max_s_m=grid[delta.index(max(delta))])

    return dict(sources=[source_a, source_b], height_m=errors(z_a, z_b, 0),
                grade=errors(ga, gb, .5))
