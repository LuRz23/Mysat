# Mise en route, carte en main

Rien de ce firmware n'a encore tourné sur le matériel. Cette liste suit l'ordre du cahier des charges :
chaque étape dit quoi faire, ce qu'on doit voir, et quoi corriger si ce n'est pas le cas.
Cocher au fur et à mesure ; noter ce qui cloche pour le reporter.

## Avant de brancher

- [ ] `src/ota_pubkey.h` contient bien **votre** clé (celle du dépôt est celle de l'auteur : voir « Mise à jour à
  distance » dans le [README](../README.md)), et `ota_private_key.pem` est sauvegardée hors du dépôt.
- [ ] `python -m pip install platformio cryptography` est fait.
- [ ] Câblage conforme au dossier [montage-cupola.pdf](montage-cupola.pdf) (résumé dans [MATERIEL.md](MATERIEL.md)). **Ne pas brancher l'anneau pour le tout premier essai.**

## 1. La carte seule

```bash
python -m platformio run -e matouch -t upload
```

```bash
python -m platformio device monitor
```

- [ ] Le téléversement passe. Sinon : maintenir le bouton BOOT de la carte en la branchant, puis relancer.
- [ ] Le moniteur affiche `Cupola demarre`.
- [ ] **Écran** : l'écran « Bonjour ! » avec le QR code s'affiche, net et centré.
  - Image décalée, déchirée ou aux couleurs fausses : les réglages de la dalle sont dans `src/main.cpp`
    (objets `rgbpanel` et `gfx`), repris de l'exemple Makerfabs `fw_test_v2`.
  - Rouge et bleu inversés : c'est l'ordre des broches R et B dans `rgbpanel`.
- [ ] **Scintillement** : regarder l'écran pendant les téléchargements (étape 3). Des sauts d'image pendant
  l'activité Wi-Fi ou les écritures en flash sont le risque connu de ces dalles ; le signaler s'il gêne.

## 2. Couronne, bouton, tactile

Passer d'abord le Wi-Fi (étape 3), sinon l'écran de configuration garde la main.

- [ ] **Couronne** : tourner à droite passe de « Vue par MTG-I1 » à « Mon satellite », puis « ISS », puis « Carte du ciel ».
  - Sens inversé : dans `readEncoderDelta()` (`src/main.cpp`), échanger `1` et `-1`.
  - Deux modes sautés par cran, ou un cran sur deux ignoré : même fonction, c'est le comptage des fronts.
- [ ] **En arrivant sur un mode**, une consigne ambre rappelle quelques secondes ce que fait un appui.
- [ ] **Appui court** sur la vue Terre : un cadre ambre entoure l'écran (la couronne est « prise en main »),
  avec la consigne « Tourner : remonter le temps • Appuyer : zoom » et, dessous, « Appui long : retour ».
  Les appuis suivants changent de zoom
  (disque, Europe, France).
- [ ] **Appui long** (environ une seconde) : pendant la prise en main, la rend (cadre éteint, retour au
  direct) ; sinon, ouvre le menu rapide, qui se referme seul après 20 secondes.
- [ ] **Tactile, appui bref** sur la vue Terre : même effet qu'un appui sur la couronne.
- [ ] **Tactile, balayage** horizontal sur « Mon satellite » : change de mode.
  - Balayage qui part dans le mauvais sens, ou glissement qui déplace l'image à l'envers :
    les axes du tactile sont inversés, à corriger dans `readTouch()` (`src/main.cpp`).
- [ ] **Glissement** sur la vue Europe : l'image suit le doigt, puis se recharge autour du nouveau centre.

## 3. Wi-Fi, heure, page locale

Constaté sur la carte au premier essai, et corrigé dans le firmware : à pleine puissance, le réseau
`Cupola-XXXX` était à peine visible et ne donnait pas d'adresse (169.254.x.x sous Windows). La puissance
d'émission est réduite à 8,5 dBm et le portail est sur le canal 11. Le moniteur série affiche
les lignes `[radio]`, `[portail]` et `[wifi]` pour diagnostiquer ; `[portail]` doit dire « avec mot de passe ».
Ouvrir le moniteur avec `python -m platformio device monitor --port COM3` (numéro de port donné par
`python -m platformio device list`).
La carte ne gère que le Wi-Fi 2,4 GHz. Si le téléversement ne trouve aucun port, changer de câble USB-C :
certains ne transportent que le courant.

- [ ] Scanner le QR code : le téléphone rejoint le réseau `Cupola-XXXX` sans rien demander (le code porte le mot de
  passe) et la page de configuration s'ouvre. Si elle ne s'ouvre pas seule, aller sur `http://192.168.4.1`.
- [ ] Sans le QR code, depuis un autre appareil : le réseau `Cupola-XXXX` demande un mot de passe. Celui de l'écran,
  tirets compris, est accepté ; un autre est refusé.
- [ ] Depuis un appareil relié à ce réseau, `http://192.168.4.1/update` répond « Cupola n'installe que ses mises à
  jour signées. », sans formulaire d'envoi.
- [ ] Après saisie du Wi-Fi, l'écran « Bonjour ! » disparaît en moins d'une minute.
- [ ] Menu rapide → « Réseau » : le nom du Wi-Fi, l'adresse et le **mot de passe de l'objet** s'affichent.
- [ ] `http://cupola.local` s'ouvre depuis un ordinateur du même Wi-Fi (sinon, utiliser l'adresse affichée).
- [ ] La ligne « Heure » de la page est juste.
- [ ] Modifier la luminosité de l'écran sur la page puis « Enregistrer » : le navigateur demande l'identifiant
  `cupola` et le mot de passe de l'objet, puis l'écran change tout de suite.
- [ ] Débrancher et rebrancher : le réglage est conservé et l'objet se reconnecte seul.
- [ ] Menu rapide → « Changer de Wi-Fi » → « Oui » : l'écran QR revient, avec un autre nom de réseau et un autre mot de
  passe ; une fois le Wi-Fi ressaisi, `cupola.local` répond de nouveau. **C'est le passage le plus incertain du
  firmware** (le portail et la page locale se partagent le même port).

## 4. Vue par MTG-I1

- [ ] Les trois vues s'affichent dans les deux minutes qui suivent la connexion.
  - « Image en attente… » persiste : lire le journal sur `cupola.local`.
  - Disque complet absent mais zooms présents : c'est le décodage PNG (voir `PNG_MAX_BUFFERED_PIXELS` dans `platformio.ini`).
- [ ] Le point ambre est bien sur la Côte d'Azur dans les trois vues.
- [ ] L'heure affichée en haut avance de 10 minutes toutes les 10 minutes.
- [ ] Couper le Wi-Fi de la box : la dernière image reste affichée.
- [ ] L'heure qu'il est s'affiche en grand en haut ; dessous, en petit, l'heure de l'image (20 à 30 min de retard).
- [ ] Remonter le temps : un appui (cadre ambre), puis tourner à gauche. Chaque cran recule de 10 minutes ;
  l'image arrive en une à deux secondes (le « … » disparaît alors).

## 5. L'anneau

Débrancher, câbler l'anneau (5 V, masse, donnée via le 74AHCT125 sur IO44), rebrancher.

- [ ] Mode « Mon satellite » : une LED ambre s'allume, plus une LED dorée (le Soleil) de jour.
  - Rien ne s'allume : vérifier le 5 V aux bornes de l'anneau, puis le sens du 74AHCT125.
  - Couleurs fausses (vert à la place du rouge) : changer `NEO_GRB` dans `src/main.cpp`.
- [ ] **Orientation** : poser l'objet à sa place, relever à la boussole la direction de la LED n° 0 (celle des fils
  d'arrivée), et la saisir dans « Direction de la LED 0 » sur `cupola.local`. La LED ambre doit alors pointer
  vers 176° (quasiment plein sud).
  - La LED tourne dans le mauvais sens quand on change la valeur : décocher « Anneau numéroté dans le sens horaire ».
- [ ] Menu rapide → « Veilleuse » : l'anneau passe en lumière chaude, l'écran s'éteint presque ; un appui l'arrête.
- [ ] La carte ne chauffe pas et ne redémarre pas quand tout l'anneau est allumé (veilleuse).

## 6. ISS

- [ ] L'écran ISS affiche un compte à rebours dans les minutes qui suivent la connexion.
  - « En attente des données orbitales » persiste : Celestrak est injoignable, voir le journal.
- [ ] **Comparer le prochain passage avec Heavens-Above** (heavens-above.com, lieu réglé) : heure de début à
  moins d'une minute près, hauteur maximale à 2° près. C'est le critère de validation du cahier des charges,
  et il n'a pas pu être vérifié avant d'avoir la carte.
- [ ] Appui sur l'écran ISS : la liste de l'équipage s'affiche. **Vérifier que les noms sont à jour** : le service
  utilisé (Open Notify) n'a pas pu être testé et peut être en retard. Si la liste est fausse, le signaler :
  mieux vaut ne rien afficher.
- [ ] Lors d'un passage visible : l'objet bascule seul sur l'ISS cinq minutes avant, puis revient au mode précédent.

## 7. Carte du ciel

- [ ] La carte s'affiche en moins de deux secondes en arrivant sur le mode.
- [ ] La Lune est du bon côté par rapport à la réalité (regarder dehors), et sa LED sur l'anneau aussi.
- [ ] L'interface reste fluide quand la carte se redessine (une fois par minute).

## 8. Horloge RTC (si elle est câblée)

- [ ] Laisser l'objet connecté cinq minutes, puis le débrancher, **couper le Wi-Fi de la box**, le rebrancher :
  « Mon satellite » affiche tout de suite le bon nombre de jours en orbite, et la carte du ciel s'affiche.
  Sans RTC, ces écrans indiquent « En attente de l'heure ».

## 9. Mise à jour à distance

À faire au moins une fois avant d'offrir l'objet : c'est ce qui permettra de le corriger ensuite.

1. Augmenter `CUPOLA_VERSION` dans `platformio.ini` : l'objet n'installe qu'une version plus récente que la sienne.
2. `python tools/release.py`, puis `firebase deploy --only hosting`.
3. Sur `cupola.local`, « Chercher une mise à jour ».

- [ ] L'écran affiche « Mise à jour », l'objet redémarre, et la page indique la nouvelle version.
- [ ] La page affiche d'abord « (en cours de validation) », puis cette mention disparaît en moins de deux minutes.
- [ ] Le journal contient « firmware confirmé ».
- [ ] **Retour arrière** (optionnel mais rassurant) : publier encore une version, lancer la mise à jour, puis couper le
  Wi-Fi de la box dès le redémarrage. Au bout de dix minutes l'objet doit revenir seul à la version précédente.

## 10. Veille nuit et endurance

- [ ] Régler la veille nuit sur l'heure en cours : écran et anneau s'éteignent ; tourner la couronne les rallume une minute.
  Avec le capteur de lumière : la veille n'arrive qu'une fois la lumière de la pièce éteinte (moins de 3 lx).
- [ ] Capteur de lumière : `cupola.local` affiche « Lumière ambiante » en lx ; la main au-dessus de la fenêtre du
  socle fait baisser la valeur, et l'écran et l'anneau baissent avec elle.
- [ ] Laisser tourner 72 heures. Ensuite, le journal de `cupola.local` ne doit montrer ni « plantage » ni
  « chien de garde » au démarrage, et la mémoire libre doit être stable.

## Mise à jour par le Wi-Fi local (sans USB)

Pratique pendant les essais. Dans PowerShell, avec le mot de passe affiché sur l'objet :

```bash
$env:CUPOLA_ACCESS_CODE = "motdepasse"
```

```bash
python -m platformio run -e matouch-wifi -t upload
```
