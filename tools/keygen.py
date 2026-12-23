#!/usr/bin/env python3
"""Crée la paire de clés qui authentifie les mises à jour à distance. À lancer une seule fois.

    python tools/keygen.py        (demande le paquet Python « cryptography »)

- ota_private_key.pem : clé privée, à la racine du dépôt, ignorée par git. À SAUVEGARDER hors du
  dépôt : sans elle, plus aucune mise à jour à distance n'est possible (il faudrait reflasher par USB).
- src/ota_pubkey.h : clé publique, compilée dans le firmware. À committer.
"""
import pathlib
import sys

try:
    from cryptography.hazmat.primitives import serialization
    from cryptography.hazmat.primitives.asymmetric import ec
except ImportError:
    sys.exit("Paquet manquant : lancez d'abord  python -m pip install cryptography")

ROOT = pathlib.Path(__file__).resolve().parent.parent
PRIVATE = ROOT / "ota_private_key.pem"
HEADER = ROOT / "src/ota_pubkey.h"


def main() -> None:
    if PRIVATE.exists():
        sys.exit(f"{PRIVATE.name} existe déjà : je ne l'écrase pas. Supprimez-le à la main pour changer de clé.")
    key = ec.generate_private_key(ec.SECP256R1())
    PRIVATE.write_bytes(
        key.private_bytes(
            serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8, serialization.NoEncryption()
        )
    )
    PRIVATE.chmod(0o600)
    public = key.public_key().public_bytes(
        serialization.Encoding.PEM, serialization.PublicFormat.SubjectPublicKeyInfo
    ).decode()
    lines = "\n".join(f'    "{line}\\n"' for line in public.strip().splitlines())
    HEADER.write_text(
        encoding="utf-8",
        data="// Clé publique qui authentifie les mises à jour à distance.\n"
        "// Fichier écrit par `python tools/keygen.py`. Tant que la clé est vide, l'objet refuse\n"
        "// toute mise à jour à distance. La clé privée correspondante ne doit JAMAIS être dans le dépôt.\n"
        "#pragma once\n\n"
        f"static const char kOtaPublicKeyPem[] =\n{lines};\n",
    )
    print(f"Clé privée : {PRIVATE} (à sauvegarder hors du dépôt, ne jamais la committer)")
    print(f"Clé publique : {HEADER} (à committer, puis flasher le firmware)")


if __name__ == "__main__":
    main()
