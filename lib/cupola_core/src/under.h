// Vue « Sous l'ISS » : quelle image de la Terre demander pour le point que la station survole.
// Les images viennent du service GIBS de la NASA (sans clé) : vue satellite de jour,
// carte des lumières nocturnes de nuit. Ce ne sont pas des photos prises depuis la station.
#pragma once
#include <cstdint>
#include <string>

#include "orbit.h"
#include "wms.h"

namespace cupola {

constexpr double kUnderHeightDeg = 24.0;  // hauteur de la vue en latitude, soit environ 2 700 km
constexpr int kUnderRefreshS = 120;       // la station traverse un tiers de la vue en deux minutes
constexpr int kUnderLeadS = 60;           // l'image est centrée là où sera la station à mi-parcours

struct UnderView {
  double centerLatDeg = 0, centerLonDeg = 0;
  bool night = false;   // il fait nuit au sol : on montre les lumières des villes
  int64_t dayUnix = 0;  // jour de prise de vue de l'image de jour (0 de nuit)
};

// Point du sol à la verticale d'une position ECEF.
void subPoint(const Vec3& ecef, double* latDeg, double* lonDeg);

// Vue à demander maintenant. Renvoie false si la position de la station est inconnue.
bool planUnderView(const Satellite& iss, int64_t nowUnix, UnderView* out);

std::string underUrl(const UnderView& view, int sizePx);

// Position d'un point dans la vue (origine en haut à gauche). Le résultat peut être hors cadre ;
// la longitude est ramenée du même côté de la ligne de changement de date que le centre.
void underPixel(const UnderView& view, int sizePx, double latDeg, double lonDeg, int* x, int* y);

// Prochain lever ou coucher de soleil au sol, à la verticale de la station, cherché sur une orbite.
// (Vue de la station elle-même, la nuit disparaît quelques jours par an ; au sol, jamais.)
bool nextGroundSunEvent(const Satellite& iss, int64_t nowUnix, int* secondsUntil, bool* sunrise);

}  // namespace cupola
