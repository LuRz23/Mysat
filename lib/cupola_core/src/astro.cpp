#include "astro.h"

#include <cmath>

namespace cupola {

namespace {
double wrap360(double deg) {
  deg = std::fmod(deg, 360.0);
  return deg < 0 ? deg + 360.0 : deg;
}
double dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
double norm(const Vec3& a) { return std::sqrt(dot(a, a)); }
}  // namespace

double julianDate(int64_t unixSeconds) { return unixSeconds / 86400.0 + 2440587.5; }

double gmstRad(double jd) {
  const double d = jd - 2451545.0;
  const double t = d / 36525.0;
  const double deg = 280.46061837 + 360.98564736629 * d + 0.000387933 * t * t - t * t * t / 38710000.0;
  return wrap360(deg) * kDeg;
}

Vec3 sunEcef(int64_t unixSeconds) {
  // Formules basse précision de l'Astronomical Almanac (~0,01°), largement suffisant ici.
  const double jd = julianDate(unixSeconds);
  const double n = jd - 2451545.0;
  const double meanLon = wrap360(280.460 + 0.9856474 * n) * kDeg;
  const double g = wrap360(357.528 + 0.9856003 * n) * kDeg;
  const double lambda = meanLon + (1.915 * std::sin(g) + 0.020 * std::sin(2 * g)) * kDeg;
  const double eps = (23.439 - 0.0000004 * n) * kDeg;
  const double r = (1.00014 - 0.01671 * std::cos(g) - 0.00014 * std::cos(2 * g)) * kAuKm;

  const double xi = r * std::cos(lambda);
  const double yi = r * std::cos(eps) * std::sin(lambda);
  const double zi = r * std::sin(eps) * std::sin(lambda);

  const double th = gmstRad(jd);
  return {xi * std::cos(th) + yi * std::sin(th), -xi * std::sin(th) + yi * std::cos(th), zi};
}

Vec3 observerEcef(const Observer& obs) {
  const double f = 1.0 / 298.257223563;
  const double e2 = f * (2 - f);
  const double lat = obs.latDeg * kDeg, lon = obs.lonDeg * kDeg;
  const double h = obs.altM / 1000.0;
  const double nu = kEarthRadiusKm / std::sqrt(1 - e2 * std::sin(lat) * std::sin(lat));
  return {(nu + h) * std::cos(lat) * std::cos(lon), (nu + h) * std::cos(lat) * std::sin(lon),
          (nu * (1 - e2) + h) * std::sin(lat)};
}

Vec3 geoSatEcef(double lonDeg) {
  return {kGeoRadiusKm * std::cos(lonDeg * kDeg), kGeoRadiusKm * std::sin(lonDeg * kDeg), 0.0};
}

LookAngles lookAngles(const Observer& obs, const Vec3& target) {
  const Vec3 o = observerEcef(obs);
  const Vec3 d{target.x - o.x, target.y - o.y, target.z - o.z};
  const double lat = obs.latDeg * kDeg, lon = obs.lonDeg * kDeg;
  const double east = -std::sin(lon) * d.x + std::cos(lon) * d.y;
  const double north = -std::sin(lat) * std::cos(lon) * d.x - std::sin(lat) * std::sin(lon) * d.y + std::cos(lat) * d.z;
  const double up = std::cos(lat) * std::cos(lon) * d.x + std::cos(lat) * std::sin(lon) * d.y + std::sin(lat) * d.z;
  const double range = norm(d);
  return {wrap360(std::atan2(east, north) / kDeg), std::asin(up / range) / kDeg, range};
}

double sunlitFraction(const Vec3& sat, const Vec3& sun) {
  const double sunDist = norm(sun);
  const Vec3 u{sun.x / sunDist, sun.y / sunDist, sun.z / sunDist};
  const double along = dot(sat, u);
  if (along >= 0) return 1.0;  // côté jour de la Terre
  const double behind = -along;
  const Vec3 perp{sat.x - along * u.x, sat.y - along * u.y, sat.z - along * u.z};
  const double offAxis = norm(perp);
  const double umbra = kEarthRadiusKm - behind * (kSunRadiusKm - kEarthRadiusKm) / sunDist;
  const double penumbra = kEarthRadiusKm + behind * (kSunRadiusKm + kEarthRadiusKm) / sunDist;
  if (offAxis <= umbra) return 0.0;
  if (offAxis >= penumbra) return 1.0;
  return (offAxis - umbra) / (penumbra - umbra);
}

}  // namespace cupola
