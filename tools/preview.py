#!/usr/bin/env python3
"""Génère des captures de l'interface sans la carte.

Compile le simulateur, télécharge les vraies images (EUMETView, NASA), fait tourner
l'interface et compose chaque scène (écran rond + anneau de LED) en PNG.

    python3 tools/preview.py [dossier_de_sortie]
"""
import math
import pathlib
import subprocess
import sys
import time
import urllib.request

from PIL import Image, ImageChops, ImageDraw, ImageFilter

ROOT = pathlib.Path(__file__).resolve().parent.parent
SIM = ROOT / ".pio/build/sim" / ("program.exe" if sys.platform == "win32" else "program")
SIZE = 480
ISS_URL = "https://celestrak.org/NORAD/elements/gp.php?CATNR=25544&FORMAT=json"


def fetch_raw(url: str, dest: pathlib.Path, disk: bool) -> None:
    """Télécharge une image et l'enregistre en RGB565 brut, comme le fera le décodeur de la carte."""
    with urllib.request.urlopen(url, timeout=120) as response:
        jpeg = dest.with_suffix(".jpg")
        jpeg.write_bytes(response.read())
    image = Image.open(jpeg).convert("RGB").resize((SIZE, SIZE))
    if disk:  # le serveur met du blanc hors du disque terrestre : on le passe en noir
        mask = Image.new("L", (SIZE, SIZE), 0)
        ImageDraw.Draw(mask).ellipse((5, 5, SIZE - 6, SIZE - 6), fill=255)
        image = Image.composite(image, Image.new("RGB", (SIZE, SIZE)), mask)
    out = bytearray()
    for r, g, b in image.get_flattened_data():
        value = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)
        out += value.to_bytes(2, "little")
    dest.write_bytes(out)


def fetch_native(url: str, dest: pathlib.Path) -> None:
    """Télécharge une photo et l'enregistre en RGB565 à sa taille d'origine, avec ses dimensions à côté."""
    with urllib.request.urlopen(url, timeout=120) as response:
        jpeg = dest.with_suffix(".jpg")
        jpeg.write_bytes(response.read())
    image = Image.open(jpeg).convert("RGB")
    out = bytearray()
    for r, g, b in image.get_flattened_data():
        out += (((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)).to_bytes(2, "little")
    dest.write_bytes(out)
    dest.with_suffix(".size").write_text(f"{image.width} {image.height}\n")


def fetch_feed(url: str, dest: pathlib.Path) -> None:
    """Télécharge le fichier d'un onglet en direct tel quel : c'est le simulateur qui le décode,
    avec le code de la carte. L'heure de l'image est notée à côté, dans un fichier .date."""
    with urllib.request.urlopen(url, timeout=120) as response:
        data = response.read()
        date = response.headers.get("Last-Modified", "")
    if dest.suffix == ".epic":  # DSCOVR : la liste donne l'adresse et l'heure de la dernière image
        dest.write_bytes(data)
        url, date = subprocess.run([SIM, "epic", dest], check=True, capture_output=True, text=True).stdout.split()
        with urllib.request.urlopen(url, timeout=120) as response:
            data = response.read()
    dest.with_suffix(".bin").write_bytes(data)
    dest.with_suffix(".date").write_text(date)


def compose(ppm: pathlib.Path, ring_file: pathlib.Path, dest: pathlib.Path) -> None:
    scale = 2
    canvas_size = 720 * scale
    center = canvas_size // 2
    canvas = Image.new("RGB", (canvas_size, canvas_size), (14, 15, 18))
    draw = ImageDraw.Draw(canvas)

    body = 268 * scale
    draw.ellipse((center - body, center - body, center + body, center + body), fill=(34, 36, 42))

    screen = Image.open(ppm).convert("RGB").resize((SIZE * scale, SIZE * scale), Image.LANCZOS)
    mask = Image.new("L", screen.size, 0)
    ImageDraw.Draw(mask).ellipse((0, 0, screen.size[0] - 1, screen.size[1] - 1), fill=255)
    canvas.paste(screen, (center - SIZE * scale // 2, center - SIZE * scale // 2), mask)

    leds = [tuple(int(v) for v in line.split()) for line in ring_file.read_text().splitlines()]
    glow = Image.new("RGB", canvas.size)
    glow_draw = ImageDraw.Draw(glow)
    radius = 312 * scale
    for i, color in enumerate(leds):
        angle = 2 * math.pi * i / len(leds)  # LED 0 en haut (nord), sens horaire
        x = center + radius * math.sin(angle)
        y = center - radius * math.cos(angle)
        r = 9 * scale
        draw.rounded_rectangle((x - r, y - r, x + r, y + r), radius=3 * scale, fill=(46, 48, 54))
        if any(color):
            g = 26 * scale
            glow_draw.ellipse((x - g, y - g, x + g, y + g), fill=color)
            draw.ellipse((x - r * 0.7, y - r * 0.7, x + r * 0.7, y + r * 0.7), fill=color)
    glow = glow.filter(ImageFilter.GaussianBlur(14 * scale))
    canvas = ImageChops.add(canvas, glow)
    canvas.save(dest)


def main() -> None:
    out = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / ".pio/preview"
    out.mkdir(parents=True, exist_ok=True)
    subprocess.run([sys.executable, "-m", "platformio", "run", "-e", "sim", "-s"], cwd=ROOT, check=True)

    now = str(int(time.time()))
    try:  # éléments orbitaux réels de l'ISS ; sinon le simulateur utilise une orbite de démonstration
        with urllib.request.urlopen(ISS_URL, timeout=30) as response:
            (out / "iss.json").write_bytes(response.read())
    except Exception as error:
        print(f"ISS : éléments réels indisponibles ({error})")

    index = ROOT / "hosting/photos/index.txt"  # photos d'astronautes : l'index publié avec l'objet
    if index.exists():
        (out / "photos.txt").write_bytes(index.read_bytes())
    wanted = subprocess.run([SIM, "urls", now, str(out)], check=True, capture_output=True, text=True).stdout.splitlines()
    for line in wanted:
        name, url = line.split(" ", 1)
        try:
            if name.endswith(".native"):
                fetch_native(url, out / name)
            elif name.endswith(".raw"):
                fetch_raw(url, out / name, disk=(name == "zoom0.raw"))
            else:  # onglets en direct : fichier brut, décodé par le simulateur comme sur la carte
                fetch_feed(url, out / name)
        except Exception as error:  # hors ligne : la scène affichera « Image en attente »
            print(f"{name} : téléchargement impossible ({error})")

    for old in list(out.glob("*.ppm")) + list(out.glob("*.ring")) + list(out.glob("[0-9a-z]-*.png")):
        old.unlink()
    subprocess.run([SIM, "render", now, str(out)], check=True)
    for ppm in sorted(out.glob("*.ppm")):
        compose(ppm, ppm.with_suffix(".ring"), ppm.with_suffix(".png"))
        print(ppm.with_suffix(".png"))


if __name__ == "__main__":
    main()
