// =====================================================================================
//  MTG-I2 — socle « satellite imageur » pour MaTouch ESP32-S3 Rotary IPS 2.1"
//  Révision 2 : monture à FOURCHE. Modèle paramétrique OpenSCAD (≥ 2021.01), cotes en mm.
//
//  Pièces (variable `part`) — chacune sort DÉJÀ dans son orientation d'impression,
//  sans supports :
//    body           corps octogonal de la tête, face avant sur le plateau
//    cradle         berceau/diffuseur (PETG translucide) : tient l'écran, conduit la lumière
//    ring_holder    porte-anneau NeoPixel + 4 plots pour la plaque électronique (reste en place quand on ouvre le capot)
//    rear_cap       capot arrière démontable (2 vis) : accès USB-C / boot / reset
//    fork_right / fork_left   bras de fourche, imprimés À PLAT (couches dans le plan du bras)
//    base           socle hexagonal, imprimé RETOURNÉ (dessus sur le plateau)
//    turret         tourelle passe-câble entre socle et tête (non porteuse)
//    base_plate     semelle vissée, gravure dessous   (+ _c1 / _c2 : découpe par couleur)
//    wing           aile solaire aimantée, à imprimer 2 fois (+ _c1 / _c2)
//    test_fit       essais d'ajustement : serrage MaTouch + logement anneau + passage USB-C
//    assembly       vue d'ensemble        section   coupe verticale de contrôle
//    check_collision  contrôle d'interférence après un changement de cotes (doit sortir vide)
// =====================================================================================

part = "assembly";
$fn = 96;

/* [MaTouch ESP32-S3 Rotary 2.1" — À MESURER AU PIED À COULISSE] */
mt_d         = 79;     // diamètre extérieur du boîtier alu
mt_len       = 40;     // profondeur totale
mt_crown_len = 14;     // longueur (depuis la vitre) de la partie large TOURNANTE : aucun contact dessus
mt_rear_d    = 48;     // diamètre du corps arrière étroit (0 = boîtier cylindrique sur toute sa longueur)
mt_rear_fix  = 12;     // longueur FIXE à l'arrière du corps étroit, la seule partie tenue
mt_seat_w    = 1.6;    // largeur d'appui sous le bord arrière du corps étroit
mt_grip_clear  = 0.20; // jeu radial sur la partie fixe (des nervures d'écrasement rattrapent)
mt_crown_clear = 0.60; // jeu radial autour de la couronne

/* [Anneau NeoPixel 24 Adafruit] */
ring_od = 66;
ring_id = 52.3;
ring_h  = 3.6;         // épaisseur totale circuit + LED

/* [Tolérances d'emboîtement] */
fit       = 0.2;       // jeu radial des emboîtements cylindriques et du cône de tourillon
fit_slot  = 0.25;      // jeu par face des tenons de fourche dans le socle
mag_clear = 0.2;       // surcote sur le diamètre des logements d'aimants

/* [Tête] */
screen_recess = 2.5;   // retrait de la vitre derrière le bord avant (négatif = couronne saillante)
halo_w    = 5;         // épaisseur radiale du berceau = largeur du halo visible
wall      = 3;         // paroi du corps sur les méplats
lip_t     = 1.2;       // épaisseur (axiale) de la lèvre avant qui retient le berceau
lip_w     = 1.2;       // recouvrement radial de la lèvre sur le berceau
collar_len = 12;       // collerette avant
collar_h   = 2;
round_r   = 3;         // rayon des arêtes de l'octogone
standoff  = 10;        // jeu derrière le MaTouch : la fiche USB-C y passe à plat (≥ usb_z + usb_plug_t/2 + 1,5)
floor_t   = 3;         // fond du berceau (entrée de lumière)
floor_hole_d = 50;     // ouverture d'accès au dos du MaTouch (< ring_id pour couvrir les LED)
spigot_len = 26;       // longueur d'alésage derrière le berceau (porte-anneau + capot)
holder_t  = 9;         // épaisseur du porte-anneau
tilt      = 25;        // inclinaison de l'axe optique vers le haut

/* [Prise USB-C du MaTouch : couchée au dos, le câble part parallèlement à la carte] */
usb_exit  = "plat";    // "plat"  : fiche DROITE, sortie radiale dans le jeu derrière la carte, droit vers la tourelle
                       // "coude" : adaptateur coudé haut/bas, câble vers l'arrière puis vers le bas (voir l'alerte à la console)
usb_angle = 270;       // direction de la prise vue de dos : 270 = bas (obligatoire en "plat" : tourner le MaTouch), 0 = droite
usb_r0    = 15;        // distance centre -> entrée de la prise
usb_z     = 4;         // distance dos du MaTouch -> axe de la fiche (à mesurer avec test_fit)
usb_plug_len = 30;     // longueur de la partie moulée de la fiche
usb_plug_w = 13.5;     // largeur de la partie moulée (Goobay USB-A/USB-C : ≈ 13 mesuré, marge comprise)
usb_plug_t = 7.5;      // épaisseur de la partie moulée
usb_elbow_r = 33;      // "coude" : distance centre -> axe de la sortie femelle de l'adaptateur
usb_notch_w = 16;      // largeur de l'encoche du fond du berceau dans la direction de la prise
usb_notch_r = 36;      // jusqu'où cette encoche s'étend depuis le centre

/* [Plaque électronique (pastilles, 18 colonnes x 15 rangées A–O) clipsée sur 4 plots au dos du porte-anneau] */
pcb_post_d  = 3;       // plots Ø3 : sous B1 / N1, ils ne touchent pas les soudures des rails (rangées A et O)
pcb_post_h  = 7;       // hauteur : les fils passent sous la plaque, vers le trou central
pcb_post_xy = [8.5*2.54, 6*2.54];     // trous B1 / B18 / N1 / N18 de la plaque, depuis son centre (rangée H)
pcb_pilot_d = 0;       // avant-trou de vis (0 = aucun : plot trop fin pour une vis M2)
pcb_w = 50; pcb_h = 44.5; pcb_t = 1.6;  // plaque coupée : 50 = bords d'usine (18 colonnes), 44,5 = 15 rangées
clip_t    = 1.3;       // 2 clips sur les bords d'usine de la plaque (milieu des colonnes 1 et 18) : épaisseur
clip_w    = 6;         // largeur
clip_lip  = 0.7;       // débord du bec au-dessus de la plaque
clip_play = 0.15;      // jeu entre le bord de la plaque et le clip
veml_post_d   = 7;     // plot de la semelle qui pousse le capteur contre le toit (milieu de la carte)
veml_post_gap = 0.8;   // place pour un carré de mousse adhésive de 1 mm (qui s'écrase) ou le patin TPU

// pièces souples en TPU, facultatives (part = "tpu_kit") : rien à changer aux autres pièces
tpu_pad_t   = 1.15;    // patin du capteur : écrasé de 0,35 mm sur le plot
tpu_foot_h  = 2;       // patins de semelle : dépassent de 2 mm sous la semelle
cable_meas  = 3.5;     // diamètre mesuré du câble Goobay (passe-câble : serre légèrement)

/* [Capot arrière] */
tail_flange = 3;
tail_d1   = 86;
tail_d2   = 60;
tail_nozzle = 4;

/* [Équilibrage : masses estimées (g) -> position du tourillon] */
m_matouch = 120;
m_body    = 130;
m_cradle  = 112;
m_holder  = 43;        // anneau + plaque électronique (≈ 15 g) compris
m_cap     = 63;
cg_override = 0;       // > 0 : impose la position du tourillon le long de la tête (depuis l'avant)

/* [Fourche] */
fork_t      = 14;      // épaisseur des bras (≥ 12)
fork_gap    = 0.5;     // jeu entre bras et collerette de la tête
fork_foot   = 70;      // longueur du tenon dans le socle
fork_shoulder = 4;     // épaulement posé sur le socle, de chaque côté du tenon
fork_r      = 21;      // rayon de la tête de bras
fork_scr_len = 16;     // vis M3 bras -> tête (longueur sous tête)
fork_scr_r  = 8;       // demi-entraxe de ces 2 vis
pad_d   = 24;          // tourillon conique de la tête : diamètre au sommet
pad_h   = 4;           // profondeur d'engagement du cône dans le bras

/* [Ailes aimantées] */
mag_d   = 6;           // aimants néodyme Ø6 x 3 : 2 dans chaque aile + 2 dans chaque moyeu de bras
mag_h   = 3;
mag_s   = 7.5;         // demi-entraxe des deux aimants
wing_pitch = -25;      // calage des panneaux autour de leur axe (0 = à plat, < 0 = cellules vers l'avant ; |x| ≤ 30)
wing_z  = 36;          // (rév. 1, inutilisé : les ailes se fixent maintenant sur l'axe de la fourche)
panel_l = 42;          // longueur du panneau (envergure)
panel_w = 38;
panel_t = 4;
wing_r  = 4;           // rayon des angles du panneau
cell_h  = 0.6;         // relief des cellules = hauteur de la pause de couleur de l'aile
cells   = [4, 3];
arm_len = 12;          // racine + bras entre le moyeu et le panneau
root_l  = 7;
root_w  = 24;
root_h  = 8.4;
peg_d   = 5;           // téton de centrage (losange dépouillé : guide sans retenir)
peg_l   = 2.0;

/* [Socle] */
base_d    = 164;       // hexagone, cote sur angles (142 sur plats)
corner_cut = 8;        // troncature des pointes avant / arrière
tier_h    = 18;
tier_ch   = 2;
ledge     = 38;        // méplat entre le bord du socle et la tourelle
pyr_af2   = 50;
col_af    = 37;        // fût de la tourelle
col_h     = 18;        // hauteur du fût au-dessus de la pyramide (règle la hauteur de la tête)
base_wall = 3.2;
roof_gap  = 3;         // épaisseur du dessus du socle
plate_t   = 3;
cable_d   = 4.5;       // diamètre du câble USB
cable_pass_d = 17;     // canal vertical : laisse passer la fiche USB-C surmoulée (≥ 15)
cable_bend_r = 10;     // rayon du congé de sortie du canal vers le socle
collar_w  = 1.6;       // (rév. 1, inutilisé)
corridor_w = 12;       // (rév. 1, inutilisé : la largeur du couloir suit cable_pass_d)
chicane_r  = 3;        // rayon des congés de la zone de câblage (plus de chicane : ancrage pour collier)
splice_l  = 40;        // zone de dérivation 5 V / GND
splice_w  = 24;        // (20 -> 24 : la plaque de raccord de 20 mm de large y tient à plat)
cap_dia   = 10;        // condensateur 1000 µF radial
cap_len   = 20;
foot_d    = 10.5;      // patins adhésifs Ø10
foot_h    = 1;
engrave_d = 0.4;       // 2 couches de 0,2 -> pause de couleur au début de la couche 3

/* [Capteur de lumière VEML7700 (Adafruit 4162)] */
veml_l    = 25.4;
veml_w    = 17.8;
veml_gap  = 3.2;       // distance carte -> dessous du toit (hauteur des connecteurs STEMMA)
veml_win_d = 4;        // fenêtre
veml_off  = [0, 0];    // décalage du capteur par rapport au centre de la carte

/* [Gravure sous la semelle] */
txt_1 = "MTG-I2";
txt_2 = "METEOSAT THIRD GENERATION";
txt_3 = "Joyeux Noël 2026";
txt_font = "Liberation Sans:style=Bold";

/* [Visserie : vis M3 autotaraudeuses] */
scr_clear = 3.4;
scr_pilot = 2.7;
scr_head  = 6.5;
scr_x     = 14.5;      // demi-largeur du dégagement de câble sous le porte-anneau et le capot

// ------------------------------- cotes dérivées -------------------------------------
cradle_od = mt_d + 2*mt_crown_clear + 2*halo_w;
bore_d    = cradle_od + 2*fit;
body_af   = bore_d + 2*wall;                 // octogone, cote sur plats
z_halo    = lip_t;
z_crown   = screen_recess + mt_crown_len + 1;
z_mt_back = screen_recess + mt_len;
z_floor   = z_mt_back + standoff;
z_cr_back = z_floor + floor_t;
z_hold    = z_cr_back + 0.3;                 // face avant du porte-anneau
z_cap     = z_hold + holder_t + 0.4;         // début de l'emboîtement du capot
body_len  = z_cr_back + spigot_len;
usb_flat  = usb_exit == "plat";
usb_cw    = usb_plug_w + 2.5;                // largeur du canal radial
usb_zc0   = z_mt_back + usb_z - usb_plug_t/2 - 1.5;   // bord avant du canal radial
zj        = usb_flat ? z_mt_back + usb_z : z_cr_back + spigot_len/2;   // passage du câble dans le plancher de la tête
tail_tr   = (body_af/cos(22.5) - tail_d1)/2;
tail_cone = (tail_d1 - tail_d2)/2;
z_rear    = body_len + tail_flange + tail_tr + tail_cone + tail_nozzle;
spigot_od = bore_d - 2*fit;
cav_d     = tail_d1 - 6;
gap_w     = 2*(scr_x + 4.5);
key_w = 3; key_h = 1.4;

// centre de gravité de la tête le long de son axe -> axe de la fourche
z_cg = (m_matouch*(screen_recess + mt_len/2) + m_body*body_len*0.47 + m_cradle*((z_halo + z_cr_back)/2 + 4)
        + m_holder*(z_hold + holder_t/2) + m_cap*(body_len + 6)) / (m_matouch + m_body + m_cradle + m_holder + m_cap);
z_piv = cg_override > 0 ? cg_override : z_cg;

boss_total = collar_h + fork_gap + pad_h;    // saillie du tourillon conique (45°)
y_in      = body_af/2 + collar_h + fork_gap; // face intérieure des bras
y_out     = y_in + fork_t;
fork_cb   = fork_t - pad_h - (fork_scr_len - (boss_total + wall - 1));   // lamage des vis bras -> tête

base_af   = base_d*cos(30);
pyr_af1   = base_af - 2*ledge;
pyr_h     = (pyr_af1 - pyr_af2)/2;
z_roof    = tier_h - roof_gap;               // dessous du toit du socle
duct_gap  = 0.6;                             // jeu tourelle / plancher de la tête
Hj        = tier_h + pyr_h + col_h;          // sommet de la tourelle (sur son axe)
Hp        = Hj + (zj - z_piv)*sin(tilt) + (body_af/2 + duct_gap)*cos(tilt);   // hauteur de l'axe de fourche
jx        = -(zj - z_piv)*cos(tilt) + (body_af/2 + duct_gap)*sin(tilt);       // position du canal vertical
x_r       = jx - cable_pass_d/2;
xa        = x_r - 6;
xb        = xa - splice_l;
x_in      = base_d/2 - corner_cut - base_wall;      // |x| intérieur des faces avant/arrière
xs        = x_in - 1 - (veml_w + 0.5)/2;            // centre du logement capteur
boss_xy   = [50, 24];
foot_xy   = [40, 58];
fork_scr_x = fork_foot/2 - 12;
tur_scr_y = 20;
tie_len   = min(10, xb + x_in - 5);                 // fenêtre de passage du collier
bar_z0    = z_roof - 7;                             // dessous de la barrette d'ancrage du collier

function head_z(zl, down) = Hp + (z_piv - zl)*sin(tilt) - down*cos(tilt);
head_clear = min(head_z(0, body_af/2 + collar_h), head_z(body_len + tail_flange, body_af/2),
                 head_z(body_len + tail_flange + tail_tr, tail_d1/2), head_z(z_rear, tail_d2/2)) - tier_h;

echo(str("Tête : octogone ", body_af, " sur plats, longueur ", z_rear, ", CdG estimé à ", z_cg, " de l'avant"));
echo(str("Axe de fourche : hauteur ", Hp + plate_t, " ; garde tête/socle ", head_clear, " ; canal câble à x = ", jx));
echo(str("Socle : ", base_d - 2*corner_cut, " x ", base_af, " ; largeur hors bras ", 2*y_out, " ; lamage vis de bras ", fork_cb));
assert(head_clear > 3, "La tête touche le socle : augmenter col_h");
assert(fork_cb >= 0 && fork_cb < fork_t - pad_h - 3, "fork_scr_len incompatible avec fork_t");
assert(base_af/2 - y_out - fit_slot >= 4, "Socle trop étroit pour la fourche : augmenter base_d");
assert(abs(wing_pitch) <= 30, "wing_pitch : rester entre -30 et +30 (aimants / vis de bras)");
assert(mt_rear_d == 0 || (mt_rear_d < floor_hole_d && mt_rear_fix <= mt_len - mt_crown_len), "mt_rear_d / mt_rear_fix incohérents");
assert(usb_exit == "plat" || usb_exit == "coude", "usb_exit : \"plat\" ou \"coude\"");
assert(!usb_flat || usb_angle == 270, "usb_exit = \"plat\" : la prise doit pointer vers le bas (usb_angle = 270)");
assert(!usb_flat || standoff >= usb_z + usb_plug_t/2 + 1.5, "standoff trop faible pour la fiche à plat");
assert(norm(pcb_post_xy) - pcb_post_d/2 > (ring_id - 4)/2 + 0.3, "plots de plaque au-dessus du trou central du porte-anneau");
assert(norm([pcb_w/2, pcb_h/2]) < cav_d/2 - 1, "plaque électronique trop grande pour le capot");
assert(pcb_w/2 + clip_play > (ring_id - 4)/2 + 0.5, "pied des clips de plaque au-dessus du trou central du porte-anneau");
assert(norm([pcb_w/2 + clip_play + clip_t, clip_w/2]) < cav_d/2 - 1, "clips de plaque contre le capot");
assert(z_hold + holder_t + pcb_post_h + pcb_t + 16 < body_len + tail_flange + tail_tr, "pas assez de profondeur derrière la plaque");
usb_end_r  = usb_r0 + usb_plug_len;                         // "plat" : bout de la partie moulée
usb_ring_ov = ring_od/2 + 1 - (usb_elbow_r - usb_plug_t/2); // "coude" : recouvrement fiche / anneau
if (usb_flat) echo(str("USB à plat : la fiche finit à ", usb_end_r, " mm du centre (alésage à ", bore_d/2, ", plancher à ", body_af/2,
                       ") ; canal radial ", usb_cw, " x ", z_floor - usb_zc0, " mm"));
else echo(str("USB coudé : sortie femelle à ", usb_elbow_r, " mm du centre ; ", usb_ring_ov > 0
              ? str("ATTENTION, la fiche chevauche l'anneau de ", usb_ring_ov, " mm : montage impossible tel quel")
              : "la fiche passe à l'extérieur de l'anneau"));

// ------------------------------- outils ---------------------------------------------
module oct2d(af, r = round_r) { offset(r = r) offset(delta = -r) rotate(22.5) circle(d = af/cos(22.5), $fn = 8); }
module hex2d(af, r = 0, rot = 0) { offset(r = r) offset(delta = -r) rotate(rot) circle(d = af/cos(30), $fn = 6); }
module slab(z, t = 0.01) { translate([0, 0, z]) linear_extrude(t) children(); }
module pad_box(l, w, h) {   // pavé à flancs 45° (imprimable sur une paroi verticale)
    hull() { cube([l + 2*h, w + 2*h, 0.01], center = true); translate([0, 0, h]) cube([l, w, 0.01], center = true); }
}
module on_face(ang, z) { rotate([0, 0, ang]) translate([body_af/2 - 0.2, 0, z]) rotate([0, 90, 0]) children(); }
module mirror_y() { children(); mirror([0, 1, 0]) children(); }
module mirror_x() { children(); mirror([1, 0, 0]) children(); }
// repère du pivot côté +Y : x = axe de la tête (vers l'avant), y = vers le bas de la tête, z = vers l'extérieur
module pivot_frame() {
    multmatrix([[cos(tilt), sin(tilt), 0, 0], [0, 0, 1, 0], [sin(tilt), -cos(tilt), 0, Hp]]) children();
}
function mag_pos(s) = s*mag_s*[cos(-wing_pitch), sin(-wing_pitch)];

// =====================================================================================
//  AILE (repère d'impression : cellules sur le plateau, racine en x = 0, envergure +X)
// =====================================================================================
module wing() {
    m  = min(1.6, panel_t - cell_h - 0.8);               // dessous chanfreiné à 45° autour des cellules
    cw = (panel_l - 2*m - (cells[0] - 1))/cells[0];
    ch = (panel_w - 2*m - (cells[1] - 1))/cells[1];
    ps = peg_d/sqrt(2);
    difference() {
        union() {
            translate([0, -root_w/2, 0]) cube([root_l, root_w, root_h]);                // racine
            hull() {                                                                      // bras
                translate([root_l - 0.01, -root_w/2, 0]) cube([0.01, root_w, root_h]);
                translate([arm_len + m, -panel_w*0.36, cell_h]) cube([0.01, panel_w*0.72, panel_t - cell_h]);
            }
            hull() {                                                                      // panneau
                translate([arm_len + m, -panel_w/2 + m, cell_h]) linear_extrude(0.01)
                    offset(r = wing_r - m) offset(delta = m - wing_r) square([panel_l - 2*m, panel_w - 2*m]);
                translate([arm_len, -panel_w/2, cell_h + m]) linear_extrude(panel_t - cell_h - m)
                    offset(r = wing_r) offset(delta = -wing_r) square([panel_l, panel_w]);
            }
            intersection() {                                                              // cellules (1re couleur)
                for (i = [0:cells[0]-1], j = [0:cells[1]-1])
                    translate([arm_len + m + i*(cw + 1), -panel_w/2 + m + j*(ch + 1), 0]) cube([cw, ch, cell_h + 0.01]);
                translate([arm_len + m, -panel_w/2 + m, -1]) linear_extrude(3)
                    offset(r = wing_r - m) offset(delta = m - wing_r) square([panel_l - 2*m, panel_w - 2*m]);
            }
            translate([0, 0, root_h/2]) rotate([45, 0, 0]) hull() {                       // téton losange dépouillé
                translate([-0.01, -ps/2, -ps/2]) cube([0.01, ps, ps]);
                translate([-peg_l, -ps*0.3, -ps*0.3]) cube([0.01, ps*0.6, ps*0.6]);
            }
        }
        for (s = [-1, 1]) translate([-0.01, s*mag_s, root_h/2]) rotate([0, 90, 0])
            cylinder(d = mag_d + mag_clear, h = mag_h + 0.2, $fn = 48);
    }
}
module wing_place() {   // aile côté +Y, sur la face extérieure du bras, dans l'axe de la fourche
    pivot_frame() translate([0, 0, y_out]) rotate([0, 0, -wing_pitch])
        multmatrix([[0, 1, 0, 0], [0, 0, 1, 0], [1, 0, 0, 0]]) translate([0, 0, -root_h/2]) children();
}

// =====================================================================================
//  CORPS DE LA TÊTE (repère local = repère d'impression : z = 0 face avant, -Y = dessous)
// =====================================================================================
module body() {
    difference() {
        union() {
            linear_extrude(body_len) oct2d(body_af);
            intersection() {                                   // collerette avant chanfreinée
                hull() { slab(0, collar_len) oct2d(body_af + 2*collar_h); slab(collar_len + collar_h) oct2d(body_af); }
                hull() { slab(0) oct2d(body_af + 2*collar_h - 2); slab(1, collar_len + collar_h) oct2d(body_af + 2*collar_h); }
            }
            mirror_x() translate([body_af/2 - 0.2, 0, z_piv]) rotate([0, 90, 0])     // tourillons coniques (45°)
                cylinder(d1 = pad_d + 2*boss_total + 0.4, d2 = pad_d, h = boss_total + 0.2);
            on_face(90, body_len - 22) pad_box(26, 22, 1.6);   // habillage « maquette »
            on_face(90, 26) pad_box(12, 26, 1.2);
            for (a = [45, 135]) { on_face(a, body_len - 22) pad_box(24, 18, 1.4); on_face(a, 30) pad_box(16, 12, 1.2); }
        }
        // alésage + lèvre avant
        translate([0, 0, lip_t]) cylinder(d = bore_d, h = body_len);
        translate([0, 0, -0.01]) cylinder(d = bore_d - 2*lip_w, h = lip_t + 0.02);
        translate([0, 0, -0.01]) cylinder(d1 = bore_d - 2*lip_w + 1.2, d2 = bore_d - 2*lip_w, h = 0.6);
        // passage du câble dans le plancher (ellipse = canal vertical vu en biais)
        translate([0, -body_af/2 - 1, zj]) rotate([-90, 0, 0])
            scale([cable_pass_d + 1.5, cable_pass_d/cos(tilt) + 1.5, 1]) cylinder(d = 1, h = wall + 5);
        // avant-trous des vis de bras dans les tourillons (borgnes : ne débouchent pas dans l'alésage)
        mirror_x() for (s = [-1, 1]) translate([body_af/2 + boss_total + 0.01, s*fork_scr_r, z_piv]) rotate([0, -90, 0])
            cylinder(d = scr_pilot, h = boss_total + wall - 0.5, $fn = 24);
        // vis radiales du porte-anneau et du capot (pans inférieurs, invisibles)
        for (a = [225, 315], z = [z_hold + holder_t/2, body_len - 6]) rotate([0, 0, a]) translate([bore_d/2 - 1, 0, z])
            rotate([0, 90, 0]) cylinder(d = scr_clear, h = wall + 4, $fn = 24);
    }
    // clavette anti-rotation du berceau (dessus)
    translate([-key_w/2, bore_d/2 - key_h, lip_t]) cube([key_w, key_h + 0.6, z_cr_back - lip_t - 1]);
}

// =====================================================================================
//  BERCEAU / DIFFUSEUR (PETG translucide) — repère local de la tête
// =====================================================================================
module cradle_local() {
    difference() {
        translate([0, 0, z_halo]) cylinder(d = cradle_od, h = z_cr_back - z_halo);
        translate([0, 0, z_halo - 0.01]) cylinder(d = mt_d + 2*mt_crown_clear, h = z_crown - z_halo);
        translate([0, 0, z_crown - 0.02]) cylinder(d = mt_d + 2*mt_grip_clear, h = z_floor - z_crown + 0.02);
        translate([0, 0, z_floor - 1]) cylinder(d = floor_hole_d, h = floor_t + 2);
        translate([-key_w/2 - 0.25, cradle_od/2 - key_h - 0.4, 0]) cube([key_w + 0.5, key_h + 2, z_cr_back + 1]);
        rotate([0, 0, usb_angle]) translate([0, -usb_notch_w/2, z_floor - 1]) cube([usb_notch_r, usb_notch_w, floor_t + 2]);   // encoche USB-C (accès à la fiche par l'arrière)
        if (usb_flat) rotate([0, 0, usb_angle]) translate([mt_d/2 - 3, -usb_cw/2, usb_zc0])          // fenêtre radiale dans la paroi
            cube([halo_w + 6, usb_cw, z_floor - usb_zc0 + 0.01]);
    }
    if (mt_rear_d == 0)
        for (a = [30:60:359]) rotate([0, 0, usb_angle + a]) translate([mt_d/2 - 0.2, -0.6, z_crown + 1.5])   // nervures d'écrasement (hors canal USB)
            cube([mt_grip_clear + 0.5, 1.2, z_floor - z_crown - 1.5]);
    else rear_seat();
    for (a = [30:60:359]) rotate([0, 0, usb_angle + a]) intersection() {                      // plots d'appui arrière (hors encoche)
        translate([floor_hole_d/2 + 1, -3.5, z_mt_back]) cube([mt_d/2, 7, standoff + 0.1]);
        cylinder(d = mt_d + 1, h = z_floor + 1);
    }
}
// MaTouch étagé : le bord arrière du corps étroit repose sur un tube d'appui (vitre à screen_recess du bord),
// et un collier à nervures tient la partie fixe. Rien ne touche la partie large qui tourne.
seat_col_id = mt_rear_d + 2*mt_grip_clear + 0.1;
seat_col_w  = 1.8;
seat_col_h  = mt_rear_fix - 2;
module rear_seat() {
    difference() {
        union() {
            translate([0, 0, z_mt_back]) tube(seat_col_id/2 + seat_col_w, mt_rear_d/2 - mt_seat_w, z_cr_back - z_mt_back);   // appui, du fond au bord arrière
            translate([0, 0, z_mt_back - seat_col_h]) tube(seat_col_id/2 + seat_col_w, seat_col_id/2, seat_col_h + 0.01);                  // collier
        }
        rotate([0, 0, usb_angle]) translate([0, -usb_cw/2, z_mt_back - 0.01]) cube([mt_d/2, usb_cw, standoff + floor_t + 1]);   // passage de la fiche
        translate([0, 0, z_mt_back - seat_col_h - 0.01]) cylinder(d1 = seat_col_id + 1.2, d2 = seat_col_id, h = 0.6);           // chanfrein d'entrée
    }
    for (a = [30:60:359]) rotate([0, 0, usb_angle + a]) translate([seat_col_id/2 - 0.45, -0.6, z_mt_back - seat_col_h + 1.5])   // nervures d'écrasement
        cube([0.5, 1.2, seat_col_h - 1.5]);
}
module tube(ro, ri, h) { difference() { cylinder(r = ro, h = h); translate([0, 0, -1]) cylinder(r = ri, h = h + 2); } }
module cradle() { rotate([180, 0, 0]) translate([0, 0, -z_cr_back]) cradle_local(); }

// =====================================================================================
//  PORTE-ANNEAU et CAPOT ARRIÈRE — repère local de la tête
// =====================================================================================
module cable_gap(z0, z1) {   // dégagement inférieur : câble montant de la tourelle
    translate([-gap_w/2, -bore_d/2 - 1, z0]) cube([gap_w, bore_d/2 + 1 - (ring_id/2 - 2) + 0.5, z1 - z0]);   // + 0,5 : pas de tangence avec le trou central
}
module ring_seat(z) {        // logement de l'anneau, LED vers l'avant, à fleur
    translate([0, 0, z - 0.01]) difference() {
        cylinder(d = ring_od + 0.8, h = ring_h + 0.2);
        cylinder(d = ring_id - 0.6, h = ring_h + 1);
    }
}
module pcb_posts() {        // plots de la plaque électronique, au dos du porte-anneau
    mirror_x() mirror_y() translate([pcb_post_xy[0], pcb_post_xy[1], z_hold + holder_t - 0.01]) difference() {
        cylinder(d = pcb_post_d, h = pcb_post_h + 0.01, $fn = 32);
        if (pcb_pilot_d > 0) translate([0, 0, pcb_post_h - 6]) cylinder(d = pcb_pilot_d, h = 6.1, $fn = 16);
    }
}
module pcb_clips() {        // la plaque se clipse : on écarte un clip du doigt pour la sortir
    zb = z_hold + holder_t - 0.01;
    h  = pcb_post_h + pcb_t + 0.1;                         // dessous du bec : juste au-dessus de la plaque
    mirror_x() translate([pcb_w/2 + clip_play, -clip_w/2, zb]) {
        cube([clip_t, clip_w, h + 1.2 + 0.01]);
        // bec : dessous à plat (0,8 mm de porte-à-faux), dessus en pente pour l'entrée de la plaque
        translate([0, 0, h]) hull() {
            translate([-clip_lip, 0, 0]) cube([clip_lip + 0.01, clip_w, 0.4]);
            translate([-0.01, 0, 1.2]) cube([0.02, clip_w, 0.01]);
        }
    }
}
module pcb_ghost() {         // plaque + puce + condensateur, pour les vues
    zb = z_hold + holder_t + pcb_post_h;
    color("#1d7a4a") translate([-pcb_w/2, -pcb_h/2, zb]) cube([pcb_w, pcb_h, pcb_t]);
    color("#222") translate([-8, -6, zb + pcb_t]) cube([20, 10, 13]);
    color("#2747a0") translate([10, 8, zb + pcb_t + 5]) rotate([0, 90, 0]) cylinder(d = 10, h = 12);
}
module ring_holder_local() {
    pcb_posts();
    pcb_clips();
    difference() {
        translate([0, 0, z_hold]) cylinder(d = spigot_od, h = holder_t);
        ring_seat(z_hold);
        translate([0, 0, z_hold - 1]) cylinder(d = ring_id - 4, h = holder_t + 2);
        translate([-4, 0, z_hold - 0.01]) cube([8, ring_id/2 + 1, ring_h + 0.6]);     // sortie des 3 fils (en haut)
        cable_gap(z_hold - 1, z_hold + holder_t + 1);
        for (a = [225, 315]) rotate([0, 0, a]) translate([spigot_od/2 - 7, 0, z_hold + holder_t/2]) rotate([0, 90, 0])
            cylinder(d = scr_pilot, h = 8, $fn = 24);
    }
}
module ring_holder() { translate([0, 0, -z_hold]) ring_holder_local(); }   // face avant (logement de l'anneau) sur le plateau, plots vers le haut

module rear_cap_local() {
    zt = body_len + tail_flange;
    difference() {
        union() {
            translate([0, 0, z_cap]) cylinder(d = spigot_od, h = body_len - z_cap + 0.5);
            translate([0, 0, body_len + 0.1]) linear_extrude(tail_flange) oct2d(body_af);
            hull() { slab(zt) oct2d(body_af); slab(zt + tail_tr) circle(d = tail_d1); }
            translate([0, 0, zt + tail_tr]) cylinder(d1 = tail_d1, d2 = tail_d2, h = tail_cone);
            translate([0, 0, zt + tail_tr + tail_cone]) cylinder(d = tail_d2, h = tail_nozzle);
        }
        translate([0, 0, z_cap - 1]) cylinder(d = cav_d, h = zt + tail_tr - z_cap + 1.01);
        translate([0, 0, zt + tail_tr]) cylinder(d1 = cav_d, d2 = tail_d2 - 6, h = tail_cone);
        translate([0, 0, zt + tail_tr + tail_cone - 0.01]) cylinder(d = tail_d2 - 6, h = tail_nozzle - 2.4);
        cable_gap(z_cap - 1, body_len);
        for (a = [225, 315]) rotate([0, 0, a]) translate([spigot_od/2 - 6, 0, body_len - 6]) rotate([0, 90, 0])
            cylinder(d = scr_pilot, h = 7, $fn = 24);
    }
}
module rear_cap() { rotate([180, 0, 0]) translate([0, 0, -z_rear]) rear_cap_local(); }

// =====================================================================================
//  BRAS DE FOURCHE — repère d'impression : à plat, face EXTÉRIEURE sur le plateau (z = 0),
//  X = avant du socle, Y = hauteur dans l'objet monté. Les couches sont dans le plan du bras.
// =====================================================================================
module fork_upper2d() {
    hull() {
        translate([0, Hp]) circle(r = fork_r);
        translate([-fork_foot/2 - fork_shoulder, tier_h]) square([fork_foot + 2*fork_shoulder, 8]);
    }
}
module fork_pivot2d() { translate([0, Hp, 0]) rotate([0, 0, tilt]) mirror([0, 1, 0]) children(); }
module fork_print() {
    c = 1.2;
    difference() {
        union() {
            hull() {                                                                  // bras chanfreiné
                slab(0) offset(delta = -c) fork_upper2d();
                slab(c, fork_t - 2*c) fork_upper2d();
                slab(fork_t - 0.01) offset(delta = -c) fork_upper2d();
            }
            hull() {                                                                  // tenon (entrée chanfreinée)
                translate([-fork_foot/2, 1.5, 0]) cube([fork_foot, tier_h, fork_t]);
                translate([-fork_foot/2 + 1, 0.3, 1]) cube([fork_foot - 2, 1, fork_t - 2]);
            }
        }
        fork_pivot2d() {
            // logement conique du tourillon (face intérieure)
            translate([0, 0, fork_t - pad_h - 0.3]) cylinder(d1 = pad_d + 2*fit - 0.6, d2 = pad_d + 2*pad_h + 2*fit, h = pad_h + 0.31);
            // 2 vis M3 vers la tête : lamage côté extérieur + voile sacrificiel d'une couche
            for (s = [-1, 1]) translate([0, s*fork_scr_r, 0]) {
                translate([0, 0, -0.01]) cylinder(d = scr_head, h = fork_cb + 0.01, $fn = 32);
                translate([0, 0, fork_cb + 0.2]) cylinder(d = scr_clear, h = fork_t, $fn = 24);
            }
            // moyeu d'aile : 2 aimants + trou du téton
            for (s = [-1, 1]) translate([mag_pos(s)[0], mag_pos(s)[1], -0.01]) cylinder(d = mag_d + mag_clear, h = mag_h + 0.2, $fn = 48);
            translate([0, 0, -0.01]) cylinder(d = peg_d + 0.4, h = peg_l + 0.6, $fn = 32);
        }
        // avant-trous des vis transversales socle -> tenon (traversent les couches)
        for (s = [-1, 1]) translate([s*fork_scr_x, tier_h/2, -1]) cylinder(d = scr_pilot, h = fork_t + 2, $fn = 24);
    }
}
module fork_world() { translate([0, y_out, 0]) rotate([90, 0, 0]) fork_print(); }   // bras côté +Y

// =====================================================================================
//  SOCLE — repère monde : z = 0 dessus de la semelle, +X = avant, plats de l'hexagone en ±Y
// =====================================================================================
module junction_frame() { translate([jx, 0, Hj]) rotate([0, -tilt, 0]) children(); }
module base_outline(d = 0) {
    offset(delta = d) intersection() { hex2d(base_af, 4); square([base_d - 2*corner_cut, 2*base_d], center = true); }
}
module cable_zone2d() {
    translate([jx, 0]) circle(d = cable_pass_d);
    translate([xa - 1, -cable_pass_d/2 - 0.3]) square([jx - xa + 1, cable_pass_d + 0.6]);                // sortie du canal
    offset(r = chicane_r) offset(delta = -chicane_r) {
        translate([xb, -splice_w/2]) square([splice_l, splice_w]);                             // dérivation 5 V / GND
        translate([xa - 5 - cap_len - 1, splice_w/2 - chicane_r - 1]) square([cap_len + 1, cap_dia + 1 + chicane_r + 1]);   // condensateur
    }
    translate([-x_in - 1, -cable_d/2 - 3]) square([xb + x_in + 2, cable_d + 6]);              // couloir du serre-câble
}
module veml2d() { translate([xs, 0]) square([veml_w + 0.5, veml_l + 0.5], center = true); }
module wire_duct2d() { translate([jx, -3]) square([xs - jx, 6]); }                            // 4 fils I2C vers le canal
module base_voids2d() { cable_zone2d(); veml2d(); wire_duct2d(); }
module bend_fillet() {       // congé r = cable_bend_r entre canal vertical et couloir (dans le toit et la tourelle)
    translate([x_r - cable_bend_r, cable_pass_d/2, z_roof]) rotate([90, 0, 0]) linear_extrude(cable_pass_d)
        difference() { translate([0, -1]) square([cable_bend_r + cable_pass_d/2, cable_bend_r + 1]); translate([0, cable_bend_r]) circle(r = cable_bend_r); }
}
module base() {
    difference() {
        union() {
            difference() {                                         // coque : gradin chanfreiné, évidé par dessous
                hull() {
                    slab(0) base_outline(-0.6); slab(0.6, tier_h - tier_ch - 0.6) base_outline();
                    slab(tier_h - 0.01) base_outline(-tier_ch);
                }
                translate([0, 0, -0.01]) linear_extrude(z_roof) base_outline(-base_wall);
            }
            intersection() {                                       // cloisons et massifs intérieurs
                linear_extrude(z_roof + 0.01) base_outline(-base_wall + 0.01);
                linear_extrude(tier_h) difference() {
                    union() {
                        mirror_y() translate([-fork_foot/2 - 6, y_in - 6]) square([fork_foot + 12, base_d]);   // massifs de fourche
                        translate([jx, 0]) circle(d = cable_pass_d + 8);                                       // moyeu du canal
                        offset(delta = 2.4) base_voids2d();                                                     // cloisons
                        mirror_x() mirror_y() translate(boss_xy) circle(d = 9, $fn = 32);                      // fûts de vis de semelle
                    }
                    base_voids2d();
                }
            }
            // barrette d'ancrage du collier (pont entre la paroi arrière et un plot)
            translate([-x_in - 1, -2, bar_z0]) cube([tie_len + 5.5, 4, 4]);
            translate([-x_in + tie_len, -2, bar_z0]) cube([4.5, 4, z_roof - bar_z0 + 0.1]);
            // canon pare-lumière autour du capteur
            translate([xs + veml_off[0], veml_off[1], z_roof - veml_gap + 1]) difference() {
                cylinder(d = veml_win_d + 3.6, h = veml_gap - 0.9, $fn = 48);
                translate([0, 0, -1]) cylinder(d = veml_win_d + 1, h = veml_gap + 2, $fn = 48);
            }
        }
        // mortaises traversantes des tenons de fourche
        mirror_y() translate([-fork_foot/2 - fit_slot, y_in - fit_slot, -1]) cube([fork_foot + 2*fit_slot, fork_t + 2*fit_slot, tier_h + 2]);
        // vis transversales (tête fraisée sur le flanc du socle)
        mirror_y() for (s = [-1, 1]) translate([s*fork_scr_x, base_af/2 + 0.01, tier_h/2]) rotate([90, 0, 0]) {
            cylinder(d = scr_clear, h = base_af/2 - y_in, $fn = 24);
            cylinder(d1 = scr_head, d2 = scr_clear, h = (scr_head - scr_clear)/2, $fn = 32);
        }
        // canal du câble à travers le toit + congé
        translate([jx, 0, z_roof - 1]) cylinder(d = cable_pass_d, h = roof_gap + 2);
        bend_fillet();
        // sortie arrière : passe-câble évasé
        translate([-base_d/2 + corner_cut, 0, 0]) {
            hull() {
                translate([-1, -cable_d/2 - 0.3, -0.01]) cube([base_wall + 2, cable_d + 0.6, 0.01]);
                translate([-1, 0, bar_z0 - cable_d/2 - 0.3]) rotate([0, 90, 0]) cylinder(d = cable_d + 0.6, h = base_wall + 2, $fn = 32);
            }
            hull() {
                translate([-0.01, -cable_d/2 - 1.5, -0.01]) cube([0.01, cable_d + 3, 0.01]);
                translate([-0.01, 0, bar_z0 - cable_d/2 - 0.3]) rotate([0, 90, 0]) cylinder(d1 = cable_d + 3, d2 = cable_d + 0.6, h = 1.2, $fn = 32);
                translate([1.2, -cable_d/2 - 0.3, -0.01]) cube([0.01, cable_d + 0.6, 0.01]);
            }
        }
        // fenêtre du capteur (évasée vers l'extérieur)
        translate([xs + veml_off[0], veml_off[1], z_roof - 0.01]) cylinder(d1 = veml_win_d, d2 = veml_win_d + 2*roof_gap, h = roof_gap + 0.02, $fn = 48);
        // ouvertures des cloisons pour les fils I2C
        translate([jx, -2.7, -0.01]) cube([cable_pass_d/2 + 5, 5.4, z_roof - 3]);
        translate([xs - veml_w/2 - 4, -2.7, -0.01]) cube([5, 5.4, z_roof - veml_gap - 2]);
        // vis de semelle et de tourelle
        mirror_x() mirror_y() translate([boss_xy[0], boss_xy[1], -0.01]) cylinder(d = scr_pilot, h = 9, $fn = 24);
        mirror_y() translate([jx, tur_scr_y, z_roof - 1]) cylinder(d = scr_clear, h = roof_gap + 2, $fn = 24);
    }
}
module base_print() { translate([0, 0, tier_h]) rotate([180, 0, 0]) base(); }

// tourelle passe-câble : pyramide + fût à sommet oblique, vissée par dessous (non porteuse)
module turret() {
    difference() {
        union() {
            hull() { translate([jx, 0, tier_h]) linear_extrude(0.01) hex2d(pyr_af1, 3); translate([jx, 0, tier_h + pyr_h]) linear_extrude(0.01) hex2d(pyr_af2, 3); }
            translate([jx, 0, tier_h + pyr_h - 0.5]) linear_extrude(col_h + 40) hex2d(col_af, 4, 30);
        }
        junction_frame() translate([-100, -100, 0]) cube([200, 200, 100]);      // sommet oblique, parallèle au plancher de la tête
        translate([jx, 0, tier_h - 1]) cylinder(d = cable_pass_d, h = Hj + 40);
        junction_frame() translate([0, 0, -2.5]) scale([1/cos(tilt), 1, 1]) cylinder(d1 = cable_pass_d, d2 = cable_pass_d + 5, h = 2.51);
        bend_fillet();
        mirror_y() translate([jx, tur_scr_y, tier_h - 0.01]) cylinder(d = scr_pilot, h = min(7, pyr_h - 1.2), $fn = 24);
    }
}
module turret_print() { translate([-jx, 0, -tier_h]) turret(); }

// semelle : face gravée sur le plateau (z = 0), texte en miroir pour être lu par dessous
module base_plate() {
    // plot qui pousse le capteur de lumière contre le toit (connecteurs en butée) : pas de colle
    translate([xs + veml_off[0], veml_off[1], plate_t - 0.01]) difference() {
        cylinder(d = veml_post_d, h = z_roof - veml_gap - 1.6 - veml_post_gap + 0.01, $fn = 40);
        translate([0, 0, 1]) cylinder(d = veml_post_d - 2.4, h = 20, $fn = 40);
    }
    difference() {
        hull() { slab(0, plate_t - 0.6) base_outline(); slab(plate_t - 0.01) base_outline(-0.6); }
        mirror_x() mirror_y() translate([boss_xy[0], boss_xy[1], 0]) {
            translate([0, 0, -1]) cylinder(d = scr_clear, h = plate_t + 2, $fn = 24);
            translate([0, 0, -0.01]) cylinder(d1 = scr_head, d2 = scr_clear, h = (scr_head - scr_clear)/2, $fn = 32);
        }
        mirror_x() mirror_y() translate([foot_xy[0], foot_xy[1], -0.01]) cylinder(d = foot_d, h = foot_h);
        translate([0, 0, -0.01]) linear_extrude(engrave_d + 0.01) mirror([1, 0, 0]) {
            translate([0, 12]) text(txt_1, size = 15, font = txt_font, halign = "center", valign = "center");
            translate([0, -6]) text(txt_2, size = 3.8, font = txt_font, halign = "center", valign = "center", spacing = 1.08);
            translate([-30, -13]) square([60, 0.8]);
            translate([0, -22]) text(txt_3, size = 6, font = txt_font, halign = "center", valign = "center");
        }
    }
}

// essais d'ajustement, à imprimer en premier :
//  1) l'arrière du berceau à l'échelle 1 (serrage du MaTouch, plots, fond, ouverture et encoche USB-C) :
//     poser le MaTouch dedans, brancher l'adaptateur coudé et le câble, vérifier que tout passe ;
//  2) le logement de l'anneau (à présenter derrière la pièce 1 : la fiche doit passer dans son trou) ;
//  3) au centre, le calibre du canal de câble (la fiche USB-C doit le traverser).
module test_fit() {
    intersection() { cradle(); cylinder(d = cradle_od + 1, h = floor_t + standoff + 8); }
    translate([cradle_od/2 + ring_od/2 + 8, 0, 0]) {
        difference() {
            cylinder(d = ring_od + 6, h = ring_h + 1.3);
            translate([0, 0, 1.2]) ring_seat(0.01);
            translate([0, 0, -1]) cylinder(d = ring_id - 4, h = 20);
        }
        difference() { cylinder(d = cable_pass_d + 6, h = 8); translate([0, 0, -1]) cylinder(d = cable_pass_d, h = 10); }
    }
}

// pièces TPU facultatives, chacune posée à plat sur le plateau
module tpu_foot() {          // dans les logements Ø10,5 × 1 de la semelle (colle cyano gel ou adhésif double face)
    cylinder(d = foot_d - 0.3, h = foot_h, $fn = 48);
    translate([0, 0, foot_h - 0.01]) cylinder(d1 = foot_d - 0.3, d2 = foot_d - 2, h = tpu_foot_h, $fn = 48);
}
module tpu_sensor_pad() {    // sur le plot de la semelle, à la place de la mousse ; son téton entre dans le plot
    difference() {
        union() {
            cylinder(d = veml_post_d, h = tpu_pad_t, $fn = 40);
            cylinder(d = veml_post_d - 2.4 - 0.3, h = tpu_pad_t + 2, $fn = 40);
        }
        translate([0, 0, -1]) cylinder(d = 2.5, h = 10, $fn = 24);
    }
}
module tpu_grommet() {       // manchon du passe-câble arrière : enfilé sur le câble coupé, avant la soudure du raccord
    difference() {
        union() {
            cylinder(d1 = cable_d + 2.8, d2 = cable_d + 0.4, h = 1.2, $fn = 40);      // épouse l'évasement extérieur
            cylinder(d = cable_d + 0.4, h = 1.2 + base_wall - 1.2 + 1, $fn = 40);      // dans la paroi, + 1 mm dedans
        }
        translate([0, 0, -1]) cylinder(d = cable_meas - 0.1, h = 10, $fn = 32);
    }
}
module tpu_kit() {
    for (i = [0:3]) translate([i*(foot_d + 3), 0, 0]) tpu_foot();
    translate([0, foot_d + 4, 0]) tpu_sensor_pad();
    translate([veml_post_d + 5, foot_d + 4, 0]) tpu_grommet();
}

// découpe par couleur d'une pièce posée sur le plateau : c = 1 dessous de z, c = 2 dessus
module split(z, c) {
    intersection() { children(); translate([-500, -500, c == 1 ? -1 : z]) cube([1000, 1000, c == 1 ? z + 0.999 : 1000]); }
}

// =====================================================================================
//  ASSEMBLAGE
// =====================================================================================
module head_to_world() {
    translate([0, 0, Hp]) rotate([0, -tilt, 0]) rotate([0, -90, 0]) rotate([0, 0, -90]) translate([0, 0, -z_piv]) children();
}
module assembly(ghost = true) {
    color("#eeeeea") base();
    color("#e4e4de") turret();
    color("#d8d8d2") translate([0, 0, -plate_t]) base_plate();
    color("#dcdcd6") mirror_y() fork_world();
    mirror_y() wing_place() {
        color("#f4f4f0") split(cell_h, 2) wing();
        color("#27304a") split(cell_h, 1) wing();
    }
    head_to_world() {
        color("#f4f4f0") body();
        color("#ffc266", 0.75) cradle_local();
        color("#e0e0da") ring_holder_local();
        color("#eeeeea") rear_cap_local();
        if (ghost) {
            color("#30343a") translate([0, 0, screen_recess]) {
                cylinder(d = mt_d, h = mt_rear_d == 0 ? mt_len : mt_crown_len);
                cylinder(d = mt_rear_d == 0 ? mt_d : mt_rear_d, h = mt_len);
            }
            color("#ffb347") translate([0, 0, screen_recess - 0.05]) cylinder(d = 54, h = 0.1);
            color("#226633") translate([0, 0, z_hold + 0.1]) difference() { cylinder(d = ring_od, h = ring_h); translate([0, 0, -1]) cylinder(d = ring_id, h = 9); }
            pcb_ghost();
        }
    }
    if (ghost) color("#226633") translate([xs, 0, z_roof - veml_gap - 0.8]) cube([veml_w, veml_l, 1.6], center = true);   // dessus de la carte à veml_gap sous le toit
}

if (part == "assembly") assembly();
else if (part == "section") difference() { assembly(); translate([-300, -300, -50]) cube([600, 300, 400]); }
else if (part == "body") body();
else if (part == "cradle") cradle();
else if (part == "ring_holder") ring_holder();
else if (part == "rear_cap") rear_cap();
else if (part == "fork_right") fork_print();
else if (part == "fork_left") mirror([1, 0, 0]) fork_print();
else if (part == "base") base_print();
else if (part == "turret") turret_print();
else if (part == "base_plate") base_plate();
else if (part == "base_plate_c1") split(engrave_d, 1) base_plate();
else if (part == "base_plate_c2") split(engrave_d, 2) base_plate();
else if (part == "wing") wing();
else if (part == "wing_c1") split(cell_h, 1) wing();
else if (part == "wing_c2") split(cell_h, 2) wing();
else if (part == "test_fit") test_fit();
else if (part == "tpu_kit") tpu_kit();
else if (part == "check_collision")       // doit être VIDE : tête contre fourche, tourelle, socle et ailes
    intersection() {
        head_to_world() { body(); rear_cap_local(); }
        union() { mirror_y() fork_world(); turret(); base(); mirror_y() wing_place() wing(); }
    }
else assert(false, str("Pièce inconnue : ", part));
