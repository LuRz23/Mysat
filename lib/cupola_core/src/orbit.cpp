#include "orbit.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

#include "json_lite.h"
#include "sgp4/sgp4unit.h"
#undef pi

namespace cupola {

namespace {

using json::readNumber;
using json::readString;

// "2026-11-24T10:20:30.123456" (UTC) -> secondes Unix.
bool parseEpoch(const char* text, double* out) {
  int y, mo, d, h, mi;
  double s;
  if (sscanf(text, "%d-%d-%dT%d:%d:%lf", &y, &mo, &d, &h, &mi, &s) != 6) return false;
  // Jours depuis 1970 (algorithme civil, sans dépendre du fuseau de la machine).
  y -= mo <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = static_cast<unsigned>(y - era * 400);
  const unsigned doy = (153 * (mo + (mo > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  const long long days = era * 146097LL + static_cast<long long>(doe) - 719468;
  *out = days * 86400.0 + h * 3600.0 + mi * 60.0 + s;
  return true;
}

}  // namespace

bool parseOmmJson(const char* json, OrbitalElements* out) {
  OrbitalElements e;
  char epoch[40];
  double norad = 0;
  if (!readString(json, "EPOCH", epoch, sizeof epoch) || !parseEpoch(epoch, &e.epochUnix)) return false;
  if (!readNumber(json, "MEAN_MOTION", &e.meanMotionRevPerDay)) return false;
  if (!readNumber(json, "ECCENTRICITY", &e.eccentricity)) return false;
  if (!readNumber(json, "INCLINATION", &e.inclinationDeg)) return false;
  if (!readNumber(json, "RA_OF_ASC_NODE", &e.raanDeg)) return false;
  if (!readNumber(json, "ARG_OF_PERICENTER", &e.argPerigeeDeg)) return false;
  if (!readNumber(json, "MEAN_ANOMALY", &e.meanAnomalyDeg)) return false;
  if (!readNumber(json, "NORAD_CAT_ID", &norad)) return false;
  readNumber(json, "BSTAR", &e.bstar);
  readString(json, "OBJECT_NAME", e.name, sizeof e.name);
  e.noradId = static_cast<uint32_t>(norad);
  if (e.meanMotionRevPerDay <= 0 || e.eccentricity < 0 || e.eccentricity >= 1) return false;
  *out = e;
  return true;
}

struct Satellite::Impl {
  elsetrec rec;
};

Satellite::Satellite() : impl_(new Impl) {}
Satellite::~Satellite() = default;

bool Satellite::init(const OrbitalElements& e) {
  elements_ = e;
  memset(&impl_->rec, 0, sizeof impl_->rec);
  const double jd = e.epochUnix / 86400.0 + 2440587.5;
  const double meanMotionRadPerMin = e.meanMotionRevPerDay * 2 * kPi / 1440.0;
  impl_->rec.jdsatepoch = jd;
  valid_ = sgp4init(wgs72, 'i', static_cast<int>(e.noradId), jd - 2433281.5, e.bstar, e.eccentricity,
                    e.argPerigeeDeg * kDeg, e.inclinationDeg * kDeg, e.meanAnomalyDeg * kDeg, meanMotionRadPerMin,
                    e.raanDeg * kDeg, impl_->rec) &&
           impl_->rec.error == 0;
  return valid_;
}

bool Satellite::positionTeme(double unixSeconds, Vec3* out) const {
  if (!valid_) return false;
  double r[3], v[3];
  const double minutes = (unixSeconds - elements_.epochUnix) / 60.0;
  if (!sgp4(wgs72, impl_->rec, minutes, r, v) || impl_->rec.error != 0) {
    impl_->rec.error = 0;
    return false;
  }
  *out = {r[0], r[1], r[2]};
  return true;
}

bool Satellite::positionEcef(double unixSeconds, Vec3* out) const {
  Vec3 teme;
  if (!positionTeme(unixSeconds, &teme)) return false;
  const double th = gmstRad(unixSeconds / 86400.0 + 2440587.5);
  *out = {teme.x * std::cos(th) + teme.y * std::sin(th), -teme.x * std::sin(th) + teme.y * std::cos(th), teme.z};
  return true;
}

double subSatelliteLonDeg(const Vec3& ecef) { return std::atan2(ecef.y, ecef.x) / kDeg; }

}  // namespace cupola
