#include "cities.h"

#include <cmath>
#include <cstdlib>

namespace cupola {

namespace {

const int kScanStepS = 15, kScanHorizonS = 10 * 60;
const double kKmPerDeg = 111.19;

// Plus grande ville à portée d'un point du sol, ou nullptr.
const City* cityNear(double latDeg, double lonDeg) {
  const float rangeDeg = static_cast<float>(kCityRangeKm / kKmPerDeg);
  const int lat100 = static_cast<int>(std::lround(latDeg * 100)), reach100 = static_cast<int>(rangeDeg * 100) + 1;
  const float cosLat = static_cast<float>(std::cos(latDeg * kDeg));
  for (int i = 0; i < kCityCount; i++) {
    const City& city = kCities[i];
    if (std::abs(city.lat100 - lat100) > reach100) continue;  // tri rapide : la plupart s'arrêtent ici
    float dLon = city.lon100 / 100.0f - static_cast<float>(lonDeg);
    if (dLon > 180) dLon -= 360;
    if (dLon < -180) dLon += 360;
    const float dx = dLon * cosLat, dy = city.lat100 / 100.0f - static_cast<float>(latDeg);
    if (dx * dx + dy * dy <= rangeDeg * rangeDeg) return &city;
  }
  return nullptr;
}

}  // namespace

int citiesInView(const UnderView& view, int sizePx, int maxCount, CityInView* out) {
  const int half = sizePx / 2;
  const int reach = half * 85 / 100;                              // le bord de l'écran rond rogne les noms
  const int top = sizePx * 24 / 100, bottom = sizePx * 74 / 100;  // bandeaux du haut et du bas
  const int gapX = sizePx * 30 / 100, gapY = sizePx * 6 / 100;    // place d'un nom
  int count = 0;
  for (int i = 0; i < kCityCount && count < maxCount; i++) {
    const City& city = kCities[i];
    if (std::fabs(city.lat100 / 100.0 - view.centerLatDeg) > kUnderHeightDeg / 2) continue;
    int x, y;
    underPixel(view, sizePx, city.lat100 / 100.0, city.lon100 / 100.0, &x, &y);
    const int dx = x - half, dy = y - half;
    if (y < top || y > bottom || dx * dx + dy * dy > reach * reach) continue;
    bool crowded = false;
    for (int k = 0; k < count; k++)
      crowded = crowded || (std::abs(out[k].x - x) < gapX && std::abs(out[k].y - y) < gapY);
    if (crowded) continue;
    out[count++] = {&city, x, y};
  }
  return count;
}

bool nextCityOnTrack(const Satellite& iss, int64_t nowUnix, CityAhead* out) {
  if (!iss.valid()) return false;
  for (int ahead = 0; ahead <= kScanHorizonS; ahead += kScanStepS) {
    Vec3 p;
    if (!iss.positionEcef(static_cast<double>(nowUnix + ahead), &p)) return false;
    double lat, lon;
    subPoint(p, &lat, &lon);
    if (const City* city = cityNear(lat, lon)) {
      out->city = city;
      out->seconds = ahead;
      return true;
    }
  }
  return false;
}

}  // namespace cupola
