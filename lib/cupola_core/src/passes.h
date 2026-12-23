// Recherche des passages d'un satellite au-dessus de l'observateur.
#pragma once
#include <cstdint>

#include "astro.h"
#include "orbit.h"

namespace cupola {

struct Pass {
  int64_t riseUnix = 0;  // lever (franchissement de l'élévation minimale)
  int64_t peakUnix = 0;  // culmination
  int64_t setUnix = 0;   // coucher
  double riseAzDeg = 0, peakAzDeg = 0, setAzDeg = 0;
  double peakElDeg = 0;
  // Visible à l'œil nu : ciel assez sombre et satellite éclairé, au moins un moment au-dessus de 10°.
  bool visible = false;
  int64_t visibleFromUnix = 0, visibleToUnix = 0;
};

struct PassOptions {
  double minElevationDeg = 10;       // en dessous, le passage est ignoré (trop bas pour être vu)
  double horizonDeg = 0;             // élévation de début et de fin du passage
  double maxSunElevationDeg = -6;    // crépuscule civil : ciel assez sombre
  int64_t searchSeconds = 3 * 86400;
  bool visibleOnly = false;
};

// Prochain passage dont la fin est après `fromUnix` (un passage en cours est donc renvoyé).
bool findNextPass(const Satellite& sat, const Observer& obs, int64_t fromUnix, const PassOptions& options, Pass* out);

// Azimut en toutes lettres : "nord", "sud-ouest"...
const char* cardinalFr(double azimuthDeg);

}  // namespace cupola
