// Réglages de l'objet et valeurs par défaut (modifiables plus tard via cupola.local).
#pragma once
#include <cstdint>

#include "astro.h"
#include "ring.h"

namespace cupola {

struct Config {
  Observer home{43.5528, 7.0174, 25};  // Cannes
  const char* timezone = "CET-1CEST,M3.5.0,M10.5.0/3";  // Europe/Paris

  // MTG-I2 : valeurs prévues, à remplacer par les éléments orbitaux réels.
  double mtgI2LonDeg = 9.5;
  uint32_t mtgI2Norad = 100530;
  // Lancement réel : 27/08/2026 à 20h11 UTC, soit 22h11 à Paris et 17h11 à Kourou (ESA, eoPortal).
  int64_t mtgI2LaunchUnix = 1787861460;

  // L'imagerie affichée vient pour l'instant de MTG-I1, à 0°.
  const char* imageLayer = "mtg_fd:rgb_geocolour";
  const char* imageCredit = "Vue par MTG-I1 - EUMETSAT";
  double imageSatLonDeg = 0.0;
  uint32_t imageRefreshS = 600;
  uint32_t imageTimeoutS = 90;

  uint32_t issNorad = 25544;
  bool issVisibleOnly = false;  // ne signaler que les passages visibles à l'œil nu
  uint32_t issAlertS = 300;     // un passage visible prend la main ce délai avant son lever

  // Carte du ciel : false = est à droite, comme l'anneau et l'écran ISS (le ciel « posé » sur le
  // bureau, vu de dessus) ; true = est à gauche, comme une carte qu'on tient au-dessus de sa tête.
  bool skyEastLeft = false;

  RingGeometry ring;
  uint8_t ringMaxBrightness = 76;  // environ 30 % de 255
  uint8_t screenBrightness = 200;

  // Veille nuit : de nightStartHour (inclus) à nightEndHour (exclu), heure locale.
  uint8_t nightStartHour = 22, nightEndHour = 7;
  uint8_t nightScreenBrightness = 0;  // 0 = écran éteint ; l'anneau est toujours éteint la nuit
  uint32_t inactivityS = 300;
  uint8_t nightlightMinutes = 30;  // durée de la veilleuse avant extinction

  // Capteur de lumière VEML7700 (s'il est branché) : écran et anneau suivent l'éclairage de la
  // pièce, et pendant la plage de nuit la veille ne commence qu'une fois la lumière éteinte.
  bool autoLight = true;
};

}  // namespace cupola
