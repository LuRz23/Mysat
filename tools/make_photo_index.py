#!/usr/bin/env python3
"""Fabrique l'index des photos d'astronautes lu par l'objet (mode « Sous l'ISS »).

Interroge la base « Gateway to Astronaut Photography of Earth » de la NASA
(https://eol.jsc.nasa.gov) et retient, pour chaque case de la bande survolée par l'ISS,
la meilleure photo récente dont on sait ce qu'elle montre. Écrit hosting/photos/index.txt, une photo par ligne :

    ISS074-E-587704;9.9;-52.2;20260516;Nom du lieu

La clé d'API est lue dans la variable d'environnement NASA_EOL_KEY et n'est jamais affichée.
Deux requêtes par exécution. Lancé chaque jour par .github/workflows/photo-index.yml.

    NASA_EOL_KEY=... python tools/make_photo_index.py
"""
import datetime
import json
import math
import os
import pathlib
import re
import sys
import time
import urllib.parse
import urllib.request

ROOT = pathlib.Path(__file__).resolve().parent.parent
OUTPUT = ROOT / "hosting/photos/index.txt"
API = "https://eol.jsc.nasa.gov/SearchPhotos/PhotosDatabaseAPI/PhotosDatabaseAPI.pl"

CELL_DEG = 4.0          # une photo par case de 4° × 4°
MAX_LATITUDE = 56.0     # l'ISS ne dépasse pas 51,6° ; les photos visent parfois un peu plus loin
RECENT_DAYS = 365       # photos pas encore cataloguées : un an en arrière
MIN_SUN_ELEVATION = 20  # soleil assez haut pour un sol bien éclairé
MAX_CLOUD_PERCENT = 30
CITY_RANGE_KM = 120     # une photo centrée plus près que cela d'une grande ville porte son nom
MIN_ENTRIES = 150       # en dessous, la réponse de la NASA est anormale : on garde l'ancien index


def ask(key: str, query: str, fields: str) -> list[dict]:
    url = API + "?" + urllib.parse.urlencode({"query": query, "return": fields, "key": key})
    try:
        with urllib.request.urlopen(url, timeout=600) as response:
            data = json.loads(response.read())
    except Exception as error:  # le message d'origine peut contenir l'adresse, donc la clé
        raise SystemExit(f"requête refusée ({type(error).__name__} {getattr(error, 'code', '')})") from None
    if not isinstance(data, list):
        raise SystemExit(f"réponse inattendue : {str(data).replace(key, 'XXXX')[:200]}")
    return data


def number(value) -> float | None:
    try:
        return float(value)
    except (TypeError, ValueError):
        return None


def load_cities() -> list[tuple[float, float, str]]:
    """Les grandes villes déjà compilées dans le firmware (nom français, latitude, longitude)."""
    text = (ROOT / "lib/cupola_core/src/cities_data.cpp").read_text(encoding="utf-8")
    return [(int(lat) / 100, int(lon) / 100, name)
            for lat, lon, name in re.findall(r'\{(-?\d+), (-?\d+), \d+, "([^"]*)"\}', text)]


def distance_km(lat1: float, lon1: float, lat2: float, lon2: float) -> float:
    d_lon = (lon2 - lon1 + 180) % 360 - 180
    return 111.19 * math.hypot(d_lon * math.cos(math.radians((lat1 + lat2) / 2)), lat2 - lat1)


def place_name(cities, lat: float, lon: float) -> str:
    best = min(cities, key=lambda c: distance_km(lat, lon, c[0], c[1]))
    return best[2] if distance_km(lat, lon, best[0], best[1]) <= CITY_RANGE_KM else ""


def focal_score(focal: float | None) -> float:
    """Les focales moyennes montrent une région reconnaissable ; les très longues, un détail sans repère."""
    if focal is None:
        return 0.0
    if 70 <= focal <= 400:
        return 3.0
    if 28 <= focal < 70 or 400 < focal <= 800:
        return 1.5
    return 0.0


def main() -> None:
    key = os.environ.get("NASA_EOL_KEY", "").strip()
    if not key:
        raise SystemExit("variable NASA_EOL_KEY absente")
    today = datetime.datetime.now(datetime.timezone.utc).date()
    since = (today - datetime.timedelta(days=RECENT_DAYS)).strftime("%Y%m%d")
    light = f"elev|ge|{MIN_SUN_ELEVATION}"
    cities = load_cities()
    candidates = []  # (score, date, identifiant, latitude, longitude)

    def add(mission, roll, frame, date, lat, lon, cloud, focal, bonus):
        lat, lon, cloud = number(lat), number(lon), number(cloud)
        if lat is None or lon is None or cloud is None or abs(lat) > MAX_LATITUDE or not -180 <= lon <= 180:
            return
        if roll != "E" or not re.fullmatch(r"[A-Z0-9]+", str(mission)) or not re.fullmatch(r"\d+", str(frame)):
            return
        age_days = (today - datetime.datetime.strptime(str(date), "%Y%m%d").date()).days
        score = bonus + focal_score(number(focal)) - cloud / 10.0 - age_days / 365.0
        candidates.append((score, str(date), f"{mission}-E-{frame}", lat, lon))

    # 1. Photos cataloguées à la main : peu nombreuses, mais choisies, et leur centre est connu.
    rows = ask(key, f"frames|pdate|ge|20200101|frames|{light}|frames|cldp|le|{MAX_CLOUD_PERCENT}",
               "frames|mission|frames|roll|frames|frame|frames|pdate|frames|lat|frames|lon|frames|cldp|frames|fclt")
    print(f"cataloguées : {len(rows)}")
    for r in rows:
        add(r["frames.mission"], r["frames.roll"], r["frames.frame"], r["frames.pdate"], r["frames.lat"],
            r["frames.lon"], r["frames.cldp"], r["frames.fclt"], bonus=6.0)
    time.sleep(2)

    # 2. Photos récentes dont le centre a été retrouvé automatiquement : le sol y est reconnaissable.
    recent = f"nadir|pdate|ge|{since}|nadir|{light}|nadir|cldp|le|{MAX_CLOUD_PERCENT}"
    rows = ask(key, recent, "nadir|mission|nadir|roll|nadir|frame|nadir|pdate|nadir|cldp|mlcoord|lat|mlcoord|lon|camera|fclt")
    print(f"récentes localisées : {len(rows)}")
    for r in rows:
        add(r["nadir.mission"], r["nadir.roll"], r["nadir.frame"], r["nadir.pdate"], r["mlcoord.lat"],
            r["mlcoord.lon"], r["nadir.cldp"], r["camera.fclt"], bonus=4.0)
    # Les photos récentes non localisées sont écartées : à l'essai, celles prises au-dessus des
    # océans étaient trop souvent des vues noires, à contre-jour ou encombrées par la station.

    best = {}
    for candidate in candidates:
        cell = (math.floor(candidate[3] / CELL_DEG), math.floor(candidate[4] / CELL_DEG))
        if cell not in best or candidate[:3] > best[cell][:3]:
            best[cell] = candidate
    if len(best) < MIN_ENTRIES:
        raise SystemExit(f"seulement {len(best)} cases remplies : index précédent conservé")

    lines = [
        "# Index des photos d'astronautes pour l'objet Cupola. Fabriqué par tools/make_photo_index.py.",
        "# Image courtesy of the Earth Science and Remote Sensing Unit, NASA Johnson Space Center.",
        "# https://eol.jsc.nasa.gov",
    ]
    for cell in sorted(best):
        _, date, photo, lat, lon = best[cell]
        lines.append(f"{photo};{lat:.1f};{lon:.1f};{date};{place_name(cities, lat, lon)}")
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    OUTPUT.write_text("\n".join(lines) + "\n", encoding="utf-8")
    named = sum(1 for line in lines if not line.startswith("#") and not line.endswith(";"))
    print(f"{len(best)} photos dans l'index, dont {named} près d'une grande ville")


if __name__ == "__main__":
    main()
