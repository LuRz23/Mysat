#include "passes.h"

#include <cmath>

namespace cupola {

namespace {

const int64_t kCoarseStep = 30;

struct Tracker {
  const Satellite& sat;
  const Observer& obs;
  bool look(int64_t t, LookAngles* out) const {
    Vec3 p;
    if (!sat.positionEcef(static_cast<double>(t), &p)) return false;
    *out = lookAngles(obs, p);
    return true;
  }
  double elevation(int64_t t) const {
    LookAngles la;
    return look(t, &la) ? la.elevationDeg : -90.0;
  }
  // Instant (à la seconde) où l'élévation franchit `level` entre lo et hi.
  int64_t crossing(int64_t lo, int64_t hi, double level) const {
    const bool risingUp = elevation(hi) >= level;
    while (hi - lo > 1) {
      const int64_t mid = lo + (hi - lo) / 2;
      if ((elevation(mid) >= level) == risingUp) hi = mid;
      else lo = mid;
    }
    return hi;
  }
};

void fillVisibility(const Tracker& tr, const PassOptions& opt, Pass* pass) {
  pass->visible = false;
  for (int64_t t = pass->riseUnix; t <= pass->setUnix; t += 5) {
    LookAngles la;
    Vec3 p;
    if (!tr.look(t, &la) || la.elevationDeg < 10.0) continue;
    if (!tr.sat.positionEcef(static_cast<double>(t), &p)) continue;
    const Vec3 sun = sunEcef(t);
    const bool dark = lookAngles(tr.obs, sun).elevationDeg <= opt.maxSunElevationDeg;
    if (!dark || sunlitFraction(p, sun) < 0.5) continue;
    if (!pass->visible) pass->visibleFromUnix = t;
    pass->visible = true;
    pass->visibleToUnix = t;
  }
}

}  // namespace

bool findNextPass(const Satellite& sat, const Observer& obs, int64_t fromUnix, const PassOptions& opt, Pass* out) {
  if (!sat.valid()) return false;
  const Tracker tr{sat, obs};
  const int64_t end = fromUnix + opt.searchSeconds;

  int64_t t = fromUnix;
  // Si on démarre au milieu d'un passage, on recule jusqu'à son lever.
  while (tr.elevation(t) >= opt.horizonDeg && t > fromUnix - 1800) t -= kCoarseStep;

  while (t < end) {
    // Lever.
    bool rose = false;
    for (; t < end; t += kCoarseStep) {
      if (tr.elevation(t + kCoarseStep) >= opt.horizonDeg) {
        rose = true;
        break;
      }
    }
    if (!rose) return false;
    Pass pass;
    pass.riseUnix = tr.crossing(t, t + kCoarseStep, opt.horizonDeg);

    // Coucher, en repérant la culmination au passage.
    int64_t u = pass.riseUnix;
    int64_t best = u;
    double bestEl = -90;
    for (; tr.elevation(u + kCoarseStep) >= opt.horizonDeg; u += kCoarseStep) {
      if (u - pass.riseUnix > 3600) break;  // garde-fou (satellite géostationnaire, par exemple)
    }
    pass.setUnix = tr.crossing(u, u + kCoarseStep, opt.horizonDeg) - 1;
    for (int64_t s = pass.riseUnix; s <= pass.setUnix; s++) {
      const double el = tr.elevation(s);
      if (el > bestEl) {
        bestEl = el;
        best = s;
      }
    }
    pass.peakUnix = best;
    pass.peakElDeg = bestEl;
    t = pass.setUnix + kCoarseStep;

    if (bestEl < opt.minElevationDeg || pass.setUnix <= fromUnix) continue;
    LookAngles la;
    if (tr.look(pass.riseUnix, &la)) pass.riseAzDeg = la.azimuthDeg;
    if (tr.look(pass.peakUnix, &la)) pass.peakAzDeg = la.azimuthDeg;
    if (tr.look(pass.setUnix, &la)) pass.setAzDeg = la.azimuthDeg;
    fillVisibility(tr, opt, &pass);
    if (opt.visibleOnly && !pass.visible) continue;
    *out = pass;
    return true;
  }
  return false;
}

const char* cardinalFr(double az) {
  static const char* names[8] = {"nord", "nord-est", "est", "sud-est", "sud", "sud-ouest", "ouest", "nord-ouest"};
  int i = static_cast<int>(std::floor(std::fmod(az + 22.5 + 360.0, 360.0) / 45.0));
  return names[i % 8];
}

}  // namespace cupola
