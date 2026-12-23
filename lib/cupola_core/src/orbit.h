// Éléments orbitaux (format OMM de Celestrak) et propagation SGP4/SDP4.
#pragma once
#include <cstdint>
#include <memory>

#include "astro.h"

namespace cupola {

struct OrbitalElements {
  char name[32] = "";
  uint32_t noradId = 0;
  double epochUnix = 0;
  double meanMotionRevPerDay = 0;
  double eccentricity = 0;
  double inclinationDeg = 0;
  double raanDeg = 0;
  double argPerigeeDeg = 0;
  double meanAnomalyDeg = 0;
  double bstar = 0;
};

// Lit le premier objet d'une réponse Celestrak `FORMAT=json`.
// Ce format accepte les numéros NORAD à 6 chiffres, contrairement au TLE classique.
bool parseOmmJson(const char* json, OrbitalElements* out);

class Satellite {
 public:
  Satellite();
  ~Satellite();
  bool init(const OrbitalElements& elements);
  bool valid() const { return valid_; }
  const OrbitalElements& elements() const { return elements_; }

  // Position en km. TEME = repère inertiel de SGP4 ; ECEF = repère terrestre tournant.
  bool positionTeme(double unixSeconds, Vec3* out) const;
  bool positionEcef(double unixSeconds, Vec3* out) const;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
  OrbitalElements elements_;
  bool valid_ = false;
};

// Longitude du point survolé, en degrés (-180..180). Utile pour suivre la mise à poste de MTG-I2.
double subSatelliteLonDeg(const Vec3& ecef);

}  // namespace cupola
