"""Construye el banco y escribe los tres productos derivados de los JSON versionados."""
import argparse
import collections
import json
from pathlib import Path

import pace
import roads
import survey
import vertical
from sources import DATA


def dump(value, pretty=False):
    return json.dumps(value, ensure_ascii=False, allow_nan=False, sort_keys=True,
                      indent=2 if pretty else None, separators=None if pretty else (",", ":"))+"\n"


def save(path, text):
    content = text.encode("utf-8")
    if not path.exists() or path.read_bytes() != content:
        path.write_bytes(content)


def record(metadata, rows, directory=DATA):
    survey.validate(rows)
    folder = directory/"bank"
    folder.mkdir(exist_ok=True)
    metadata["roads"] = sorted(row["id"] for row in rows)
    for row in rows:
        save(folder/(row["id"]+".json"), dump(row))
    save(directory/"survey.json", dump(metadata))


def load(directory=DATA):
    metadata = json.loads((directory/"survey.json").read_text(encoding="utf-8"))
    rows = []
    for key in metadata["roads"]:
        if not key.replace("-", "").isalnum():
            raise ValueError("identificador de carretera no válido")
        row = json.loads((directory/"bank"/(key+".json")).read_text(encoding="utf-8"))
        if row["id"] != key:
            raise ValueError("el id no corresponde al archivo")
        rows.append(row)
    survey.validate(rows)
    return metadata, rows


def update(offline, directory=DATA):
    metadata, rows = survey.measure_all(offline)
    if (directory/"survey.json").exists():
        _, previous = load(directory)
        rows.extend(r for r in previous if r["id"].startswith("local-"))
    record(metadata, rows, directory)
    return load(directory)


FIRM = {"all":"todos", "asphalt":"asfalto", "gravel":"grava", "dirt":"tierra", "unknown":"sin dato"}
CHARACTER = {"fast":"rápida", "mixed":"mixta", "technical":"técnica"}


def table(lines, labels, rows):
    lines += ["", "| "+" | ".join(labels)+" |", "|"+" --- |"*len(labels)]
    for row in rows:
        lines.append("| "+" | ".join(str(x).replace("|", "&#124;").replace("\n", " ") for x in row)+" |")
    lines.append("")


def fmt(n, digits=2):
    return "—" if n is None else f"{n:.{digits}f}"


def totals(rows):
    km = sum(r["length_m"] for r in rows)/1000
    excluded = sum(r["excluded_m"] for r in rows)
    record = max(rows, key=lambda x:x["longest_m"])
    return (f"{len(rows)} carreteras y {km:.3f} km. Los puentes y túneles ocupan {excluded:.2f} m "
            f"({excluded/km/10:.3f} %). El intervalo continuo mayor mide {record['longest_m']:.2f} m "
            f"en {record['id']}.")


def comparisons(lines, data):
    groups = [("Montaña", data["mountain"]), ("Gran Canaria", data["canary"]),
              ("Resto de montaña", data["rest"])]
    groups += [(FIRM[k], v) for k, v in data["surfaces"].items()]
    groups += [(CHARACTER[k], v) for k, v in data["personalities"].items()]
    groups += [("Finlandia, aparte", data["finland"])]
    table(lines, ["Grupo", "N", "km", "Cambios", "Horquillas ≥150°", "Cambios/km¹", "Giro °¹",
                  "Radio m¹", "p99 pendiente abs. %"],
          [[name, g["stages"], fmt(g["km"], 3), g["turns"], g["hairpins"], fmt(g["density_median"]),
            fmt(g["angle_median"]), fmt(g["radius_median"]), fmt(100*g["grade_abs_p99"])]
           for name, g in groups if g["stages"]])
    lines += ["¹ Medianas por carretera para la densidad y por curva para el giro y el radio. "
              "En el radio solo entran las trazas con control de espaciado favorable.", ""]
    c, rest = data["canary"], data["rest"]
    if c["stages"] and rest["stages"]:
        lines += [f"Frente al resto de montaña, Gran Canaria cambia la mediana de densidad en "
                  f"{c['density_median']-rest['density_median']:+.2f} cambios/km y el giro mediano en "
                  f"{c['angle_median']-rest['angle_median']:+.1f}°. Aporta el "
                  f"{100*c['turns']/data['mountain']['turns']:.1f} % de los giros y el "
                  f"{100*c['km']/data['km']:.1f} % de los km de montaña. "
                  "El cupo canario favorece el asfalto. La diferencia combina firme, región y "
                  "densidad de dibujo de OSM. No mide un efecto causal de la isla.", ""]
    lines += ["Personalidad según cambios/km del analizador redondeados a centésimas. "
              "Rápida por debajo de 6, mixta desde 6 hasta menos de 8, técnica desde 8. "
              "Se separan perfiles si el mayor giro mediano de los grupos de al menos cinco "
              "trazas supera al menor en un 20 % o más. "
              + ("Se cumple." if data["separate"] else "No se cumple."), ""]


def selection_report(lines, metadata, rows):
    lines += ["## Selección reproducible", "",
              "Se consultan las cajas de la tabla mediante Overpass. Las cuatro esquinas se dan "
              "como sur, oeste, norte y este en grados. Cada [ficha](bank/) enumera las vías, los "
              "nodos en orden, los extremos, la fecha de OSM y las etiquetas de firme. El enlace "
              "del nombre abre una vía de la traza. [survey.json](survey.json) conserva las "
              "candidatas en orden de densidad con id, firme, metros, cambios/km y resultado.", ""]
    totals_by_box = []
    for group in metadata["selection"]:
        key, audit = group["box"], group["audit"]
        region, box = roads.BOXES[key]
        quota = ", ".join(f"{FIRM[f]} {cap}/{long_n}" for f, cap, long_n in roads.QUOTAS[key])
        counts = collections.Counter(entry[-1].split()[0] for entry in audit)
        totals_by_box.append([region+" ("+key+")", ", ".join(map(str, box)), quota, group["ways"],
                              len(audit), counts["seleccionada"], counts["desnivel"],
                              counts["exceso"], counts["cupo"]])
    table(lines, ["Región y caja", "S, O, N, E", "Cupo/largas", "Vías", "3–25 km", "Elegidas",
                  "<150 m", "Estructuras", "Cupo cubierto"], totals_by_box)
    lengths = collections.Counter()
    for r in rows:
        lengths[r["region"]] += r["length_m"]/1000
    total = sum(lengths.values())
    table(lines, ["Región", "km", "% banco", "% montaña"],
          [[key, fmt(km, 3), fmt(100*km/total), fmt(100*km/(total-lengths["Finlandia central"]))
            if key != "Finlandia central" else "—"] for key, km in sorted(lengths.items())])
    lines += [
        "1. Se admiten `tertiary`, `unclassified`, `service` y `track` con `tracktype` "
        "grade1–3. Se excluyen áreas, accesos a viviendas, aparcamientos y autoservicios, "
        "además de private o no en access, vehicle, motor_vehicle o motorcar. Se recorta por "
        "nodos dentro de caja. Se cuentan las vías de Overpass antes de los filtros locales.",
        "2. Se unen aristas por nodo compartido, sin saltos ni solapes, con firme homogéneo. "
        "Se da prioridad a la misma vía, referencia o nombre común, misma clase y menor giro. "
        "Un cambio de más de 90° requiere vía, referencia o nombre común. Se recorren cadenas "
        "abiertas sin repetir nodo y se dividen las largas en partes similares con objetivo de "
        "24,5 km como máximo. Las cuerdas geodésicas y el eje remuestreado deben medir 3–25 km.",
        "3. Se reserva el número indicado de plazas de al menos 8 km por firme. Después se "
        "completa ese firme a cualquier longitud. Las vacantes se cubren con los demás candidatos. "
        "En cada paso mandan los cambios/km de map en orden decreciente y el id en empates. "
        "Se exige una diferencia entre cota máxima y mínima de 150 m salvo en Finlandia. "
        "Se deja de pedir alturas al cubrir el cupo. Un descarte por cupo no prueba falta de desnivel.",
        "4. Se lee `surface` literalmente. asphalt da asfalto, gravel y fine_gravel dan grava, "
        "dirt, earth, soil y ground dan tierra. Se deja sin dato lo demás, incluidos unpaved y "
        "compacted. Estas trazas solo contribuyen al conjunto de montaña y a su personalidad. "
        "No se deduce el firme de la clase de vía.",
        "",
        "La selección regional automática sustituye la lista de especiales. "
        "En el [itinerario de Canarias 2025](https://rallyislascanarias.com/es/2025/03/17/itinerario-del-49o-rally-islas-canarias-rally-de-espana/) "
        "hay ocho pares de extremos. Faltan pasos intermedios verificados para reproducir los recorridos. "
        "El ensayo anterior de Valsequillo–Telde daba 14,36 km por el camino mínimo frente a 26,32 "
        "oficiales. No se asigna a estas referencias un rally ni una longitud oficial. "
        "El margen ±5 % solo se aplica a una aportación cronometrada con URL. "
        "El [ejemplo anterior de Medina Azahara](medina_azahara.json), de 3,10 km y 24 cambios "
        "con Open-Meteo, se conserva aparte y no se suma.", ""]


def road_tables(lines, rows):
    for group, part in (("Montaña", [r for r in rows if r["mountain"]]),
                        ("Finlandia central · fuera de montaña", [r for r in rows if not r["mountain"]])):
        if not part:
            continue
        lines += ["## "+group, "", totals(part), ""]
        entries, quality = [], []
        for r in part:
            link = f"https://www.openstreetmap.org/way/{r['ways'][0]}" if r["ways"] else r["source"]
            name = f"[{r['name']}]({link})" if link.startswith("http") else r["name"]
            identifier = f"[{r['id']}](bank/{r['id']}.json)"
            kind = r["type"]
            if r["official_m"] is not None:
                kind = f"[{kind}]({r['source']}) ({r['official_m']/1000:.2f} km)"
            entries.append([identifier, name, r["region"], FIRM[r["surface"]], kind,
                            CHARACTER[r["personality"]], fmt(r["length_m"]/1000, 3),
                            fmt(r["relief_m"], 1), r["height_source"]+f" / {r['resolution_m']}",
                            len(r["changes"]), fmt(r["curves_per_km"]), fmt(r["excluded_m"]),
                            fmt(100*r["excluded_m"]/r["length_m"]), fmt(r["longest_m"])])
            q, d = r["spacing"], r["plan_separation"]
            trial = f"{q['min_m']:.1f}–{q['max_m']:.1f}" if "bad" in q else "—"
            quality.append([r["id"], fmt(d["distance_m"], 3), fmt(d["s1_m"], 3), fmt(d["s2_m"], 3),
                            fmt(q.get("median_m")), fmt(q.get("p90_m")), trial, q.get("bad", "—"),
                            "perfil" if q["valid"] else "diagnóstico"])
        table(lines, ["Ficha", "Vía", "Región", "Firme", "Tipo", "Personalidad", "km", "Rango m", "Fuente / m",
                      "Cambios", "Por km", "Excl. m", "Excl. %", "Mayor m"], entries)
        lines += ["### Separación y fiabilidad de los radios en planta", "",
                  "Distancias eje a eje, ruido de OSM ±2 m. Los dos valores de s y los pasos "
                  "entre nodos están en metros. Fallos indica semillas con conteo incorrecto de 40.", ""]
        table(lines, ["Id", "Mín. m ±2", "s₁", "s₂", "Paso mediano", "p90", "Ensayo min–max", "Fallos", "Radio"],
              quality)


def vertical_report(lines, metadata, rows, data):
    lines += ["## Premisa A1 · recuperación de radios verticales", "",
              "Se leen los PIV de lazadas y sierra y se integra el plan a paso nominal de 0,5 m. "
              "Para cada celda de lado c, el nodo toma la cota del punto más cercano del eje "
              "con terreno plano a lo ancho. Se interpola en dos dimensiones cada c/2 a lo largo "
              "del eje. Se aplica una gaussiana de σ = 0,6 c, la primera diferencia de cota en "
              "c/2 y la segunda diferencia centrada. Cada lóbulo de signo constante que cambia "
              "la pendiente en al menos 0,8 puntos porcentuales aporta un pico. R = 1/máx |z″|. "
              "Se busca un único pico del signo correcto en el acuerdo con margen de media "
              "muestra a cada lado. Se usa el mayor si hay varios. Un pico no se reutiliza.", "",
              "Referencia parabólica R = L/|Δg|. Para aprobar, todos los R ≤ 300 m deben "
              "recuperarse con un cociente medido/real en [0,5, 1,7]. Un guion indica que "
              "falta un pico compatible. La malla de 90 m es un ensayo sintético.", ""]
    tests = metadata["a1"]
    table(lines, ["Fuente", "c m", "σ m", "Tramo", "Picos", "p99 pendiente abs. %", "Pasa A1"],
          [[t["source"], t["resolution_m"], t["sigma_m"], p["stage"], p["peaks"],
            fmt(p["grade_abs_p99"]*100, 3), "sí" if t["passed"] else "no"]
           for t in tests for p in t["profiles"]])
    details = []
    for group in zip(*(t["observations"] for t in tests), strict=True):
        obs = group[0]
        details.append([obs["stage"], fmt(obs["s_m"], 0), "cresta" if obs["kind"] == "convex" else "badén",
                        fmt(obs["length_m"], 0), fmt(obs["real_m"]), "sí" if obs["tested"] else "—",
                        *[(f"{c['measured_m']:.2f} / {c['ratio']:.3f}" if c["ratio"] else "—") for c in group]])
    table(lines, ["Tramo", "s m", "Clase", "L m", "R real m", "≤300",
                  *(t["source"]+" m / razón" for t in tests)], details)
    lines += ["## Premisa A2 · discrepancias sobre el mismo eje", "",
              "Se compara la altura después de interpolar puentes y túneles, antes del filtro. "
              "La pendiente se compara después del filtro propio de cada fuente, en el punto "
              "medio de su base. Se interpola sobre las posiciones de la serie más gruesa dentro "
              "del dominio común. Las diferencias son absolutas. Se informa la s más próxima al "
              "p95 y la del máximo. La comparación no dispone de una cota levantada en la calzada.", ""]
    entries = []
    for r in rows:
        a = r["comparison"]
        if not a:
            continue
        if "excluded" in a:
            lines.append(f"- {r['id']} queda sin segunda serie por {a['excluded']}.")
            continue
        for key, label, factor in (("height_m", "cota m", 1), ("grade", "pendiente pp", 100)):
            d = a[key]
            entries.append([r["id"], " / ".join(a["sources"]), label, d["n"], fmt(d["mean"]*factor, 3),
                            fmt(d["p95"]*factor, 3), fmt(d["p95_s_m"]), fmt(d["maximum"]*factor, 3),
                            fmt(d["max_s_m"])])
    if entries:
        table(lines, ["Id", "Fuentes", "Variable", "N", "Media", "p95", "s p95 m", "Máx.", "s máx. m"], entries)
        for key, label, factor in (("height_m", "m de cota", 1), ("grade", "puntos porcentuales de pendiente", 100)):
            sample = [(r["comparison"][key]["p95"]*factor, r["id"]) for r in rows
                      if r["comparison"] and key in r["comparison"]]
            lines += [f"En {len(sample)} comparaciones, mediana de los p95 por carretera de "
                      f"{vertical.quantile([p for p, _ in sample], .5):.2f} {label}. El mayor p95 "
                      f"es {max(sample)[0]:.2f} en {max(sample)[1]}.", ""]
    lines += ["La coincidencia del modelo con el eje de la calzada queda sin demostrar. "
              "La resolución, el filtrado, la posición lateral del eje, los desmontes y la "
              "vegetación pueden cambiar las medidas. EU-DEM es una superficie. Un pico del "
              "terreno puede exagerar pendientes y reducir radios. Estos percentiles no fijan "
              "los límites del juego.", "", "## Estadística vertical y separación", ""]
    table(lines, ["Grupo", "Fuente", "Tramos", "Celda m", "Base m", "σ m", "p99 pendiente abs. %",
                  "p1 cresta m", "p1 badén m", "Uso de los radios"],
          [[where, k, v["stages"], v["resolution_m"], v["step_m"], v["sigma_m"],
            fmt(100*v["grade_abs_p99"], 3), fmt(v["vertical_radius_convex_p1_m"], 3),
            fmt(v["vertical_radius_concave_p1_m"], 3),
            "perfil" if k == data["best"] and area == "sources" else "diagnóstico"]
           for area, where in (("sources", "montaña"), ("finland_sources", "Finlandia"))
           for k, v in data[area].items()])
    lim = data["limits"]
    lines += [f"El p99 de pendiente absoluta de [limits] usa la longitud de todas las "
              f"carreteras de montaña con cotas, en m/m ({lim['grade_abs_p99']:.6f}). Cada "
              "intervalo pesa en proporción a su base. Los histogramas verticales utilizan "
              "solo la mejor resolución que supera A1 en montaña. Ninguna clave de radio "
              "se escribe si falta una fuente válida.", "",
              f"Sobre {lim['plan_separation_stages']} mínimos de montaña, el mínimo de eje a eje "
              f"es {lim['plan_separation_min_m']:.3f} m y el p5 es {lim['plan_separation_p5_m']:.3f} m. "
              "Ruido de OSM ±2 m. El cálculo minimiza entre cuerdas de 1 m del eje remuestreado "
              "con Δs ≥ 50,001 m para cumplir la desigualdad estricta. Incluye cruces en proyección, "
              "aunque se produzcan a alturas diferentes. No descuenta el ancho del firme.", ""]


def distributions(lines, data):
    lines += ["## Distribuciones", "",
              "Clases [a,b). Los conteos de las columnas se dividen por N para obtener p. "
              "Los intervalos vecinos se unen hasta tener cinco casos. La última arista "
              "supera el máximo, también en giros de más de 270°. Un giro inferior a 12° "
              "se pierde en el ruido. Dos curvas del mismo sentido separadas por hasta 40 m "
              "se unen. Son suelos del analizador map. El radio de la horquilla sintética "
              "sale ×1,4–1,6. No trasladar esos sesgos al generador.", "",
              "Se miden las rectas interiores de cada traza. Los pares se codifican con "
              "o = sentido contrario (0) y s = mismo sentido (1). En los tríos se guardan las dos "
              "transiciones oo, os, so y ss (0, 1, 2 y 3) y sus dos distancias en orden. "
              "turn_radius_from agrupa radios por giro en [12,45), [45,90), [90,150) y [150,+∞). "
              "Cada ficha conserva el giro y el radio unidos. Las pendientes se expresan en m/m.", ""]
    def bins(records):
        table(lines, ["Medida", "N", "Aristas", "Conteos", "Bajo suelo"],
              [[name, h["n"], " ".join(map(str, h["edges"])), " ".join(map(str, h["counts"])), h["excluded"]]
               for name, h in records if h])
    for area, where in (("sources", "Montaña"), ("finland_sources", "Finlandia, aparte")):
        for src, values in data[area].items():
            lines.append(f"### {where} · vertical de {src}")
            bins(values["histograms"].items())
    for prefix, title in [("", "Montaña"), *((p+"_", CHARACTER[p]) for p in pace.PERSONALITIES),
                         ("finland_", "Finlandia, aparte")]:
        for surface in pace.SURFACES:
            items = [(h["name"], h) for h in data["histograms"] if h["surface"] == surface
                     and h["name"].startswith(prefix) and h["name"][len(prefix):] in pace.EDGES]
            if items:
                lines.append(f"### {title} · {FIRM[surface]}")
                bins(items)
    if data["skipped"]:
        lines += ["### Sin muestra suficiente para una clase de cinco", ""]
        table(lines, ["Firme", "Medida", "Casos"],
              [[FIRM[t["surface"]], t["name"], t["cases"]] for t in data["skipped"]])


def extremes(lines, rows):
    lines += ["### Extremos que conviene contrastar", "",
              "Se localizan sobre cada eje los máximos absolutos de pendiente y los menores "
              "radios verticales. La resolución por sí sola no certifica que un extremo esté "
              "en el firme. Ninguna de estas medidas describe peralte, ancho ni irregularidad.", ""]
    entries = []
    for source in sorted({r["height_source"] for r in rows if r["mountain"]}):
        part = [r for r in rows if r["height_source"] == source and r["mountain"]]
        peak, road, pos = max((abs(v)/10000, r["id"], (i+.5)*r["height_step_m"])
                              for r in part for i, v in enumerate(r["grade_ppm"]))
        entries.append([source, "pendiente abs. %", fmt(peak, 3), road, fmt(pos)])
        for k, title in (("convex", "cresta m"), ("concave", "badén m")):
            radii = [(v, r["id"], s) for r in part for s, v in r[k]]
            if radii:
                value, road, pos = min(radii)
                entries.append([source, title, fmt(value, 3), road, fmt(pos)])
    table(lines, ["Fuente", "Medida", "Extremo", "Id", "s m"], entries)


LICENSES = """## Atribuciones y uso comercial

Se distingue la licencia de los datos de las condiciones del servidor. Consulta del 18 de diciembre de 2026. Esta lectura técnica documenta la procedencia del banco y no constituye asesoramiento jurídico.

| Fuente y condiciones | Uso comercial | Lectura para el perfil |
| --- | --- | --- |
| [© colaboradores de OpenStreetMap](https://www.openstreetmap.org/copyright), [ODbL 1.0, §§3.1 y 4.3–4.6](https://opendatacommons.org/licenses/odbl/1-0/), [Overpass](https://wiki.openstreetmap.org/wiki/Overpass_API#Public_Overpass_API_instances) | Sí, con atribución y las obligaciones aplicables al uso público. | El perfil agrega estadísticas sin reconstruir las vías. Encaja como obra producida según la [guía de OSMF](https://osmfoundation.org/wiki/Licence/Community_Guidelines/Produced_Work_-_Guideline). Las fichas conservan ids, secuencias y selecciones. Conviene tratar la parte OSM de esa base como derivada. |
| Obra derivada de [MDT05 del IGN/CNIG](https://centrodedescargas.cnig.es/CentroDescargas/modelo-digital-terreno-mdt05-primera-cobertura), [servicio WCS de 5 m](https://servicios.idee.es/wcs-inspire/mdt?SERVICE=WCS&VERSION=2.0.1&REQUEST=GetCapabilities) consultado el 18-12-2026, CC BY 4.0 scne.es. Instituto Geográfico Nacional, FEGA y comunidades autónomas. | Sí, según las [condiciones del IGN](https://www.ign.es/resources/licencia/Condiciones_licenciaUso_IGN.pdf) compatibles con [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/deed.es). | Estadística derivada de remuestreo, interpolación y filtrado. Citar productores y cambios. Esta licencia no usa la distinción de ODbL ni exige compartir igual. La fecha es la de consulta del servicio, no la del vuelo. |
| [EU-DEM de la Comisión Europea y AEMA](https://www.eea.europa.eu/en/datahub/datahubitem-view/d08852bc-7b5f-4835-a776-08362e2fbf4b), vía [OpenTopoData](https://www.opentopodata.org/datasets/eudem/). Política de datos Copernicus, Reglamento Delegado (UE) 1159/2013 citado por el proveedor. | Sí, [uso comercial de CLMS](https://land.copernicus.eu/en/faq/data-use-terms-and-conditions/can-i-use-clms-data-for-commercial-purpose). | Contiene información de Copernicus modificada mediante muestreo y cálculo de estadísticas. Hay que declarar la fuente y la transformación sin insinuar aval de la UE. No aplica la categoría de base ODbL. |
| [API gratuita de Open-Meteo](https://open-meteo.com/en/terms) | No para uso comercial de ese servicio. Sus datos tienen condiciones diferenciadas, incluida CC BY 4.0. | No alimenta el banco. Se conserva el ejemplo previo aparte y solo se simula la resolución de 90 m. No aporta una base ni una obra al perfil. |

En caso de uso público de una obra producida desde una base derivada de OSM, mantener la atribución y ofrecer a sus destinatarios la base derivada o las modificaciones reproducibles en formato legible por máquina, gratis por Internet y en los términos de la ODbL. Revisar esa oferta, las capas con otras licencias y los créditos antes de distribuir. Los resultados de altura no se presentan como datos de OSM.

Las consultas OSM proceden de [Overpass de VK](https://maps.vk.com/osm/tools/overpass/api/interpreter). El WCS sirve Elevacion4258_5 en EPSG:4258 y ventanas de 0,01° con margen. [OpenTopoData](https://www.opentopodata.org/) se consulta por lotes de hasta 100 puntos, como máximo una llamada por segundo y 1.000 por día. La herramienta limita a 980 por 24 horas en la caché local.
"""


def report(metadata, rows, data):
    sampled = [r for r in rows if "bad" in r["spacing"]]
    invalid = [r for r in rows if not r["spacing"]["valid"]]
    q = data["limits"]
    lines = ["# Banco de carreteras de referencia", "",
             totals(rows), "",
             f"El [perfil v1](montana.pace) se basa en **{data['stages']} carreteras de montaña, "
             f"{data['km']:.3f} km y {data['mountain']['turns']} cambios**. "
             "Finlandia se describe por separado. El muestreo favorece densidades altas. "
             "Es una referencia para el generador y no representa el tráfico ni la red de cada región.", "",
             f"**Aviso sobre las cotas.** La pendiente absoluta de montaña en el percentil 99 "
             f"alcanza {100*q['grade_abs_p99']:.2f} %. La malla puede seguir la ladera en lugar "
             "del firme. Conviene comprobar sobre el terreno los extremos antes de convertirlos "
             "en restricciones de diseño.", "",
             "Los [resultados agregados](bank.json) y las tablas se regeneran sin red con "
             "`python tools/stages/bank.py`. Véase el [procedimiento](../README.md).", "",
             "## Comparación y sesgo de la muestra", ""]
    comparisons(lines, data)
    selection_report(lines, metadata, rows)
    lines += ["## Calidad de las medidas", "",
              "Se asigna cada intervalo de nodos a una curva si su punto medio en s está "
              "dentro del cambio. Con p90 > 20 m se ejecuta la misma función que "
              "`measure.py 2 40 min max`. Min es la mediana redondeada hacia abajo a la "
              "décima y max el p90 redondeado hacia arriba. Hay siete cambios conocidos y ruido "
              "uniforme de ±2 m en cada eje. Una sola semilla con un conteo incorrecto basta "
              "para excluir esos radios de las distribuciones. Un conteo exacto no garantiza "
              "un radio exacto. Los errores y cocientes extremos se conservan en cada ficha.", "",
              f"Se ensayaron {len(sampled)} de {len(rows)} trazas. Los radios de {len(invalid)} "
              f"quedan como diagnóstico, {sum(r['mountain'] for r in invalid)} de ellas de montaña.", "",
              "Se toman cotas cada media celda. Un dato ausente de la fuente primaria descarta "
              "el recorrido. En puentes y túneles se sustituyen las cotas internas por una recta "
              "entre apoyos externos, con apoyo auxiliar en meta si hace falta. Los límites de "
              "exclusión son 5 % por carretera, 1 % del total y 150 m continuos. Solo se reconocen "
              "estructuras etiquetadas. El cómputo usa longitud de arco sobre Catmull-Rom en "
              "proyección equirectangular local, con rumbo y giro según el sentido de recorrido.", ""]
    vertical_report(lines, metadata, rows, data)
    extremes(lines, rows)
    road_tables(lines, rows)
    distributions(lines, data)
    lines += [LICENSES]
    return "\n".join(lines)


def products(metadata, rows):
    data = pace.aggregate(rows, metadata["a1"])
    profile = pace.render(data)
    pace.parse(profile)
    return {"montana.pace": profile, "informe.md": report(metadata, rows, data),
            "bank.json": dump(data, pretty=True)}


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--measure", action="store_true", help="analizar la selección de roads.py")
    mode.add_argument("--add", type=Path, help="añadir eje .gpx, texto lat,lon o JSON de download --details")
    mode.add_argument("--check", action="store_true", help="comparar los bytes sin escribir")
    parser.add_argument("--box", choices=roads.BOXES)
    parser.add_argument("--surface", choices=("asphalt", "gravel", "dirt", "unknown"), default="unknown")
    parser.add_argument("--origin", help="fuente del eje y del firme")
    parser.add_argument("--official-m", type=float, help="solo cronometrados con URL")
    parser.add_argument("--offline", action="store_true", help="prohibir solicitudes durante el análisis")
    args = parser.parse_args(argv)
    if args.measure:
        metadata, rows = update(args.offline)
    else:
        metadata, rows = load()
    if args.add:
        if not args.box or args.add.resolve().parent != DATA:
            parser.error("--add requiere un archivo de datos/ y --box")
        row = survey.local_track(args.add, args.box, args.surface, args.origin, args.official_m)
        if any(r["fingerprint"] == survey.fingerprint(row["points"]) for r in rows):
            parser.error("la traza ya pertenece al banco")
        roads.rank([row])
        source = "mdt05" if args.box in roads.SPAIN else "eudem25m"
        row["height"] = roads.acquire(row, source, args.offline)
        rows.append(survey.measure_road(row, survey.contrast(row, args.offline)))
        rows.sort(key=lambda r:r["id"])
        survey.validate(rows)
    files = products(metadata, rows)
    if args.add:
        record(metadata, rows)
    for name, text in files.items():
        path = DATA/name
        if args.check:
            if not path.exists() or path.read_bytes() != text.encode("utf-8"):
                raise SystemExit(f"no coincide {name}")
        else:
            save(path, text)
    print(f"{len(rows)} carreteras, {sum(r['mountain'] for r in rows)} de montaña. "
          f"{len(files)} productos {'verificados' if args.check else 'generados'}.")


if __name__ == "__main__":
    main()
