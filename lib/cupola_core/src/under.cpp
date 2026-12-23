#include "under.h"

#include <cmath>
#include <ctime>

namespace cupola {

namespace {

const char* kDayLayer = "VIIRS_NOAA20_CorrectedReflectance_TrueColor";
const char* kNightLayer = "VIIRS_CityLights_2012";
// L'image d'une journée n'est complète sur tout le globe que le lendemain vers 6 h UTC.
const int64_t kDayImageDelayS = 30 * 3600;

bool stationPosition(const Satellite& iss, int64_t unixSeconds, Vec3* out) {
  return iss.valid() && iss.positionEcef(static_cast<double>(unixSeconds), out);
}

// Fait-il jour au sol, à la verticale de la station ?
bool groundLit(const Satellite& iss, int64_t unixSeconds, bool* lit) {
  Vec3 p;
  if (!stationPosition(iss, unixSeconds, &p)) return false;
  double lat, lon;
  subPoint(p, &lat, &lon);
  *lit = lookAngles({lat, lon, 0}, sunEcef(unixSeconds)).elevationDeg >= 0;
  return true;
}

}  // namespace

void subPoint(const Vec3& p, double* latDeg, double* lonDeg) {
  // Latitude géodésique approchée : à l'altitude de la station, l'écart reste sous 3 km.
  const double f = 1.0 / 298.257223563;
  const double e2 = f * (2 - f);
  *latDeg = std::atan2(p.z, std::sqrt(p.x * p.x + p.y * p.y) * (1 - e2)) / kDeg;
  *lonDeg = std::atan2(p.y, p.x) / kDeg;
}

bool planUnderView(const Satellite& iss, int64_t nowUnix, UnderView* out) {
  Vec3 p;
  if (!stationPosition(iss, nowUnix + kUnderLeadS, &p)) return false;
  double lat, lon;
  subPoint(p, &lat, &lon);
  // Le serveur ne sait pas enjamber la ligne de changement de date : la vue s'arrête au bord.
  const double reach = 180.0 - (kUnderHeightDeg / 2.0) / std::cos(lat * kDeg);
  out->centerLatDeg = lat;
  out->centerLonDeg = lon < -reach ? -reach : lon > reach ? reach : lon;
  out->night = lookAngles({lat, lon, 0}, sunEcef(nowUnix + kUnderLeadS)).elevationDeg < 0;
  out->dayUnix = out->night ? 0 : ((nowUnix - kDayImageDelayS) / 86400) * 86400;
  return true;
}

std::string underUrl(const UnderView& view, int sizePx) {
  const BBox box = squareBBox(view.centerLatDeg, view.centerLonDeg, kUnderHeightDeg);
  if (view.night) return gibsUrl(kNightLayer, box, sizePx);
  time_t t = static_cast<time_t>(view.dayUnix);
  struct tm tmv;
  gmtime_r(&t, &tmv);
  char date[16];
  std::strftime(date, sizeof date, "%Y-%m-%d", &tmv);
  return gibsUrl(kDayLayer, box, sizePx, date);
}

void underPixel(const UnderView& view, int sizePx, double latDeg, double lonDeg, int* x, int* y) {
  const BBox box = squareBBox(view.centerLatDeg, view.centerLonDeg, kUnderHeightDeg);
  double dLon = std::fmod(lonDeg - view.centerLonDeg, 360.0);
  if (dLon > 180) dLon -= 360;
  if (dLon < -180) dLon += 360;
  const double fx = 0.5 + dLon / (box.lonMax - box.lonMin);
  const double fy = (box.latMax - latDeg) / (box.latMax - box.latMin);
  *x = static_cast<int>(std::lround(fx * sizePx));
  *y = static_cast<int>(std::lround(fy * sizePx));
}

bool nextGroundSunEvent(const Satellite& iss, int64_t nowUnix, int* secondsUntil, bool* sunrise) {
  bool litNow;
  if (!groundLit(iss, nowUnix, &litNow)) return false;
  const int step = 20, horizon = 100 * 60;  // une orbite dure environ 92 minutes
  for (int ahead = step; ahead <= horizon; ahead += step) {
    bool lit;
    if (!groundLit(iss, nowUnix + ahead, &lit)) return false;
    if (lit == litNow) continue;
    int before = ahead - step, after = ahead;  // le changement est entre les deux : on resserre
    while (after - before > 1) {
      const int middle = (before + after) / 2;
      if (!groundLit(iss, nowUnix + middle, &lit)) return false;
      (lit == litNow ? before : after) = middle;
    }
    *secondsUntil = after;
    *sunrise = !litNow;
    return true;
  }
  return false;
}

}  // namespace cupola
