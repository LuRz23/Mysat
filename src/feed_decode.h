// Décodage des images des onglets en direct : JPEG ou PNG de taille quelconque, ramenés à
// l'écran selon un Fit, et superposition des éclairs. Ne dépend que des deux décodeurs,
// pour pouvoir être vérifié sur PC avec les vrais fichiers des serveurs.
#pragma once
#include <JPEGDEC.h>
#include <PNGdec.h>

#include <cstddef>
#include <cstdint>

#include "feeds.h"

namespace feed_decode {

constexpr int kScreen = 480;

// Décode `data` dans `screen` (RGB565, 480x480). Refuse le JPEG progressif et les images
// trop petites pour le recadrage demandé.
bool decode(JPEGDEC* jpeg, PNG* png, const uint8_t* data, size_t size, const cupola::Fit& fit, uint16_t* screen);

// Assombrit de moitié l'image déjà décodée, pour que les éclairs ressortent.
void darken(uint16_t* screen);

// Dessine par-dessus `screen` les éclairs d'un PNG transparent de 480x480 et les compte par direction.
bool overlayLightning(PNG* png, const uint8_t* data, size_t size, uint16_t* screen, cupola::LightningBins* bins);

}  // namespace feed_decode
