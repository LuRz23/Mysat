// Catalogue d'étoiles et tracés de constellations (coordonnées J2000), générés par tools/make_sky_data.py.
#pragma once
#include <cstdint>

namespace cupola {

struct SkyStar {
  uint16_t ra;   // ascension droite : 0..65535 = 0..360°
  int16_t dec;   // déclinaison : ±32767 = ±90°
  uint8_t mag;   // (magnitude + 2) × 25
  uint8_t bv;    // (indice de couleur B-V + 0,5) × 100
};

extern const int kSkyStarCount;
extern const SkyStar kSkyStars[];  // triées de la plus brillante à la plus faible

// Suite de tracés : [nombre de points, ra, dec, ra, dec, ...], même codage que les étoiles
// (la déclinaison est un int16 rangé dans un uint16).
extern const int kSkyLineCount;
extern const int kSkyLineWords;
extern const uint16_t kSkyLines[];

inline float skyRaRad(uint16_t ra) { return ra * (6.28318530718f / 65536.0f); }
inline float skyDecRad(int16_t dec) { return dec * (1.57079632679f / 32767.0f); }
inline float skyMagnitude(uint8_t mag) { return mag / 25.0f - 2.0f; }

}  // namespace cupola
