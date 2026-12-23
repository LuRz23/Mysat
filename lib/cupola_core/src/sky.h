// Positions du Soleil, de la Lune et des planètes visibles à l'œil nu, et passage aux
// coordonnées locales (azimut, hauteur). Précision de l'ordre de quelques minutes d'arc,
// largement suffisante pour une carte du ciel de 480 pixels.
#pragma once
#include <cstdint>

#include "astro.h"

namespace cupola {

enum class Body { Sun, Moon, Mercury, Venus, Mars, Jupiter, Saturn };
constexpr int kBodyCount = 7;

struct Equatorial {
  double raDeg, decDeg;
  double distance;  // en unités astronomiques, sauf la Lune : en rayons terrestres
};

struct Horizontal {
  double azimuthDeg;   // 0 = nord, 90 = est
  double altitudeDeg;  // hauteur au-dessus de l'horizon
};

// Position géocentrique à la date donnée.
Equatorial bodyPosition(Body body, int64_t unixSeconds);
const char* bodyNameFr(Body body);

Horizontal horizontalFromEquatorial(const Observer& obs, int64_t unixSeconds, double raDeg, double decDeg);

// Position d'un astre dans le ciel de l'observateur (avec la parallaxe pour la Lune).
Horizontal bodyHorizontal(Body body, const Observer& obs, int64_t unixSeconds);

// Angle entre l'astre et le Soleil vus de la Terre, en degrés (0 = conjonction, 180 = opposition).
double elongationDeg(Body body, int64_t unixSeconds);

// Part du disque lunaire éclairée, de 0 (nouvelle lune) à 1 (pleine lune).
double moonIlluminatedFraction(int64_t unixSeconds);

// Passage rapide (en simple précision) de milliers d'étoiles aux coordonnées locales.
class SkyProjector {
 public:
  SkyProjector(const Observer& obs, int64_t unixSeconds);
  // Renvoie false si l'étoile est sous l'horizon.
  bool project(float raRad, float decRad, float* azimuthRad, float* altitudeRad) const;

 private:
  float lst_, sinLat_, cosLat_;
};

}  // namespace cupola
