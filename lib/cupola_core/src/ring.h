// Correspondance entre une direction (azimut) et les LED de l'anneau.
#pragma once
#include <cmath>

namespace cupola {

struct RingGeometry {
  int ledCount = 24;
  double northOffsetDeg = 0;  // azimut vers lequel pointe physiquement la LED 0
  bool clockwise = true;      // sens de numérotation vu de dessus
};

// Position fractionnaire sur l'anneau, dans [0, ledCount).
inline double ringPosition(const RingGeometry& g, double azimuthDeg) {
  double rel = std::fmod(azimuthDeg - g.northOffsetDeg, 360.0);
  if (rel < 0) rel += 360.0;
  if (!g.clockwise) rel = std::fmod(360.0 - rel, 360.0);
  return rel / 360.0 * g.ledCount;
}

// LED la plus proche de l'azimut.
inline int ringLed(const RingGeometry& g, double azimuthDeg) {
  return static_cast<int>(std::lround(ringPosition(g, azimuthDeg))) % g.ledCount;
}

// Poids (0..1) d'une LED pour un point lumineux à `position`, étalé sur `widthLeds` LED.
// Permet un déplacement fluide entre deux LED.
inline double ringWeight(const RingGeometry& g, double position, int led, double widthLeds = 1.0) {
  double d = std::fabs(position - led);
  if (d > g.ledCount / 2.0) d = g.ledCount - d;
  const double w = 1.0 - d / widthLeds;
  return w > 0 ? w : 0;
}

}  // namespace cupola
