#!/usr/bin/env python3
"""Fabrique la table des grandes villes compilée dans le firmware (mode « Sous l'ISS »).

Source : « Populated Places » de Natural Earth à l'échelle 1:50 m (domaine public,
https://www.naturalearthdata.com/downloads/50m-cultural-vectors/). Télécharger et décompresser
ne_50m_populated_places.zip, puis :

    python tools/make_city_data.py chemin/vers/ne_50m_populated_places.dbf

Écrit lib/cupola_core/src/cities_data.cpp. À ne relancer que pour changer les seuils.
"""
import pathlib
import struct
import sys
import unicodedata

ROOT = pathlib.Path(__file__).resolve().parent.parent
MAX_LATITUDE = 62.0        # l'ISS ne dépasse pas 51,6° ; la vue déborde d'une dizaine de degrés
MIN_POPULATION = 1_000_000
MIN_CAPITAL_POPULATION = 200_000  # les capitales sont gardées même plus petites


def read_dbf(path: pathlib.Path) -> list[dict[str, str]]:
    data = path.read_bytes()
    count, header_size, record_size = struct.unpack("<IHH", data[4:12])
    fields = []
    offset = 32
    while data[offset] != 0x0D:
        fields.append((data[offset:offset + 11].split(b"\0")[0].decode(), data[offset + 16]))
        offset += 32
    rows = []
    for i in range(count):
        record = data[header_size + i * record_size:header_size + (i + 1) * record_size]
        position = 1
        row = {}
        for name, length in fields:
            row[name] = record[position:position + length].decode("utf-8", "replace").strip()
            position += length
        rows.append(row)
    return rows


def printable(name: str) -> str:
    """Ramène le nom aux caractères présents dans les polices de l'objet (ASCII et Latin-1)."""
    out = ""
    for char in name.replace("ʻ", "'").replace("Đ", "D").replace("đ", "d"):
        if ord(char) < 0x100:
            out += char
        else:
            out += "".join(c for c in unicodedata.normalize("NFKD", char) if ord(c) < 0x80)
    return out


def main() -> None:
    cities = []
    for row in read_dbf(pathlib.Path(sys.argv[1])):
        latitude, longitude, population = float(row["LATITUDE"]), float(row["LONGITUDE"]), float(row["POP_MAX"])
        capital = row["ADM0CAP"] == "1"
        if abs(latitude) > MAX_LATITUDE:
            continue
        if population < (MIN_CAPITAL_POPULATION if capital else MIN_POPULATION):
            continue
        name = printable(row["NAME_FR"] or row["NAME"])
        cities.append((-population, name, round(latitude * 100), round(longitude * 100)))
    cities.sort()  # les plus peuplées d'abord

    out = [
        "// Généré par tools/make_city_data.py à partir de Natural Earth (domaine public). Ne pas modifier à la main.",
        '#include "cities.h"',
        "",
        "namespace cupola {",
        "",
        f"const int kCityCount = {len(cities)};",
        "const City kCities[] = {",
    ]
    for population, name, latitude, longitude in cities:
        thousands = min(65535, round(-population / 1000))
        escaped = name.replace("\\", "\\\\").replace('"', '\\"')
        out.append(f'    {{{latitude}, {longitude}, {thousands}, "{escaped}"}},')
    out += ["};", "", "}  // namespace cupola", ""]
    (ROOT / "lib/cupola_core/src/cities_data.cpp").write_text("\n".join(out), encoding="utf-8")
    print(f"{len(cities)} villes")


if __name__ == "__main__":
    main()
