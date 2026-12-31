# Brief firmware — « Satellite MTG-I2 »

## Contexte
Objet de bureau en hommage au satellite météo **MTG-I2**
(lancé le 27/08/2026, Ariane 6 VA270, géostationnaire, prévu à 9,5° Est, mise en service officielle prévue au T2 2027).
L'objet montre ce que voit le satellite, suit l'ISS, et doit rester joli et fiable dans une maison, y compris avec des enfants.

- **Échéance** : objet fonctionnel vers le 18-20 décembre, avec rodage de quelques jours.
- **Principe** : livrer une V1 solide à Noël, puis ajouter des modes par mise à jour OTA.
- **Langue de l'interface** : français.

## Matériel

### MaTouch ESP32-S3 Rotary 2.1" (Makerfabs MTE21RO)
- ESP32-S3-WROOM-1, flash 16 Mo, PSRAM 8 Mo (OPI), USB natif (pas de puce UART).
- Écran IPS rond 480×480, ST7701S, RGB565 + init SPI 3 fils.
- Tactile CST826 en I2C.
- Couronne encodeur et bouton d'appui.
- Repo de référence : `github.com/Makerfabs/MaTouch-ESP32-S3-Rotary-IPS-Display-with-Touch-2.1-ST7701`
  (exemples `fw_test_v2`, `fs_test`, dossier PlatformIO, schéma dans `hardware/`).
- Makerfabs indique : core ESP32 Arduino 2.0.6 à 2.0.10, « GFX Library for Arduino » 1.3.1, `mf_Lvgl` (LVGL 8.3.2 modifié).
  **À valider** : compatibilité avec un core récent, sinon figer les versions.

### Anneau NeoPixel 24 LED (Adafruit 1586, WS2812B, Ø66 mm)
- 1 seul fil de données.

### Alimentation
- USB-A 5 V / 3 A, câble USB-A vers USB-C.

### Brochage

| Fonction | GPIO | Remarque |
|---|---|---|
| I2C (tactile) | SDA 17, SCL 18 | |
| Rétroéclairage | 38 | |
| Encodeur | CLK 13, DT 10 | INPUT_PULLUP |
| Bouton couronne | 14 | |
| **NeoPixel DIN** | **44 (RX, connecteur UART J2)** | RX plutôt que TX, à cause des messages de démarrage sur TX |
| Libre | 43 (TX, J2) | réserve |
| Alim anneau | +3V3 de J2 (plan A) ou 5 V externe (plan B) | à tester à la réception |

- Luminosité de l'anneau plafonnée à environ 30 %.
- **Pas de RTC** sur le MaTouch : l'heure vient du NTP.

## Paramètres de config (modifiables via la page locale)
- Lieu : **Cannes**, lat 43.5528° N, lon 7.0174° E, altitude environ 25 m, fuseau Europe/Paris.
- Satellite principal : **MTG-I2 (Meteosat-14)**, COSPAR **2026-198A**, NORAD **100530** (source secondaire, à confirmer sur Celestrak),
  position prévue à 9,5° E. Requête Celestrak robuste : `gp.php?INTDES=2026-198&FORMAT=tle` (ou `CATNR=100530`).
  Attention : le NORAD à 6 chiffres ne tient pas dans le format TLE classique. Prévoir le format OMM/JSON (`FORMAT=json`) si le TLE pose problème.
- Vue depuis Cannes (calcul pour 9,5° E) : **azimut ≈ 176° (plein sud), élévation ≈ 40°, distance ≈ 37 800 km**.
  À recalculer depuis les éléments orbitaux réels, car la position finale peut différer pendant la recette.
- Satellites suivis : ISS (NORAD 25544) et liste optionnelle d'autres numéros NORAD.
- Orientation : décalage du nord de l'anneau (LED 0 ↔ nord), pour caler la base dans la pièce.
- Veille nuit : plage horaire, écran éteint ou très atténué, anneau éteint.
- Luminosités de l'écran et de l'anneau.
- Modes actifs et leur ordre.

## Interactions
Une seule règle, comme une montre :
- **Tourner la couronne** : changer de mode, avec retour visuel sur l'anneau. En arrivant sur un mode,
  une consigne rappelle quelques secondes ce que fait un appui.
- **Appui court** : l'action du mode (équipage de l'ISS, constellations, photo d'astronaute). Sur la vue
  Terre et les onglets, il « prend en main » le mode : cadre ambre et consigne permanente, la couronne
  remonte le temps (Terre) ou choisit la vue (onglets) ; ensuite l'appui change de zoom (Terre) ou
  termine (onglets).
- **Appui long** : rend la main pendant une prise en main ; sinon, menu rapide (luminosité, veille,
  infos réseau).
- **Tactile** : toucher = appuyer, balayer = tourner ; glisser déplace les vues zoomées.
- **Écran en veille** : le premier geste ne fait que le rallumer.
- **Inactivité** : fin de la prise en main après 20 secondes ; retour au mode par défaut après X minutes.

## Modes V1 (pour Noël)

### 1. « Vue de MTG » (mode par défaut)
- Image EUMETView en WMS GetMap, couche `mtg_fd:rgb_geocolour` :
  `https://view.eumetsat.int/geoserver/wms?service=WMS&version=1.3.0&request=GetMap&layers=mtg_fd:rgb_geocolour&styles=&crs=EPSG:4326&bbox=LATMIN,LONMIN,LATMAX,LONMAX&width=480&height=480&format=image/jpeg`
- Rafraîchissement toutes les 10 min. Timeout de 90 s, car le serveur est lent. On garde la dernière image en cache.
- La bbox respecte le ratio : largeur en longitude ≈ hauteur en latitude ÷ cos(lat). Elle est centrée sur le lieu réglé, avec un point lumineux sur la ville.
- Appui ou tactile : 2-3 niveaux de zoom (Europe, France, région).
- Au démarrage : **première image de MTG-I2** (disque complet du 20/10/2026, 10h45 UTC) stockée en LittleFS.
  Crédit « ESA/EUMETSAT » affiché quelque part.
- Plus tard : basculer vers les données MTG-I2 quand elles seront publiques (paramètre côté config ou relais).

### 2. « Mon satellite » (MTG-I2)
- Calcul de l'azimut et de l'élévation de MTG-I2 depuis le lieu réglé. Le satellite est fixe dans le ciel : une LED reste allumée dans sa direction.
- Animations sur l'anneau : pulsation et ondes de « signal », balayage au rythme du scan rapide (2,5 min), LED dorée du soleil qui fait le tour en 24 h.
- Éclipses : extinction douce quand MTG-I2 est dans l'ombre de la Terre, autour des équinoxes, calculée.
- Écran : nom, distance (environ 38 000 km), jours en orbite, km parcourus (environ 3,07 km/s), temps de trajet du signal.
- Le 27/08 à 22h11 : animation d'anniversaire de lancement.

### 3. ISS
- Calcul SGP4 sur l'ESP32 (bibliothèque `Sgp4` de Hopperpop).
- TLE depuis Celestrak (`gp.php?CATNR=25544&FORMAT=tle`), une fois par jour, avec le dernier TLE gardé en flash.
- Hors passage : compte à rebours du prochain passage, avec l'anneau qui se remplit.
- Pendant un passage : la LED suit l'azimut, la luminosité suit l'élévation, l'écran affiche l'élévation et l'heure.
- Option : signaler uniquement les **passages visibles** (ISS éclairée et ciel sombre).
- Un passage visible **prend la main** sur les autres modes, avec une alerte douce 5 min avant.

### 4. Carte du ciel (V1 si le temps le permet, sinon V1.1)
- Étoiles brillantes (catalogue d'environ 3 000 étoiles en flash), constellations, Lune et planètes à l'heure réelle.
- ISS en point mobile, MTG-I2 marqué fixe.

### 5. « Sous l'ISS »
- La Terre à la verticale de la station, nord en haut, sur environ 2 700 km de haut. La station avance
  sur l'image, avec sa trace au sol ; l'image est renouvelée toutes les 2 min.
- Images du service GIBS de la NASA, sans clé : vue satellite de la veille le jour (VIIRS NOAA-20),
  lumières des villes la nuit. Ce ne sont pas des photos prises depuis la station.
- Grandes villes nommées sur l'image, annonce de la prochaine ville survolée (« Lisbonne dans 3 min »),
  sinon coordonnées ; compte à rebours du prochain lever ou coucher de soleil au sol sous la station.
- Les images ne sont téléchargées que tant que le mode est à l'écran.
- Photos d'astronautes : quand la station passe à moins de 600 km d'un lieu photographié depuis l'ISS,
  l'écran propose « Appuyer : photo d'astronaute ». Un appui télécharge la photo (640 px, serveur de
  la NASA, sans clé) et l'affiche ; un second appui, ou une minute, ramène à la carte.
- L'index des photos (`hosting/photos/index.txt`, une photo par case de 4° × 4°, environ 800 lignes)
  est refait chaque nuit par `tools/make_photo_index.py` sur GitHub Actions, avec la clé d'API de la
  base « Gateway to Astronaut Photography of Earth » rangée dans le secret `NASA_EOL_KEY` (jamais
  dans le dépôt ni dans l'objet). L'objet le relit une fois par jour sur l'hébergement et en garde
  une copie en flash.
- Mentions demandées par la NASA : numéro de la photo et provenance affichés avec chaque photo
  (« NASA Johnson Space Center ») ; en cas de diffusion publique, citer « Image courtesy of the Earth
  Science and Remote Sensing Unit, NASA Johnson Space Center » et https://eol.jsc.nasa.gov. Pas de
  logo NASA, rien qui laisse croire à un soutien de la NASA.

## Modes V2 (après Noël, en OTA)
- Soleil en direct (images SDO de la NASA).
- Météo spatiale : indice Kp de la NOAA, alerte aurore.
- Prochain lancement (Launch Library 2), avec compte à rebours.
- Image astronomique du jour de la NASA (APOD), recadrée en rond.
- Éclairs en direct sur l'Europe (Blitzortung, puis Lightning Imager MTG si accessible).
- « Coucou » : message ou photo envoyé depuis un téléphone via Firebase, avec une vague de couleur sur l'anneau.
- Mini web app (PWA) sur Firebase pour les messages et la gestion OTA.

## Socle technique
- **Framework** : PlatformIO (ou Arduino IDE), en partant de l'exemple Makerfabs. LVGL pour l'interface, framebuffer en PSRAM.
- **Wi-Fi** : WiFiManager (portail captif au premier démarrage). Depuis la 0.1.1, ce réseau de réglage a un mot de passe,
  neuf à chaque ouverture et affiché à l'écran, et sa page refuse tout programme.
- **Heure** : NTP (`fr.pool.ntp.org`, puis `pool.ntp.org`), fuseau Europe/Paris.
- **Page locale** : `http://cupola.local` (mDNS) pour la config, stockée en NVS ou en JSON dans LittleFS.
- **OTA** : ArduinoOTA en local, plus une mise à jour HTTP depuis une URL pour plus tard.
- **Architecture** : un gestionnaire de modes (`init`, `enter`, `update`, `exit`, `onEncoder`, `onTouch`).
  Les tâches réseau tournent en arrière-plan sur le cœur 0, l'interface sur le cœur 1. Pas de blocage de l'interface pendant un téléchargement.
- **Cache** : dernière image, dernier TLE, dernières données. L'objet doit rester joli **hors ligne**.
- **Robustesse** : watchdog, reconnexion Wi-Fi automatique, journal d'erreurs léger consultable sur la page locale.
- **Pas de marquage** : légère rotation ou décalage des éléments fixes de l'interface.

## Ordre de développement et critères de validation
1. **Matériel** : exemple Makerfabs flashé (écran, tactile, couronne). Puis l'anneau sur IO44 en 3,3 V, test des couleurs. → Tout répond.
2. **Socle** : Wi-Fi via WiFiManager, NTP, page `cupola.local`, OTA, gestionnaire de modes vide navigable à la couronne. → On change de mode sans flasher par USB.
3. **Vue de MTG** : téléchargement, cache, zoom, image de démarrage. → L'image s'affiche, se rafraîchit, survit à une coupure réseau.
4. **Mon satellite** : calculs et animations de l'anneau. → La LED pointe dans la bonne direction, vérifié à la boussole.
5. **ISS** : SGP4, TLE, passages, prise de main. → Les passages correspondent à Heavens-Above ou à une appli de référence.
6. **Finitions** : veille nuit, luminosité, textes, test de 72 h sans plantage.
7. Carte du ciel, si on est dans les temps.

## Points à vérifier en début de projet
- Versions des bibliothèques Makerfabs face à un core ESP32 récent.
- NORAD 100530 de MTG-I2 à confirmer sur Celestrak, et choix du format TLE ou OMM.
- Disponibilité et délai de la couche `mtg_fd:rgb_geocolour`.
- Anneau en 3,3 V : OK ou passage au 5 V externe (plan B : câble USB coupé et chargeur 2 ports).
