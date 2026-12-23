# Matériel et câblage

Relevé sur le schéma Makerfabs v1.1 (`hardware/` du dépôt de référence).

## Ce que dit le schéma

- Les deux connecteurs d'extension sont des 4 broches au pas de 1,25 mm :
  **J1** = I2C (IO17 SDA, IO18 SCL, +3V3, GND), **J2** = UART (IO43 TX, IO44 RX, +3V3, GND).
- **Aucun des deux ne sort le 5 V.** Le 5 V de l'USB (VBUS) n'est disponible que sur la prise USB-C.
- Makerfabs fournit un exemple WS2812 sur IO44 (`example/lvgl_blink_ws2812`) : le choix de la broche est bon.

## Câblage retenu

Ordre des broches relevé dans le fichier de schéma Makerfabs (`.sch`, v1.1). Il ne dit pas de quel côté
physique se trouve la broche 1 : la repérer à la continuité avec la coque de la prise USB-C (masse).

| Broche | J1 (I2C) | va vers | J2 (UART) | va vers |
|---|---|---|---|---|
| 1 | GND | VEML7700 GND | GND | rail GND |
| 2 | 3V3 | VEML7700 VIN | 3V3 | rien (couper et isoler) |
| 3 | SDA (IO17) | VEML7700 SDA | RX (IO44) | 74AHCT125 broche 2 |
| 4 | SCL (IO18) | VEML7700 SCL | TX (IO43) | rien (couper et isoler) |

J1 : capteur de lumière VEML7700 (Adafruit 4162, adresse 0x10, pont « LED » coupé), dans le socle ; le câble J1
(20 cm en tout, rallongé de 10 cm s'il est plus court) monte par la tourelle. Un DS3231 (0x68), s'il est ajouté un jour, se branche en parallèle sur
les mêmes fils. Le tactile (0x15) partage ce bus : un court-circuit sur SDA / SCL le bloque.

Alimentation : le cordon USB-A → USB-C est attaché à l'objet. Il est coupé dans le socle et ressoudé sur une
petite plaque de raccord (5 V, D−, D+, GND), d'où partent aussi deux fils 5 V / GND qui montent à la plaque
principale, dans la tête. Sur cette plaque : l'anneau, le 74AHCT125 et le condensateur de 1000 µF. Le MaTouch
est alimenté par sa propre prise USB-C, par le même cordon. **Le 5 V ne doit jamais toucher les fils 3V3 de J1
et J2.** Détail complet (plaques, ordre de montage, contrôles) : `docs/montage-cupola.pdf`.

74AHCT125 (DIP-14), seule la porte n° 1 sert :

| Broche | Liaison |
|---|---|
| 14 | 5 V, avec 100 nF vers la broche 7 |
| 7 | GND |
| 1 | GND (validation de la porte 1) |
| 2 | IO44 (J2 broche 3) |
| 3 | résistance 330 Ω, puis entrée de donnée de l'anneau |
| 4, 5, 9, 10, 12, 13 | GND (entrées inutilisées) |
| 6, 8, 11 | rien |

- L'anneau est alimenté en 5 V, sa donnée passe de 3,3 V à 5 V par le 74AHCT125.
- Le bus I2C de J1 est partagé : tactile 0x15, capteur de lumière 0x10, DS3231 0x68 s'il est ajouté.
- Les fils de données D+ / D− traversent la plaque de raccord : on flashe par le cordon de l'objet, branché sur
  un ordinateur, sans rien démonter. Si le cordon n'a que 2 fils (charge seule), flasher par le Wi-Fi.
- Consommation estimée : anneau plafonné à 30 % ≈ 0,45 A, carte ≈ 0,3 à 0,5 A. Le chargeur 3 A suffit largement.

## Longueurs de câble

Mesurées sur le modèle 3D (`cad/mtg_i2.scad`), mou compris :

| Liaison | Longueur | Trajet |
|---|---|---|
| Cordon Goobay, côté USB-C | 13 cm depuis la fiche (dont 3 cm dénudés) | raccord → tourelle → MaTouch, ≈ 8 cm utiles |
| Montée 5 V / GND (rouge + noir ≥ 0,25 mm²) | 2 × 20 cm | plaque principale A1 / P1 → tourelle → raccord A4 / F4 (≈ 13 cm, recouper au ressoudage) |
| Câble J1 → capteur | 20 cm en tout | câble fourni, rallongé de 10 cm s'il est plus court |
| Câble J2 → plaque principale | câble fourni (≈ 10 cm) | dos du MaTouch → plaque, dans la tête |
| Anneau → plaque principale | 3 fils de 10 à 12 cm | pastilles → encoche du haut → plaque |

## Contrôles au multimètre (« bip »)

Fil noir dans COM, rouge dans VΩ, molette sur le symbole ·))) (appuyer sur SELECT / FUNC s'il est partagé avec
Ω ou la diode). Toujours hors tension. **Bip = les deux points sont reliés** (fil, piste ou court-circuit) ;
pas de bip = pas reliés. Un bip très bref entre 5 V et masse est normal : le 1000 µF se charge.

## Pièces imprimées

Fichiers dans `cad/out/`, réglages et couleurs dans `cad/README.md` et le dossier `docs/montage-cupola.pdf`.
La plaque principale se clipse sur le porte-anneau (2 clips, 4 plots), le capteur est tenu par un plot de la
semelle (mousse 1 mm). `tpu_kit` (facultatif, TPU 95A) : 4 patins, patin du capteur, manchon du passe-câble.

## Liste de courses

Déjà dans le panier : MaTouch MTE21RO, anneau ADA1586, cordon USB-A/USB-C 1 m, alimentation 5 V 3 A.

Liste imprimable avec cases à cocher : `docs/materiel-cupola.pdf`.

À ajouter :

| Article | Rôle | Remarque |
|---|---|---|
| 74AHCT125 (ex. Adafruit 1787) | Adaptation de niveau 3,3 V → 5 V de la donnée | Bien **AHCT**, pas HC ni LVC |
| Barrette femelle 2 × 7 contacts (support DIP-14) | Soudée sur la plaque, la puce s'y enfiche | Si la puce y tient mal, la souder directement |
| Capteur de lumière VEML7700 (Adafruit 4162) | Luminosité automatique, veille quand la pièce est éteinte | Sur J1, câble de 20 cm en tout |
| Module RTC DS3231 (ex. Adafruit 3013) + pile | Heure conservée hors tension | Optionnel (sans lui : heure par le réseau) |
| Plaque à pastilles 20 × 80 mm | Plaque de raccord du socle (un bout de 6 × 7 trous) | |
| Fil souple rouge + noir ≥ 0,25 mm² | 2 × 20 cm, du socle à la tête | |
| 2 câbles 4 broches pas 1,25 mm avec fils | Pour J1 et J2 | Fournis avec la carte |
| Condensateur 1000 µF ≥ 6,3 V | Aux bornes de l'alimentation de l'anneau | |
| Résistance 330 à 470 Ω | En série sur la donnée | |
| Condensateur 100 nF | Découplage du 74AHCT125 | |
| Plaque à pastilles 5 × 7 cm | Plaque principale (18 colonnes × 15 ou 16 rangées) | Avec 15 rangées (A–O) : la rangée P du dossier de montage est la rangée O (rail masse), et le fil DIN de l'anneau se soude en N7 avec un cavalier N7–N8 au lieu du pont N8–O8 |
| Fil souple, gaine thermo | Assemblage | |
| Adaptateur USB-C coudé 90° (mâle / femelle, coudé haut-bas) | Facultatif : la prise du MaTouch s'ouvre vers l'arrière, l'adaptateur fait repartir la fiche à plat vers le bas | Se monte aussi avec la fiche droite ; vérifier que l'adaptateur passe dans la fenêtre du berceau |
| Mousse adhésive double face 1 mm | Carré de 7 mm sur le plot du capteur | Ou le patin TPU |

Optionnel mais recommandé :

| Article | Pourquoi |
|---|---|
| Second MaTouch MTE21RO | Jumeau de test : valider chaque mise à jour OTA avant de la publier, et pièce de rechange. |
