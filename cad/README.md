# Modèle 3D — socle « satellite MTG-I2 » (monture à fourche)

![vue avant](preview/vue_avant.png)

```
mtg_i2.scad      modèle paramétrique, révision 2 (monture à fourche)
export.sh        régénère out/*.stl et *.3mf (une pièce par fichier, déjà orientée)
merge3mf.py      assemble …_c1 + …_c2 en un 3MF à deux parties colorées (…_2couleurs.3mf)
preview/         rendus, coupe, dessous du socle, porte-anneau
```

Le dossier de montage complet (plaques, câblage, ordre de montage, vérifications) est dans
`docs/montage-cupola.pdf`.

Encombrement monté : socle 148 × 142 mm, 237 mm d'envergure avec les ailes, environ 155 mm de haut,
tête de 110 mm de long.

## 1. Tenue mécanique

- **Fourche.** Deux bras de 14 mm tiennent la tête par ses flancs. Ils sont imprimés à plat : les couches
  sont dans le plan du bras, donc une poussée sur la tête (de côté comme d'avant en arrière) fait
  travailler le plastique dans le sens des fils, jamais en arrachement de couches.
- **Liaison bras → socle.** Chaque bras a un tenon de 70 × 14 mm qui traverse toute l'épaisseur du socle
  (18 mm) dans une mortaise, un épaulement posé sur le dessus, et 2 vis M3 transversales depuis le flanc
  du socle. Ces vis traversent les couches du tenon.
- **Liaison bras → tête.** Un tourillon conique sur chaque flanc de la tête s'emboîte dans le bras : c'est
  lui qui porte le poids. 2 vis M3×16 par côté bloquent l'inclinaison. Une fois vissés, tête et bras
  forment un portique fermé.
- **Centre de gravité.** L'axe de la fourche passe par le centre de gravité de la tête, à la verticale du
  centre du socle, quelle que soit l'inclinaison. Position calculée à partir des masses (`m_*`) : 40,8 mm
  de l'avant. Vérification sur les volumes réels des STL, MaTouch à 120 g : 40,8 mm. Si votre MaTouch
  pèse autre chose, changer `m_matouch` ; tout suit.
- **Tenue du MaTouch.** Le boîtier est étagé : partie large Ø79 × 14 mm à l'avant (elle tourne), corps
  étroit Ø48 × 26 mm à l'arrière, dont seuls les 12 derniers millimètres sont fixes. Le bord arrière du corps
  étroit repose sur un tube d'appui du berceau (la vitre est alors à `screen_recess` du bord) et un collier à
  6 nervures d'écrasement serre la partie fixe. Rien ne touche la partie qui tourne.
- **Tourelle centrale.** Elle ne porte rien : c'est une gaine qui cache le câble entre socle et tête.
- **Ailes.** Elles s'aimantent sur la face extérieure des bras, dans l'axe de la fourche. Le téton de
  centrage est court et dépouillé : sous un choc l'aile bascule et se détache.

Après tout changement de cotes, `part = "check_collision"` doit sortir vide (c'est le cas avec les valeurs
par défaut), et le fichier refuse de se construire si la tête touche le socle ou si le socle est trop
étroit pour la fourche.

## 2. Avant d'imprimer

| Variable | Défaut | À vérifier |
|---|---|---|
| `mt_d` | 79 | diamètre réel du boîtier |
| `mt_crown_len` | 14 | longueur, depuis la vitre, de la partie large **qui tourne** (Ø `mt_d`) |
| `mt_rear_d` | 48 | diamètre du corps arrière étroit (0 = boîtier cylindrique) |
| `mt_rear_fix` | 12 | longueur **fixe** au bout du corps étroit : la seule partie tenue |
| `ring_h` | 3.6 | épaisseur totale de l'anneau |
| `cable_pass_d` | 17 | la fiche USB-C de votre câble doit passer |
| `splice_w` | 24 | zone de raccord du socle : la plaque de raccord (20 mm de large) y tient à plat |
| `pcb_post_*` | Ø3 × 7, sous B1 / B18 / N1 / N18 | plots de la plaque électronique au dos du porte-anneau ; Ø3 pour ne pas toucher les soudures des rails. Plaque de 15 rangées (A–O) ; une plaque de 16 rangées tient aussi (plots entre les rangées B–C et N–O) |
| `clip_*` | 1,3 × 6, bec 0,7 | 2 clips qui tiennent la plaque par ses bords d'usine (50 mm) |
| `veml_post_*` | Ø7, jeu 0,8 | plot de la semelle qui pousse le capteur contre le toit (mousse 1 mm dessus) |
| `floor_hole_d` | 50 | ouverture d'accès au dos du MaTouch (voir § 6) |
| `usb_r0`, `usb_z`, `usb_plug_len`, `usb_plug_w`, `usb_plug_t` | 15, 4, 30, 13.5, 7.5 | position de la prise et dimensions de la fiche (voir § 6) |

Imprimer **`test_fit`** en premier, MaTouch et câble en main. Trois pièces :

1. l'arrière du berceau à l'échelle 1 (21 mm de haut) : appui du bord arrière du corps étroit, collier de serrage
   de la partie fixe (`mt_grip_clear`, 6 nervures d'écrasement), plots d'appui,
   fond, et la **fenêtre radiale de la prise USB-C**. Poser le MaTouch dedans, prise vers la fenêtre, et
   brancher le câble par la fenêtre. À vérifier : la fiche entre sans forcer (largeur `usb_plug_w`, épaisseur
   `usb_plug_t`), elle est centrée en hauteur dans la fenêtre (sinon corriger `usb_z`), et le bout de sa partie
   moulée arrive au ras de l'extérieur de la bague ou un peu au-delà (`usb_r0 + usb_plug_len` ≈ 45 mm) ;
2. le logement de l'anneau, à présenter derrière la pièce 1. Avec un adaptateur coudé, c'est lui qui montre
   si la fiche passe à côté de l'anneau ;
3. le calibre du canal de câble : la fiche USB-C doit le traverser.

Tolérances : `fit` (emboîtements cylindriques, 0,2), `fit_slot` (tenons, 0,25), `mag_clear` (aimants, +0,2).

## 3. Pièces, orientation, couleurs (buse 0,4 – couche 0,2 – aucun support)

Chaque fichier sort dans son orientation d'impression : ne pas le retourner dans Orca.

| Fichier | Matière | Posé sur le plateau | Réglages |
|---|---|---|---|
| `body` | PLA blanc | face avant | 4 parois, 20 % |
| `cradle` | **PETG translucide** | fond (côté anneau) | 8 parois, plein |
| `ring_holder` | PLA blanc | **face avant** (logement de l'anneau), plots vers le haut | 3 parois, 20 % |
| `rear_cap` | PLA blanc | tuyère | 3 parois, 15 % |
| `fork_right`, `fork_left` | PLA blanc | **face extérieure, à plat** | **5 parois, 40 %** |
| `base` | PLA blanc | **dessus (retourné)** | 4 parois, 25 % |
| `turret` | PLA blanc | dessous | 3 parois, 15 % |
| `base_plate` | PLA, 2 couleurs | face gravée | plein, pause couche 3 |
| `wing` ×2 | PLA, 2 couleurs | cellules | plein, pause couche 4 |
| `tpu_kit` (facultatif) | TPU 95A | tel quel | plein, ≈ 25 mm/s |

`tpu_kit` : 4 patins de semelle (à la place des patins adhésifs, collés à la cyano gel), le patin du capteur
(à la place de la mousse, son téton entre dans le plot) et le manchon du passe-câble (enfilé sur le câble coupé
avant la soudure du raccord). Facultatif : les autres pièces ne changent pas.

Les fichiers ne contiennent que la forme : **les couleurs se choisissent dans le trancheur**, d'après la colonne
« Matière » ci-dessus. Deux pièces seulement sont bicolores (bleu nuit `#27304A` + blanc). Deux façons de faire :

- **Imprimante multicolore** : ouvrir `mtg_i2_base_plate_2couleurs.3mf` ou `mtg_i2_wing_2couleurs.3mf`. Chaque fichier
  contient un objet en deux parties ; si le trancheur demande « charger comme un seul objet à plusieurs parties »,
  répondre oui, puis attribuer un filament à chaque partie.
- **Pause** (clic droit sur le curseur de couches dans Orca → « Ajouter une pause ») : semelle au début de
  la couche 3 (z = 0,4), ailes au début de la couche 4 (z = 0,6).
- **Par couleur** : charger ensemble `…_c1` et `…_c2` comme parties d'un même objet et leur attribuer un
  filament chacun. `c1` = ce qui s'imprime avant la pause (lettres en creux de la semelle, cellules bleues
  de l'aile), `c2` = le reste.

Sur les bras, les lamages des vis sont fermés par un voile d'une couche (pour imprimer sans support) :
le percer avec la vis au montage.

## 4. Quincaillerie

| Usage | Quantité | Vis |
|---|---|---|
| bras → tête | 4 | M3×16 tête cylindrique |
| socle → tenons | 4 | M3×16 tête fraisée |
| semelle | 4 | M3×10 tête fraisée |
| tourelle, porte-anneau, capot | 6 | M3×8 |

Toutes se vissent dans le plastique (avant-trous Ø2,7).

- 8 aimants néodyme Ø6 × 3, collés : 2 dans chaque aile, 2 dans chaque moyeu de bras. Même pôle vers
  l'extérieur sur les 4 des bras, pôle opposé sur les 4 des ailes.
- 4 patins adhésifs Ø10 (ou les patins TPU de `tpu_kit`), un collier de serrage (≤ 4,8 mm).
- Plaque électronique : clipsée sur le porte-anneau (2 clips, 4 plots). Si elle tient mal : un point de colle chaude
  sur chaque plot (les plots Ø3 sont trop fins pour une vis).
- Capteur de lumière : un carré de mousse adhésive double face de 1 mm sur le plot de la semelle (ou le patin TPU).
- Lest : environ 130 cm³ de poches ouvertes sous le socle, 15 mm de haut (rondelles acier ou grenaille,
  calées à la colle chaude), soit de l'ordre de 500 g en grenaille d'acier.

## 5. Montage

Résumé ; le détail pas à pas, avec les plaques, les longueurs de câble et les contrôles au multimètre, est dans
`docs/montage-cupola.pdf`.


1. Aimants. Visser la tourelle sur le socle par dessous (2 × M3×8).
2. Tête : berceau PETG par l'arrière (rainure en haut). Le porte-anneau vient plus tard, tout câblé : anneau
   (LED vers l'avant, fils par l'encoche du haut) et plaque électronique clipsée sur ses 4 plots.
3. Emboîter les deux bras sur les tourillons de la tête, 2 × M3×16 chacun.
4. Descendre l'ensemble tête + bras dans les mortaises du socle, 4 vis fraisées par les flancs.
5. Câble USB (13 cm gardés côté USB-C, manchon TPU enfilé avant la soudure si on l'utilise) : fiche par le dessous du socle, dans la tourelle, jusque dans la tête. Dans le socle : plaque de
   raccord à plat dans la zone de 40 × 24 mm, collier autour du câble et de la barrette d'ancrage, sortie par le
   passe-câble arrière. L'alcôve du condensateur reste vide : le 1000 µF est sur la plaque, dans la tête.
6. MaTouch par l'avant (prise vers le bas), fiche USB-C poussée par l'arrière, câbles J2 et J1 branchés. Les 2 fils
   5 V / GND (20 cm) descendent de la tête au socle par la tourelle et se soudent sur la plaque de raccord.
7. Porte-anneau câblé dans la tête, 2 vis par les pans inférieurs. Essai sous tension, puis capot (2 vis).
8. Capteur VEML7700 dans son logement avant (puce vers la fenêtre, connecteurs contre le toit, sans colle), fils par
   la goulotte jusqu'à la tourelle puis J1 du MaTouch. Lest, semelle (4 vis : son plot, avec la mousse, tient le
   capteur), patins, ailes.

## 6. Points à connaître

- **USB-C couché au dos du MaTouch.** La prise sort parallèlement au dos de la carte, à environ 15 mm du
  centre. Deux variantes, choisies par `usb_exit` :
  - `"plat"` (défaut) : **fiche droite, sans adaptateur.** Le MaTouch est monté prise vers le bas. La fiche
    reste à plat dans les 10 mm de jeu derrière la carte (`standoff`), traverse la paroi du berceau par une
    fenêtre de 15 × 11 mm, et le câble sort par le plancher de la tête droit dans le canal de la tourelle,
    avec un coude de 25° seulement. L'anneau n'est plus sur le trajet. La tourelle se place toute seule sous
    la fiche (elle est maintenant 15 mm en avant du centre du socle).
  - `"coude"` : adaptateur coudé haut/bas, câble vers l'arrière puis vers le bas par le dégagement du
    porte-anneau. Avec la sortie femelle à 33 mm du centre (`usb_elbow_r`), la fiche chevauche l'anneau de
    4,75 mm : le fichier l'affiche à la console et le montage est impossible tel quel. Cette variante ne
    devient possible que si la sortie mesurée est à plus de 38 mm du centre.
- **Écran tourné.** En `"plat"`, la prise doit pointer vers le bas. Si elle est à droite quand l'écran est
  droit, le MaTouch est monté tourné d'un quart de tour : l'affichage et l'origine de l'anneau sont à tourner
  dans le firmware (voir § 7).
- **Branchement.** Le MaTouch en place, monter le câble par la tourelle et pousser la fiche dans la prise ;
  on la guide du doigt par l'ouverture de Ø50 et l'encoche du fond du berceau, porte-anneau démonté.
- **Reflashage.** Il se fait par ce même câble, qui reste branché : rien à démonter. Le capot (2 vis) donne
  accès aux boutons boot / reset s'ils sont à moins de 24 mm du centre.
- **Capteur de lumière.** Il est sur le dessus du socle, à l'avant, fenêtre Ø4 vers le haut. À cet endroit
  il est derrière le plan de l'écran : il ne voit ni l'écran ni le halo. Un canon entoure le capteur sous
  le toit. Pour une cloison vraiment opaque, noircir l'intérieur du logement (le PLA blanc de 3 mm laisse
  passer un peu de lumière ambiante, ce qui n'est pas gênant ici).
- **Halo indirect.** Inchangé : anneau derrière l'écran, lumière conduite par le berceau en PETG.
- **Retrait de l'écran.** Inchangé : `screen_recess = -8` fait dépasser la couronne si le retrait gêne.
- **Vis visibles.** 2 têtes fraisées sur chaque flanc du socle et 2 têtes de vis sur chaque bras (cachées
  en partie par la racine de l'aile).

Paramètres de la révision 1 : tous conservés. `wing_z`, `collar_w` et `corridor_w` ne servent plus.
`chicane_r` est devenu le rayon des congés de la zone de câblage, `scr_x` la demi-largeur du dégagement de
câble dans la tête, `pad_d` / `pad_h` décrivent le tourillon. Valeurs par défaut modifiées : `base_d` 164,
`tier_h` 18, `ledge` 38, `col_h` 18, `floor_hole_d` 50, `spigot_len` 26, `panel_t` 4, `engrave_d` 0,4.

## 7. À faire

- Firmware : tourner l'affichage d'un quart de tour si le MaTouch est monté prise vers le bas, et recaler
  la LED n° 0 de l'anneau.
- Le firmware lit le VEML7700 (luminosité automatique, veille quand la pièce est éteinte) mais garde le plafond
  de luminosité du halo prévu pour le 3,3 V ; avec l'anneau alimenté en 5 V, ce plafond peut être relevé.
- Bouchons décoratifs (« rivets ») sur les têtes de vis des bras et du socle : après validation de
  `test_fit` ; il suffira d'approfondir les lamages.

## 8. Firmware

Le firmware est à la racine du dépôt (voir le README principal). Le premier squelette écrit avec ce modèle
est conservé pour mémoire dans `archive/firmware-squelette-v0/` ; il n'a jamais été compilé.
