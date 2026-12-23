#include "sky.h"

#include <cmath>

// Éphémérides simplifiées d'après Paul Schlyter, « How to compute planetary positions »
// (https://stjarnhimlen.se/comp/ppcomp.html) : éléments orbitaux linéaires en temps,
// plus les principales perturbations pour la Lune, Jupiter et Saturne.

namespace cupola {

namespace {

double rev(double deg) {
  deg = std::fmod(deg, 360.0);
  return deg < 0 ? deg + 360.0 : deg;
}
double sind(double d) { return std::sin(d * kDeg); }
double cosd(double d) { return std::cos(d * kDeg); }

// Jours depuis le 31 décembre 1999 à 0 h UT (l'origine de Schlyter).
double dayNumber(int64_t unixSeconds) { return unixSeconds / 86400.0 - 10956.0; }

struct Elements {
  double N, i, w, a, e, M;
};

Elements elements(Body body, double d) {
  switch (body) {
    case Body::Sun: return {0, 0, 282.9404 + 4.70935e-5 * d, 1.0, 0.016709 - 1.151e-9 * d, 356.0470 + 0.9856002585 * d};
    case Body::Moon: return {125.1228 - 0.0529538083 * d, 5.1454, 318.0634 + 0.1643573223 * d, 60.2666, 0.054900, 115.3654 + 13.0649929509 * d};
    case Body::Mercury: return {48.3313 + 3.24587e-5 * d, 7.0047 + 5.00e-8 * d, 29.1241 + 1.01444e-5 * d, 0.387098, 0.205635 + 5.59e-10 * d, 168.6562 + 4.0923344368 * d};
    case Body::Venus: return {76.6799 + 2.46590e-5 * d, 3.3946 + 2.75e-8 * d, 54.8910 + 1.38374e-5 * d, 0.723330, 0.006773 - 1.302e-9 * d, 48.0052 + 1.6021302244 * d};
    case Body::Mars: return {49.5574 + 2.11081e-5 * d, 1.8497 - 1.78e-8 * d, 286.5016 + 2.92961e-5 * d, 1.523688, 0.093405 + 2.516e-9 * d, 18.6021 + 0.5240207766 * d};
    case Body::Jupiter: return {100.4542 + 2.76854e-5 * d, 1.3030 - 1.557e-7 * d, 273.8777 + 1.64505e-5 * d, 5.20256, 0.048498 + 4.469e-9 * d, 19.8950 + 0.0830853001 * d};
    case Body::Saturn: return {113.6634 + 2.38980e-5 * d, 2.4886 - 1.081e-7 * d, 339.3939 + 2.97661e-5 * d, 9.55475, 0.055546 - 9.499e-9 * d, 316.9670 + 0.0334442282 * d};
  }
  return {};
}

// Longitude et latitude écliptiques et distance, dans le plan de l'orbite ramené à l'écliptique.
struct Ecliptic {
  double lon, lat, r;
};

Ecliptic orbitPosition(const Elements& el) {
  const double M = rev(el.M);
  double E = M + el.e / kDeg * sind(M) * (1.0 + el.e * cosd(M));
  for (int k = 0; k < 8; k++) E -= (E - el.e / kDeg * sind(E) - M) / (1.0 - el.e * cosd(E));
  const double xv = el.a * (cosd(E) - el.e);
  const double yv = el.a * std::sqrt(1.0 - el.e * el.e) * sind(E);
  const double v = std::atan2(yv, xv) / kDeg;
  const double r = std::sqrt(xv * xv + yv * yv);
  const double u = v + el.w;
  const double x = r * (cosd(el.N) * cosd(u) - sind(el.N) * sind(u) * cosd(el.i));
  const double y = r * (sind(el.N) * cosd(u) + cosd(el.N) * sind(u) * cosd(el.i));
  const double z = r * sind(u) * sind(el.i);
  return {rev(std::atan2(y, x) / kDeg), std::atan2(z, std::sqrt(x * x + y * y)) / kDeg, r};
}

Vec3 toRect(const Ecliptic& p) { return {p.r * cosd(p.lon) * cosd(p.lat), p.r * sind(p.lon) * cosd(p.lat), p.r * sind(p.lat)}; }

// Position géocentrique en coordonnées écliptiques rectangulaires.
Vec3 geocentricEcliptic(Body body, double d) {
  const Elements sunEl = elements(Body::Sun, d);
  const Ecliptic sun = orbitPosition(sunEl);
  if (body == Body::Sun) return toRect(sun);

  const Elements el = elements(body, d);
  Ecliptic p = orbitPosition(el);

  if (body == Body::Moon) {
    const double Ms = rev(sunEl.M), Mm = rev(el.M);
    const double Ls = Ms + sunEl.w, Lm = Mm + el.w + el.N;
    const double D = Lm - Ls, F = Lm - el.N;
    p.lon += -1.274 * sind(Mm - 2 * D) + 0.658 * sind(2 * D) - 0.186 * sind(Ms) - 0.059 * sind(2 * Mm - 2 * D) -
             0.057 * sind(Mm - 2 * D + Ms) + 0.053 * sind(Mm + 2 * D) + 0.046 * sind(2 * D - Ms) +
             0.041 * sind(Mm - Ms) - 0.035 * sind(D) - 0.031 * sind(Mm + Ms) - 0.015 * sind(2 * F - 2 * D) +
             0.011 * sind(Mm - 4 * D);
    p.lat += -0.173 * sind(F - 2 * D) - 0.055 * sind(Mm - F - 2 * D) - 0.046 * sind(Mm + F - 2 * D) +
             0.033 * sind(F + 2 * D) + 0.017 * sind(2 * Mm + F);
    p.r += -0.58 * cosd(Mm - 2 * D) - 0.46 * cosd(2 * D);
    return toRect(p);  // la Lune tourne autour de la Terre : déjà géocentrique
  }

  if (body == Body::Jupiter || body == Body::Saturn) {
    const double Mj = rev(elements(Body::Jupiter, d).M), Msat = rev(elements(Body::Saturn, d).M);
    if (body == Body::Jupiter) {
      p.lon += -0.332 * sind(2 * Mj - 5 * Msat - 67.6) - 0.056 * sind(2 * Mj - 2 * Msat + 21) +
               0.042 * sind(3 * Mj - 5 * Msat + 21) - 0.036 * sind(Mj - 2 * Msat) + 0.022 * cosd(Mj - Msat) +
               0.023 * sind(2 * Mj - 3 * Msat + 52) - 0.016 * sind(Mj - 5 * Msat - 69);
    } else {
      p.lon += 0.812 * sind(2 * Mj - 5 * Msat - 67.6) - 0.229 * cosd(2 * Mj - 4 * Msat - 2) +
               0.119 * sind(Mj - 2 * Msat - 3) + 0.046 * sind(2 * Mj - 6 * Msat - 69) + 0.014 * sind(Mj - 3 * Msat + 32);
      p.lat += -0.020 * cosd(2 * Mj - 4 * Msat - 2) + 0.018 * sind(2 * Mj - 6 * Msat - 49);
    }
  }
  const Vec3 helio = toRect(p), s = toRect(sun);
  return {helio.x + s.x, helio.y + s.y, helio.z + s.z};
}

double angleBetween(const Vec3& a, const Vec3& b) {
  const double dot = a.x * b.x + a.y * b.y + a.z * b.z;
  const double na = std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z), nb = std::sqrt(b.x * b.x + b.y * b.y + b.z * b.z);
  double c = dot / (na * nb);
  c = c > 1 ? 1 : c < -1 ? -1 : c;
  return std::acos(c) / kDeg;
}

}  // namespace

Equatorial bodyPosition(Body body, int64_t unixSeconds) {
  const double d = dayNumber(unixSeconds);
  const Vec3 g = geocentricEcliptic(body, d);
  const double ecl = 23.4393 - 3.563e-7 * d;
  const double xe = g.x, ye = g.y * cosd(ecl) - g.z * sind(ecl), ze = g.y * sind(ecl) + g.z * cosd(ecl);
  return {rev(std::atan2(ye, xe) / kDeg), std::atan2(ze, std::sqrt(xe * xe + ye * ye)) / kDeg,
          std::sqrt(xe * xe + ye * ye + ze * ze)};
}

const char* bodyNameFr(Body body) {
  static const char* names[kBodyCount] = {"Soleil", "Lune", "Mercure", "Vénus", "Mars", "Jupiter", "Saturne"};
  return names[static_cast<int>(body)];
}

Horizontal horizontalFromEquatorial(const Observer& obs, int64_t unixSeconds, double raDeg, double decDeg) {
  const double lst = gmstRad(julianDate(unixSeconds)) / kDeg + obs.lonDeg;
  const double ha = lst - raDeg;
  const double x = cosd(ha) * cosd(decDeg), y = sind(ha) * cosd(decDeg), z = sind(decDeg);
  const double xh = x * sind(obs.latDeg) - z * cosd(obs.latDeg);
  const double zh = x * cosd(obs.latDeg) + z * sind(obs.latDeg);
  return {rev(std::atan2(y, xh) / kDeg + 180.0), std::asin(zh) / kDeg};
}

Horizontal bodyHorizontal(Body body, const Observer& obs, int64_t unixSeconds) {
  const Equatorial eq = bodyPosition(body, unixSeconds);
  Horizontal h = horizontalFromEquatorial(obs, unixSeconds, eq.raDeg, eq.decDeg);
  // La Lune est assez proche pour paraître jusqu'à 1° plus basse que vue du centre de la Terre.
  if (body == Body::Moon) h.altitudeDeg -= std::asin(1.0 / eq.distance) / kDeg * cosd(h.altitudeDeg);
  return h;
}

double elongationDeg(Body body, int64_t unixSeconds) {
  const double d = dayNumber(unixSeconds);
  return angleBetween(geocentricEcliptic(body, d), geocentricEcliptic(Body::Sun, d));
}

double moonIlluminatedFraction(int64_t unixSeconds) {
  return (1.0 - cosd(elongationDeg(Body::Moon, unixSeconds))) / 2.0;
}

SkyProjector::SkyProjector(const Observer& obs, int64_t unixSeconds) {
  lst_ = static_cast<float>(gmstRad(julianDate(unixSeconds)) + obs.lonDeg * kDeg);
  sinLat_ = static_cast<float>(std::sin(obs.latDeg * kDeg));
  cosLat_ = static_cast<float>(std::cos(obs.latDeg * kDeg));
}

bool SkyProjector::project(float ra, float dec, float* az, float* alt) const {
  const float ha = lst_ - ra;
  const float cosDec = cosf(dec), sinDec = sinf(dec);
  const float x = cosf(ha) * cosDec, y = sinf(ha) * cosDec;
  const float zh = x * cosLat_ + sinDec * sinLat_;
  if (zh <= 0) return false;
  const float xh = x * sinLat_ - sinDec * cosLat_;
  *az = atan2f(y, xh) + 3.14159265f;
  *alt = asinf(zh);
  return true;
}

}  // namespace cupola
