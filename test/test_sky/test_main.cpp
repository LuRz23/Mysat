#include <unity.h>

#include <cmath>

#include "astro.h"
#include "sky.h"
#include "sky_data.h"

using namespace cupola;

void setUp() {}
void tearDown() {}

static const Observer kHome{43.5528, 7.0174, 25};

static int64_t utc(int y, int m, int d, int h = 0, int mi = 0) {
  y -= m <= 2;
  const int era = y / 400;
  const unsigned yoe = static_cast<unsigned>(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return (era * 146097LL + static_cast<long long>(doe) - 719468) * 86400 + h * 3600 + mi * 60;
}

// Exemple chiffré du tutoriel de Schlyter : 19 avril 1990, 0 h UT.
void test_schlyter_worked_example() {
  const int64_t t = utc(1990, 4, 19);
  const Equatorial sun = bodyPosition(Body::Sun, t);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 26.6580, sun.raDeg);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 11.0084, sun.decDeg);
  const Equatorial moon = bodyPosition(Body::Moon, t);
  TEST_ASSERT_DOUBLE_WITHIN(0.02, 309.5011, moon.raDeg);
  TEST_ASSERT_DOUBLE_WITHIN(0.02, -19.1032, moon.decDeg);
  TEST_ASSERT_DOUBLE_WITHIN(0.3, 60.6779, moon.distance);
}

// Le Soleil calculé ici doit tomber au même endroit du ciel que celui d'astro.cpp (formules différentes).
void test_sun_agrees_with_other_implementation() {
  for (int64_t t = utc(2026, 1, 1, 9); t < utc(2027, 1, 1); t += 37 * 86400 + 5000) {
    const Horizontal a = bodyHorizontal(Body::Sun, kHome, t);
    const LookAngles b = lookAngles(kHome, sunEcef(t));
    TEST_ASSERT_DOUBLE_WITHIN(0.1, b.elevationDeg, a.altitudeDeg);
    if (std::fabs(b.elevationDeg) < 80) TEST_ASSERT_DOUBLE_WITHIN(0.15, b.azimuthDeg, a.azimuthDeg);
  }
}

// Éclipses de 2026 : la Lune doit être alignée avec le Soleil (ou à l'opposé) au bon moment.
void test_moon_matches_2026_eclipses() {
  // Éclipse totale de Soleil du 12 août 2026, maximum vers 17 h 46 UT.
  TEST_ASSERT_TRUE(elongationDeg(Body::Moon, utc(2026, 8, 12, 17, 46)) < 1.2);
  TEST_ASSERT_TRUE(moonIlluminatedFraction(utc(2026, 8, 12, 17, 46)) < 0.001);
  // Éclipse totale de Lune du 3 mars 2026, maximum vers 11 h 34 UT.
  TEST_ASSERT_TRUE(elongationDeg(Body::Moon, utc(2026, 3, 3, 11, 34)) > 179.0);
  TEST_ASSERT_TRUE(moonIlluminatedFraction(utc(2026, 3, 3, 11, 34)) > 0.999);
  // Une semaine après la nouvelle lune : premier quartier, à peu près à moitié éclairée.
  TEST_ASSERT_DOUBLE_WITHIN(0.12, 0.5, moonIlluminatedFraction(utc(2026, 8, 20, 3, 0)));
}

void test_planets_match_known_2026_events() {
  // Oppositions : la planète est à l'opposé du Soleil.
  TEST_ASSERT_TRUE(elongationDeg(Body::Jupiter, utc(2026, 1, 10, 9)) > 178.0);
  TEST_ASSERT_TRUE(elongationDeg(Body::Saturn, utc(2026, 10, 4, 12)) > 176.5);
  // Plus grande élongation est de Vénus le 15 août 2026 : environ 46°.
  TEST_ASSERT_DOUBLE_WITHIN(1.0, 45.9, elongationDeg(Body::Venus, utc(2026, 8, 15)));
  // Conjonction de Mars avec le Soleil le 9 janvier 2026.
  TEST_ASSERT_TRUE(elongationDeg(Body::Mars, utc(2026, 1, 9, 12)) < 2.0);
  // Mercure et Vénus ne s'éloignent jamais beaucoup du Soleil.
  for (int64_t t = utc(2026, 1, 1); t < utc(2028, 1, 1); t += 5 * 86400) {
    TEST_ASSERT_TRUE(elongationDeg(Body::Mercury, t) < 28.5);
    TEST_ASSERT_TRUE(elongationDeg(Body::Venus, t) < 47.5);
  }
}

void test_polaris_and_horizontal_conversion() {
  // L'étoile polaire reste à une hauteur égale à la latitude, plein nord, à toute heure.
  for (int hour = 0; hour < 24; hour += 5) {
    const Horizontal h = horizontalFromEquatorial(kHome, utc(2026, 12, 24, hour), 37.95, 89.26);
    TEST_ASSERT_DOUBLE_WITHIN(0.8, 43.55, h.altitudeDeg);
    TEST_ASSERT_TRUE(h.azimuthDeg < 1.5 || h.azimuthDeg > 358.5);
  }
  // Un point de déclinaison 0 qui passe au méridien est plein sud, à 90° - latitude.
  const int64_t t = utc(2026, 12, 24, 22);
  const double lstDeg = gmstRad(julianDate(t)) / kDeg + kHome.lonDeg;
  const Horizontal south = horizontalFromEquatorial(kHome, t, lstDeg, 0.0);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 180.0, south.azimuthDeg);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 90.0 - 43.5528, south.altitudeDeg);
  // Six heures plus tôt en angle horaire, le même point se lève plein est.
  const Horizontal east = horizontalFromEquatorial(kHome, t, lstDeg + 90.0, 0.0);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 90.0, east.azimuthDeg);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 0.0, east.altitudeDeg);
}

void test_fast_projector_matches_precise_conversion() {
  const int64_t t = utc(2026, 12, 24, 21);
  const SkyProjector projector(kHome, t);
  int above = 0;
  for (int i = 0; i < kSkyStarCount; i += 7) {
    const SkyStar& s = kSkyStars[i];
    const float ra = skyRaRad(s.ra), dec = skyDecRad(s.dec);
    const Horizontal precise = horizontalFromEquatorial(kHome, t, ra / kDeg, dec / kDeg);
    float az, alt;
    const bool up = projector.project(ra, dec, &az, &alt);
    if (std::fabs(precise.altitudeDeg) > 0.2) TEST_ASSERT_EQUAL(precise.altitudeDeg > 0, up);
    if (!up || precise.altitudeDeg < 1 || precise.altitudeDeg > 85) continue;
    above++;
    TEST_ASSERT_DOUBLE_WITHIN(0.1, precise.altitudeDeg, alt / kDeg);
    double diff = std::fabs(precise.azimuthDeg - az / kDeg);
    if (diff > 180) diff = 360 - diff;
    TEST_ASSERT_TRUE(diff < 0.3);
  }
  TEST_ASSERT_TRUE(above > 100);
}

void test_catalogue_content() {
  TEST_ASSERT_TRUE(kSkyStarCount > 2500 && kSkyStarCount < 3500);
  // La plus brillante est Sirius : ascension droite 101,29°, déclinaison -16,72°, magnitude -1,4.
  TEST_ASSERT_DOUBLE_WITHIN(0.02, 101.29, skyRaRad(kSkyStars[0].ra) / kDeg);
  TEST_ASSERT_DOUBLE_WITHIN(0.02, -16.72, skyDecRad(kSkyStars[0].dec) / kDeg);
  TEST_ASSERT_DOUBLE_WITHIN(0.1, -1.44, skyMagnitude(kSkyStars[0].mag));
  for (int i = 1; i < kSkyStarCount; i++) TEST_ASSERT_TRUE(kSkyStars[i].mag >= kSkyStars[i - 1].mag);
  // Les tracés se lisent jusqu'au bout sans déborder.
  int word = 0, lines = 0;
  while (word < kSkyLineWords) {
    const int points = kSkyLines[word];
    TEST_ASSERT_TRUE(points >= 2 && points < 64);
    word += 1 + 2 * points;
    lines++;
  }
  TEST_ASSERT_EQUAL(kSkyLineWords, word);
  TEST_ASSERT_EQUAL(kSkyLineCount, lines);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_schlyter_worked_example);
  RUN_TEST(test_sun_agrees_with_other_implementation);
  RUN_TEST(test_moon_matches_2026_eclipses);
  RUN_TEST(test_planets_match_known_2026_events);
  RUN_TEST(test_polaris_and_horizontal_conversion);
  RUN_TEST(test_fast_projector_matches_precise_conversion);
  RUN_TEST(test_catalogue_content);
  return UNITY_END();
}
