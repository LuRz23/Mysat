// Photos d'astronautes (base « Gateway to Astronaut Photography of Earth » de la NASA) :
// index des photos par lieu survolé, et mise au format de l'écran.
#pragma once
#include <cstdint>
#include <string>

namespace cupola {

// Une photo de l'index. Le fichier d'index (fabriqué par tools/make_photo_index.py et publié sur
// l'hébergement) contient une photo par ligne :
//   ISS074-E-587704;9.9;-52.2;20260516;Nom du lieu
// soit l'identifiant NASA (mission-pellicule-vue), la latitude et la longitude du point survolé
// par la station à la prise de vue, la date AAAAMMJJ, et un nom de lieu qui peut être vide.
struct PhotoRef {
  char id[24] = "";
  float latDeg = 0, lonDeg = 0;
  uint32_t date = 0;
  char place[40] = "";
};

constexpr double kPhotoRangeKm = 600.0;  // au-delà, la photo ne montre plus la région survolée

// Lit l'index. Les lignes mal formées sont ignorées. Renvoie le nombre de photos lues.
int parsePhotoIndex(const char* text, PhotoRef* out, int capacity);

// Photo prise le plus près d'un point du sol, ou nullptr s'il n'y en a pas à portée.
const PhotoRef* nearestPhoto(const PhotoRef* photos, int count, double latDeg, double lonDeg,
                             double maxKm = kPhotoRangeKm);

// Adresse de la version « small » (640 pixels de large environ) sur le site de la NASA.
std::string photoUrl(const PhotoRef& photo);

// "16 mai 2026" à partir de la date de l'index ; vide si elle est invalide.
std::string photoDateFr(uint32_t date);

// Recadre au centre une image RGB565 de w×h en carré, et la ramène à size×size (interpolation
// bilinéaire). Les photos arrivent en 640×427 environ, en paysage ou en portrait.
void cropScaleRgb565(const uint16_t* src, int w, int h, uint16_t* dst, int size);

}  // namespace cupola
