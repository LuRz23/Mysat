#!/usr/bin/env python3
"""Prépare une mise à jour à distance : compile, puis écrit le firmware et son manifeste.

    python tools/release.py             (adresse par défaut : https://xmasat.web.app)

Produit dans hosting/ota/, le dossier publié par Firebase Hosting :
    firmware-<version>.bin   servi à l'adresse <base>/ota/firmware-<version>.bin
    manifest.json            servi à l'adresse <base>/ota/manifest.json (= CUPOLA_OTA_MANIFEST_URL)

Le manifeste est signé avec ota_private_key.pem (créée par tools/keygen.py).
Il reste à publier avec : firebase deploy --only hosting

La version est lue dans platformio.ini (CUPOLA_VERSION) : pensez à l'augmenter avant chaque publication,
l'objet n'installe qu'une version strictement plus récente que la sienne.
"""
import hashlib
import json
import pathlib
import re
import shutil
import subprocess
import sys

try:
    from cryptography.hazmat.primitives import hashes, serialization
    from cryptography.hazmat.primitives.asymmetric import ec
except ImportError:
    sys.exit("Paquet manquant : lancez d'abord  python -m pip install cryptography")

ROOT = pathlib.Path(__file__).resolve().parent.parent


def main() -> None:
    base = (sys.argv[1] if len(sys.argv) > 1 else "https://xmasat.web.app").rstrip("/")
    if not base.startswith("https://"):
        sys.exit("usage : release.py [https://adresse/de/base]")
    private = ROOT / "ota_private_key.pem"
    if not private.exists():
        sys.exit("ota_private_key.pem introuvable : lancez d'abord  python tools/keygen.py")
    version = re.search(r'CUPOLA_VERSION="([0-9]+\.[0-9]+\.[0-9]+)"', (ROOT / "platformio.ini").read_text(encoding="utf-8")).group(1)

    subprocess.run([sys.executable, "-m", "platformio", "run", "-e", "matouch"], cwd=ROOT, check=True)
    built = ROOT / ".pio/build/matouch/firmware.bin"
    dist = ROOT / "hosting/ota"
    dist.mkdir(parents=True, exist_ok=True)
    name = f"firmware-{version}.bin"
    shutil.copyfile(built, dist / name)
    digest = hashlib.sha256(built.read_bytes()).hexdigest()
    # Même texte que otaSignedMessage() dans lib/cupola_core/src/ota.cpp.
    message = f"cupola-ota:{version}:{digest}".encode()
    key = serialization.load_pem_private_key(private.read_bytes(), password=None)
    signature = key.sign(message, ec.ECDSA(hashes.SHA256()))  # format DER, comme attendu par le firmware
    manifest = {"version": version, "url": f"{base}/ota/{name}", "sha256": digest, "signature": signature.hex()}
    (dist / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    print(f"hosting/ota/{name} ({built.stat().st_size // 1024} Ko)")
    print(json.dumps(manifest, indent=2))


if __name__ == "__main__":
    main()
