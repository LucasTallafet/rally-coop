"""Cotas del eje, en metros. Lectura de ventanas del IGN y lotes de OpenTopoData."""
import math
import struct
from bisect import bisect_left
from collections import defaultdict

import geo
import sources

RESOLUTION = {"mdt05": 5, "eudem25m": 25, "openmeteo": 90}


class NoHeight(ValueError):
    """Falta una cota. Una carretera incompleta no entra en el banco."""


def checked(value, nodata=None):
    if value is None or value == nodata or not math.isfinite(value) or value <= -9999:
        raise NoHeight("cota ausente o no válida")
    return float(value)


class Grid:
    """Primera fila al norte. x0 e y0 son las coordenadas del centro suroeste."""

    def __init__(self, x0, y0, dx, dy, rows, nodata=None):
        if not (dx > 0 and dy > 0 and len(rows) >= 2 and len(rows[0]) >= 2):
            raise ValueError("dimensiones de la malla")
        if any(len(r) != len(rows[0]) for r in rows):
            raise ValueError("malla incompleta")
        self.x0, self.y0, self.dx, self.dy = x0, y0, dx, dy
        self.rows, self.nodata = rows, nodata

    def sample(self, lat, lon):
        x, y = (lon-self.x0)/self.dx, (lat-self.y0)/self.dy
        if not (0 <= x <= len(self.rows[0])-1 and 0 <= y <= len(self.rows)-1):
            raise NoHeight("fuera de la malla")
        i = min(int(x), len(self.rows[0])-2)
        j = min(int(y), len(self.rows)-2)
        dx, dy = x-i, y-j
        return sum(weight * checked(self.rows[-1-j-b][i+a], self.nodata)
                   for a, wx in enumerate((1-dx, dx)) for b, wy in enumerate((1-dy, dy))
                   if (weight := wx*wy) > 0)


def ascii_grid(payload):
    """Arc/Info ASCII Grid, incluida la envoltura multipart del WCS 2.0.1."""
    text = payload.decode("ascii", "replace")
    start = text.lower().find("ncols")
    if start < 0:
        raise ValueError("no es un ASCII Grid")
    lines = iter(text[start:].splitlines())
    header = {}
    for line in lines:
        tokens = line.split()
        if not tokens:
            continue
        if tokens[0].lower() not in ("ncols", "nrows", "xllcorner", "yllcorner", "xllcenter",
                                    "yllcenter", "cellsize", "nodata_value"):
            break
        header[tokens[0].lower()] = float(tokens[1])
    else:
        raise ValueError("ASCII Grid sin datos")
    w, h = int(header["ncols"]), int(header["nrows"])
    rows = [list(map(float, tokens))]
    for line in lines:
        if len(rows) == h:
            break
        rows.append(list(map(float, line.split())))
    if len(rows) != h or len(rows[0]) != w:
        raise ValueError("tamaño incorrecto de ASCII Grid")
    step = header["cellsize"]

    def origin(axis):
        return header[axis+"llcenter"] if axis+"llcenter" in header else header[axis+"llcorner"]+step/2

    return Grid(origin("x"), origin("y"), step, step, rows, header.get("nodata_value"))


def geotiff(payload):
    """GeoTIFF clásico, PixelIsArea, una banda sin compresión, por tiras (no teselas)."""
    order = {b"II": "<", b"MM": ">"}.get(payload[:2])
    if not order:
        raise ValueError("orden de bytes TIFF")

    def get(fmt, offset):
        size = struct.calcsize(order+fmt)
        if offset < 0 or offset+size > len(payload):
            raise ValueError("TIFF truncado")
        return struct.unpack_from(order+fmt, payload, offset)

    magic, directory = get("HI", 2)
    if magic != 42:
        raise ValueError("no es TIFF clásico")
    tags = {}
    for k in range(get("H", directory)[0]):
        entry = directory+2+12*k
        tag, kind, n, offset = get("HHII", entry)
        if tag not in (256, 257, 258, 259, 273, 277, 278, 279, 284, 317, 339, 33550, 33922, 42113, 34735):
            continue
        code = {1:"B", 2:"s", 3:"H", 4:"I", 12:"d"}.get(kind)
        if not code or n > len(payload):
            raise ValueError("campo TIFF no admitido")
        fmt = str(n)+code
        tags[tag] = get(fmt, offset if struct.calcsize(order+fmt) > 4 else entry+8)
    if any(tags.get(k, (1,))[0] != 1 for k in (259, 277, 284, 317)):
        raise ValueError("solo TIFF de una banda sin compresión ni predictor")
    keys = tags.get(34735, ())
    if any(keys[k] == 1025 and keys[k+3] != 1 for k in range(4, len(keys)-3, 4)):
        raise ValueError("solo PixelIsArea")
    w, h = tags[256][0], tags[257][0]
    code = {(2, 16):"h", (1, 16):"H", (3, 32):"f", (3, 64):"d"}.get(
        (tags.get(339, (1,))[0], tags[258][0]))
    if not code or not (0 < w*h <= len(payload)) or len(tags[273]) != len(tags[279]):
        raise ValueError("formato TIFF no admitido")
    stride = struct.calcsize(order+code)*w
    rows = []
    for offset, size in zip(tags[273], tags[279]):
        count = min(tags.get(278, (h,))[0], h-len(rows))
        if count*stride > size:
            raise ValueError("tira TIFF truncada")
        rows.extend(get(str(w)+code, offset+k*stride) for k in range(count))
    if len(rows) != h:
        raise ValueError("faltan filas TIFF")
    dx, dy, _ = tags[33550]
    i, j, _, x, y, _ = tags[33922]
    nodata = float(tags[42113][0].strip(b"\x00")) if 42113 in tags else None
    return Grid(x+(.5-i)*dx, y+(.5+j-h)*dy, dx, dy, rows, nodata)


def mdt05(points, offline=False):
    """Cajas de 0,01° con margen para interpolar en los bordes. EPSG:4258."""
    tiles = defaultdict(list)
    for k, (lat, lon) in enumerate(points):
        tiles[math.floor(lat*100), math.floor(lon*100)].append(k)
    z = [None]*len(points)
    for (i, j), indices in sorted(tiles.items()):
        params = [("SERVICE", "WCS"), ("VERSION", "2.0.1"), ("REQUEST", "GetCoverage"),
                  ("COVERAGEID", "Elevacion4258_5"), ("SUBSET", f"Lat({i/100-.0001:.4f},{(i+1)/100+.0001:.4f})"),
                  ("SUBSET", f"Long({j/100-.0001:.4f},{(j+1)/100+.0001:.4f})"),
                  ("FORMAT", "application/asc")]
        payload = sources.request(sources.IGN, params, binary=True, offline=offline)
        grid = ascii_grid(payload)
        for k in indices:
            z[k] = grid.sample(*points[k])
    return z


def topo_result(result, chunk):
    rows = result["results"]
    if result.get("status") != "OK" or len(rows) != len(chunk):
        raise NoHeight("respuesta incompleta de OpenTopoData")
    values = []
    for (lat, lon), row in zip(chunk, rows):
        p = row["location"]
        if (row["dataset"] != "eudem25m" or abs(p["lat"]-lat) > 1e-5 or abs(p["lng"]-lon) > 1e-5):
            raise NoHeight("conjunto o coordenadas inesperados")
        values.append(checked(row["elevation"]))
    return values


def heights(points, source, offline=False):
    if source == "mdt05":
        return mdt05(points, offline)
    if source not in ("openmeteo", "eudem25m"):
        raise ValueError("fuente de cotas desconocida")
    out = []
    for i in range(0, len(points), 100):
        chunk = points[i:i+100]
        if source == "eudem25m":
            loc = "|".join(f"{p[0]:.7f},{p[1]:.7f}" for p in chunk)
            res = sources.request(sources.TOPO, {"locations":loc, "interpolation":"bilinear"},
                                  post=True, offline=offline)
            out.extend(topo_result(res, chunk))
        else:
            params = {name:",".join(f"{p[k]:.7f}" for p in chunk)
                      for k, name in enumerate(("latitude", "longitude"))}
            res = sources.request(sources.METEO, params, offline=offline)
            if len(res["elevation"]) != len(chunk):
                raise NoHeight("respuesta incompleta de Open-Meteo")
            out.extend(checked(z) for z in res["elevation"])
    return out


def sample_route(points, source):
    """Remuestreo del eje en planta. Mantiene la s de los nodos para los puentes."""
    xy, _ = geo.project([(p[0], p[1], None) for p in points])
    node_s = []
    sampled, _, s = geo.resample(xy, None, RESOLUTION[source]/2, node_s=node_s)
    if len(node_s) != len(points):
        raise ValueError("nodos consecutivos a menos de 5 cm")
    ky = math.pi*geo.EARTH_RADIUS_M/180
    kx = ky*math.cos(math.radians(points[0][0]))
    coords = [(points[0][0]+y/ky, points[0][1]+x/kx) for x, y in sampled]
    return coords, s, node_s


def exclusions(node_s, flags):
    """Intervalos contiguos de puente o túnel, medidos sobre el eje."""
    runs = []
    for i, flag in enumerate(flags):
        if flag:
            if runs and runs[-1][1] == node_s[i]:
                runs[-1][1] = node_s[i+1]
            else:
                runs.append([node_s[i], node_s[i+1]])
    return runs


def interpolate_structures(s, values, runs):
    """Entre muestras de terreno libre. No utiliza alturas bajo los tableros."""
    z = [checked(v) for v in values]
    blocked = [False]*len(s)
    for a, b in runs:
        left, right = bisect_left(s, a), bisect_left(s, b)
        for k in range(left, right):
            if a < s[k] < b:
                blocked[k] = True
    i = 0
    while i < len(s):
        if not blocked[i]:
            i += 1
            continue
        j = i
        while j < len(s) and blocked[j]:
            j += 1
        if i == 0 or j == len(s):
            raise NoHeight("puente o túnel sin dos apoyos")
        for k in range(i, j):
            z[k] = z[i-1]+(z[j]-z[i-1])*(s[k]-s[i-1])/(s[j]-s[i-1])
        i = j
    return z

def route_heights(points, s, end, total, runs, source, offline=False):
    """Si la última muestra cae dentro de un puente, pedir también la cota de la meta.

    Es un apoyo auxiliar. No se añade al perfil de diferencias a paso constante.
    """
    z = heights(points, source, offline)
    if runs and runs[-1][0] < s[-1] < runs[-1][1] <= total:
        support = heights([end], source, offline)
        return interpolate_structures([*s, total], z+support, runs)[:-1]
    return interpolate_structures(s, z, runs)
