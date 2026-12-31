# Cupola — objet « Satellite MTG-I2 »

Objet de bureau sur MaTouch ESP32-S3 Rotary 2.1" avec anneau NeoPixel 24 LED :
il montre la Terre vue par Meteosat, pointe vers MTG-I2, suit l'ISS et montre la Terre qu'elle survole. Il
affiche aussi en direct les autres canaux de MTG, ses éclairs, le Soleil et la Terre vue par d'autres satellites.

> [!IMPORTANT]
> **Mise à jour du 31/12/2026 (version 0.1.1) : correction d'une faille de sécurité.**
>
> Pour régler le Wi-Fi, l'objet ouvre son propre réseau, `Cupola-XXXX`. Jusqu'à la version 0.1.0, ce réseau n'avait pas
> de mot de passe : tant que l'écran affichait « Bonjour ! » et le QR code, quelqu'un à portée pouvait remplacer le
> programme de l'objet et récupérer le mot de passe du Wi-Fi. Depuis la 0.1.1, il a un mot de passe, neuf à chaque
> ouverture et affiché seulement sur l'écran, et la page de réglage refuse tout programme. Avec le QR code, rien ne
> change pour l'utilisateur : le code contient le mot de passe.
>
> - **Un objet resté en 0.1.0 garde la faille.** Sa version s'affiche avec un appui long sur la couronne, puis
>   « Réseau ». Mettez-le à jour ; d'ici là, ne laissez pas le QR code affiché, et ne le mettez pas sur le réseau d'une
>   entreprise.
> - **Dans une entreprise, une école ou un fablab**, demandez l'accord du service informatique, quelle que soit la
>   version. Pour montrer l'objet, le partage de connexion d'un téléphone suffit.
> - **Si vous construisez le vôtre**, changez l'adresse et la clé des mises à jour à distance. Avec celles de ce
>   dépôt, il installe tout seul les versions publiées par l'auteur : voir
>   [Mise à jour à distance](#mise-à-jour-à-distance).

- Cahier des charges : [docs/BRIEF-FIRMWARE.md](docs/BRIEF-FIRMWARE.md)
- Matériel, câblage et liste de courses : [docs/MATERIEL.md](docs/MATERIEL.md)
- Vérifications à faire à la réception du matériel : [docs/MISE-EN-ROUTE.md](docs/MISE-EN-ROUTE.md)
- **Dossier de montage complet** (plaques, câbles, impression, ordre de montage, contrôles) :
  [docs/montage-cupola.pdf](docs/montage-cupola.pdf). `docs/cablage-cupola.pdf` est le premier schéma, remplacé.
- Boîtier imprimé en 3D : [cad/README.md](cad/README.md), fichiers à imprimer dans `cad/out/`
- **Notice d'utilisation** (pour la personne qui reçoit l'objet : modes, gestes, réglages, dépannage) :
  [docs/notice-cupola.pdf](docs/notice-cupola.pdf), pour la version 0.1.1. Un objet resté en 0.1.0 suit
  [l'ancienne notice](docs/notice-cupola-0.1.0.pdf). La source est dans `docs/notice/`.

## Organisation

| Dossier | Contenu |
|---|---|
| `lib/cupola_core/` | Logique sans dépendance matérielle : astronomie, orbites (SGP4), passages, Lune et planètes, catalogue d'étoiles, URL des images, vue sous l'ISS, onglets en direct (`feeds`), anneau, gestionnaire de modes, réglages. |
| `lib/cupola_ui/` | Interface LVGL : les modes et leurs écrans. Même code sur la carte et dans le simulateur. |
| `test/` | Tests unitaires du cœur, exécutés sur PC. |
| `sim/`, `tools/preview.py` | Simulateur sans fenêtre et script qui produit des captures (écran rond + anneau). |
| `src/` | Firmware ESP32 : écran, couronne, anneau, réseau. `feed_decode` (décodage des images des onglets en direct) est aussi compilé dans le simulateur. |
| `tools/make_photo_index.py`, `.github/workflows/photo-index.yml` | Index quotidien des photos d'astronautes (`hosting/photos/index.txt`), fait sur GitHub avec le secret `NASA_EOL_KEY`. À mettre en ligne avec `firebase deploy --only hosting`. |
| `partitions.csv` | Flash 16 Mo : deux emplacements d'application pour l'OTA, plus LittleFS. |

## Commandes

```bash
pio test -e native
```

```bash
python tools/preview.py
```

```bash
pio run -e matouch -t upload
```

## Onglets en direct

Trois modes s'ajoutent après la carte du ciel. Dans chacun, un appui sur la couronne ou sur l'écran
prend le mode en main (cadre ambre) : la couronne choisit alors la vue, et l'anneau montre laquelle.
Un nouvel appui, un appui long ou 20 secondes sans y toucher rendent la couronne au changement de mode.

| Mode | Vues | Source | Anneau |
|---|---|---|---|
| Canaux MTG | couleurs vraies, infrarouge 10,5 µm, type de nuages, poussières, éclairs sur l'Europe, éclairs sur l'Afrique | EUMETView (FCI et Lightning Imager de MTG-I1) | sur les éclairs, les LED scintillent dans la direction réelle des orages vus de la maison |
| Soleil | visible, 171 Å, 193 Å, 304 Å, coronographes C2 et C3 | NASA SDO, ESA/NASA SOHO | respire dans la couleur de la longueur d'onde ; LED blanche vers le Soleil s'il est levé |
| Terres | Meteosat, GOES-19, Himawari-9, DSCOVR | EUMETSAT, NOAA, JMA, NASA EPIC | l'équateur vu comme une carte : un point par satellite à sa longitude, le Soleil en doré |

Une seule vue est téléchargée à la fois, celle qui est à l'écran, et rien n'est téléchargé quand
aucun de ces modes n'est affiché. La liste des vues, leurs adresses et leur recadrage sont dans
`lib/cupola_core/src/feeds.cpp`.

## Mise à jour à distance

L'objet lit régulièrement le manifeste `https://xmasat.web.app/ota/manifest.json` (Firebase Hosting)
et installe le firmware annoncé s'il est strictement plus récent que le sien.

**Dans ce dépôt, cette adresse et la clé publique sont celles de l'auteur.** Avant de flasher votre propre objet,
choisissez :

- aucune mise à jour à distance : supprimez la ligne `CUPOLA_OTA_MANIFEST_URL` de `platformio.ini` ;
- vos propres mises à jour : mettez votre adresse sur cette ligne, et créez vos clés comme ci-dessous.

Les outils demandent Python 3 et les paquets `cryptography` et `platformio`
(`python -m pip install cryptography platformio`), plus Node.js pour l'outil Firebase
(`npm install -g firebase-tools`).
Sous Windows, la commande est `python` ou `py`, pas `python3`.

Une seule fois, pour créer les clés qui authentifient les mises à jour :

```bash
python tools/keygen.py
```

Cela écrit `src/ota_pubkey.h` (clé publique, à committer puis flasher) et `ota_private_key.pem`
(clé privée, ignorée par git). **Sauvegardez la clé privée hors du dépôt** : sans elle, plus aucune
mise à jour à distance n'est possible et il faudrait reflasher l'objet par USB.

Pour publier une version :

1. augmenter `CUPOLA_VERSION` dans `platformio.ini` ;
2. lancer `python tools/release.py` ;
3. publier avec `firebase deploy --only hosting` (le dossier `hosting/` est public sur Internet).

Sécurités en place :

- le manifeste est signé (ECDSA P-256) : la signature lie la version à l'empreinte SHA-256 du firmware,
  et l'objet refuse tout manifeste non signé par votre clé ;
- un firmware reçu par le réseau démarre à l'essai, et n'est confirmé que s'il parvient à relire le
  manifeste dans les dix minutes ; sinon l'objet revient tout seul à la version précédente ;
- tant que `src/ota_pubkey.h` contient une clé vide, toute mise à jour à distance est refusée ;
- depuis la 0.1.1, le réseau de réglage du Wi-Fi a un mot de passe et sa page refuse tout programme : la signature ne se
  contourne plus par là.

## État

- Testé sur PC : le cœur (84 tests), dont SGP4 sur le cas de référence officiel.
- Vu dans le simulateur : configuration Wi-Fi, « Vue par MTG-I1 » (trois zooms, remonter le temps, déplacement), « Mon satellite », « ISS » (attente, équipage, alerte, passage), carte du ciel, menu rapide, veilleuse, mise à jour, et les seize vues des onglets en direct, décodées par le code de la carte à partir des vrais fichiers des serveurs.
- Vérifié sur PC avec les vrais fichiers du serveur : les décodeurs d'images du firmware (JPEGDEC, PNGdec).
- Vérifié dans un navigateur contre un faux objet : la page `cupola.local`, y compris la demande de mot de passe.
- Vérifié sur PC avec la même bibliothèque que la carte (mbedTLS 2.28) : le contrôle de signature des mises à jour, y compris sur le manifeste réellement publié.
- Vérifié sur PC, **pas encore sur la carte** (31 décembre) : le réseau de réglage protégé de la 0.1.1. Le vrai code de la
  page de réglage, exécuté avec une radio simulée, refuse un programme qu'on lui envoie ; celui de la 0.1.0 l'installait.
  À essayer sur la carte : étape 3 de [docs/MISE-EN-ROUTE.md](docs/MISE-EN-ROUTE.md).
- Vérifié sur la carte (4 décembre) : téléversement par USB, écran (net, centré, bonnes couleurs), portail Wi-Fi,
  connexion à la box, reconnexion seule après coupure, vue « Disque complet ». Le reste de
  [docs/MISE-EN-ROUTE.md](docs/MISE-EN-ROUTE.md) est à suivre à partir de l'étape 2.
- Onglets en direct, non vérifié : le comportement sur plusieurs jours (retards de publication, pannes des serveurs), et la mémoire de la carte pendant un téléchargement HTTPS.
- Non vérifié faute d'accès : les passages de l'ISS face à Heavens-Above, et le service d'équipage (Open Notify).
- Pas encore fait : relais Firebase, vérification des certificats HTTPS, déplacement tactile dans la carte du ciel.
