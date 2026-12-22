"""Acceso secuencial a los servicios del banco. Caché local por contenido de la petición."""
import gzip
import hashlib
import json
import time
import urllib.error
import urllib.parse
import urllib.request
from pathlib import Path

DATA = Path(__file__).resolve().parent / "datos"
CACHE = DATA / "cache"
OVERPASS = "https://maps.vk.com/osm/tools/overpass/api/interpreter"
TOPO = "https://api.opentopodata.org/v1/eudem25m"
IGN = "https://servicios.idee.es/wcs-inspire/mdt"
METEO = "https://api.open-meteo.com/v1/elevation"
DELAY = {OVERPASS: 4, TOPO: 1.15, IGN: 1.05, METEO: 1.15}


def _wait(url):
    # Un solo proceso de descarga. Guardamos también las llamadas fallidas y las de ayer.
    log = CACHE / (urllib.parse.urlsplit(url).hostname + ".log")
    now = time.time()
    times = [float(t) for t in log.read_text().split()] if log.exists() else []
    if url == TOPO and sum(t > now - 86400 for t in times) >= 980:
        raise RuntimeError("límite local de OpenTopoData (980 peticiones en 24 h)")
    if times:
        time.sleep(max(0, times[-1] + DELAY[url] - now))
    with log.open("a", encoding="ascii") as f:
        print(time.time(), file=f)


def request(url, params, *, post=False, offline=False, binary=False):
    """Solo persiste respuestas válidas. Las consultas idénticas no consumen cuota."""
    body = urllib.parse.urlencode(params).encode("ascii")
    key = hashlib.sha256(url.encode() + b"?" + body).hexdigest()
    dest = CACHE / (urllib.parse.urlsplit(url).hostname + "-" + key + ".gz")
    if dest.exists():
        payload = gzip.decompress(dest.read_bytes())
        return payload if binary else json.loads(payload)
    if offline:
        raise FileNotFoundError(f"falta en caché {dest.name}")
    CACHE.mkdir(exist_ok=True)
    req = urllib.request.Request(url if post else url+"?"+body.decode(), data=body if post else None,
                                 headers={"User-Agent": "RallyCoop-stage-research/1.0",
                                          "Accept-Encoding": "gzip"})
    for attempt in range(3):
        _wait(url)
        try:
            with urllib.request.urlopen(req, timeout=120) as r:
                payload = r.read()
                if r.headers.get("Content-Encoding") == "gzip":
                    payload = gzip.decompress(payload)
            if binary:
                if b"ncols" not in payload[:2048].lower() and payload[:2] not in (b"II", b"MM"):
                    raise ValueError(f"WCS sin cuadrícula: {payload[:220]!r}")
                result = payload
            else:
                result = json.loads(payload)
                if result.get("remark") or result.get("status", "OK") != "OK":
                    raise ValueError(result.get("remark") or result.get("error") or "error del servidor")
            tmp = dest.with_suffix(".tmp")
            tmp.write_bytes(gzip.compress(payload, compresslevel=3, mtime=0))
            tmp.replace(dest)
            return result
        except urllib.error.HTTPError as e:
            if e.code not in (502, 503, 504) or attempt == 2:
                raise
            time.sleep(max(5 * 2**attempt, int(e.headers.get("Retry-After", "0"))))
        except (urllib.error.URLError, TimeoutError, ConnectionError):
            if attempt == 2:
                raise
            time.sleep(5 * 2**attempt)


def overpass(query, offline=False):
    data = request(OVERPASS, {"data": query}, post=True, offline=offline)
    if not data.get("elements"):
        raise ValueError("Overpass sin elementos")
    return data
