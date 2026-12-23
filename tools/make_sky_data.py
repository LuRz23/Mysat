#!/usr/bin/env python3
"""Fabrique le catalogue d'étoiles et les tracés de constellations compilés dans le firmware.

Source : données du projet d3-celestial (licence BSD-3-Clause, https://github.com/ofrohn/d3-celestial).

    npm install d3-celestial
    python tools/make_sky_data.py node_modules/d3-celestial/data

Écrit lib/cupola_core/src/sky_data.cpp. À ne relancer que pour changer la magnitude limite.
"""
import json
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
LIMIT_MAG = 5.5


def main() -> None:
    data = pathlib.Path(sys.argv[1])
    stars = []
    for feature in json.loads((data / "stars.6.json").read_text())["features"]:
        mag = float(feature["properties"]["mag"])
        if mag > LIMIT_MAG:
            continue
        try:
            bv = float(feature["properties"]["bv"])
        except (TypeError, ValueError):
            bv = 0.6
        lon, lat = feature["geometry"]["coordinates"]
        ra = round((lon % 360.0) / 360.0 * 65536) % 65536
        dec = round(lat / 90.0 * 32767)
        stars.append((mag, ra, dec, max(0, min(255, round((mag + 2.0) * 25))), max(0, min(255, round((bv + 0.5) * 100)))))
    stars.sort()  # les plus brillantes d'abord

    lines = []
    count = 0
    for feature in json.loads((data / "constellations.lines.json").read_text())["features"]:
        for polyline in feature["geometry"]["coordinates"]:
            lines.append(len(polyline))
            for lon, lat in polyline:
                lines.append(round((lon % 360.0) / 360.0 * 65536) % 65536)
                lines.append(round(lat / 90.0 * 32767) & 0xFFFF)
            count += 1

    out = [
        "// Fichier généré par tools/make_sky_data.py : ne pas modifier à la main.",
        "// Données issues de d3-celestial (BSD-3-Clause, Olaf Frohn), elles-mêmes tirées du catalogue Hipparcos.",
        '#include "sky_data.h"',
        "",
        "namespace cupola {",
        "",
        f"const int kSkyStarCount = {len(stars)};",
        "const SkyStar kSkyStars[] = {",
    ]
    row = []
    for _, ra, dec, mag, bv in stars:
        row.append(f"{{{ra},{dec},{mag},{bv}}}")
        if len(row) == 6:
            out.append("    " + ",".join(row) + ",")
            row = []
    if row:
        out.append("    " + ",".join(row) + ",")
    out += ["};", "", f"const int kSkyLineCount = {count};", f"const int kSkyLineWords = {len(lines)};", "const uint16_t kSkyLines[] = {"]
    for i in range(0, len(lines), 16):
        out.append("    " + ",".join(str(v) for v in lines[i : i + 16]) + ",")
    out += ["};", "", "}  // namespace cupola", ""]
    (ROOT / "lib/cupola_core/src/sky_data.cpp").write_text("\n".join(out), encoding="utf-8")
    print(f"{len(stars)} étoiles jusqu'à la magnitude {LIMIT_MAG}, {count} tracés de constellations")


if __name__ == "__main__":
    main()
