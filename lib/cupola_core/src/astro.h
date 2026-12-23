// Astronomie de base, sans dépendance Arduino : testable sur PC.
// Unités : km, radians en interne, degrés dans les structures de sortie.
#pragma once
#include <cstdint>

namespace cupola {

constexpr double kPi = 3.14159265358979323846;
constexpr double kDeg = kPi / 180.0;
constexpr double kEarthRadiusKm = 6378.137;        // WGS84, équatorial
constexpr double kGeoRadiusKm = 42164.17;          // rayon de l'orbite géostationnaire
constexpr double kSunRadiusKm = 695700.0;
constexpr double kAuKm = 149597870.7;
constexpr double kLightSpeedKmS = 299792.458;
constexpr double kGeoSpeedKmS = 3.0747;            // vitesse orbitale en GEO

struct Vec3 {
  double x, y, z;
};

struct Observer {
  double latDeg, lonDeg, altM;
};

struct LookAngles {
  double azimuthDeg;    // 0 = nord, 90 = est
  double elevationDeg;  // au-dessus de l'horizon
  double rangeKm;
};

double julianDate(int64_t unixSeconds);
double gmstRad(double jd);

// Position du Soleil en repère terrestre tournant (ECEF), en km.
Vec3 sunEcef(int64_t unixSeconds);

Vec3 observerEcef(const Observer& obs);

// Satellite géostationnaire idéal à la longitude donnée (latitude 0).
Vec3 geoSatEcef(double lonDeg);

// Azimut, élévation et distance d'un point ECEF vu par l'observateur.
LookAngles lookAngles(const Observer& obs, const Vec3& targetEcef);

// Éclairement d'un satellite par le Soleil : 1 = plein soleil, 0 = ombre totale,
// entre les deux = pénombre (pour l'extinction douce de l'anneau).
double sunlitFraction(const Vec3& satEcef, const Vec3& sunEcefKm);

// Temps de trajet aller du signal, en millisecondes.
inline double signalDelayMs(double rangeKm) { return rangeKm / kLightSpeedKmS * 1000.0; }

}  // namespace cupola
