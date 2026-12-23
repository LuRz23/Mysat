// Clé publique qui authentifie les mises à jour à distance.
// Fichier écrit par `python tools/keygen.py`. Tant que la clé est vide, l'objet refuse
// toute mise à jour à distance. La clé privée correspondante ne doit JAMAIS être dans le dépôt.
#pragma once

static const char kOtaPublicKeyPem[] =
    "-----BEGIN PUBLIC KEY-----\n"
    "MFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAEjA7LKGucrbSQNeVFkBwddCmx0v45\n"
    "7GzSPe6oB9mvane7cQc46JUUkKok/ik2gYD1++bB9BnhGsh87eMrJoSuvw==\n"
    "-----END PUBLIC KEY-----\n";
