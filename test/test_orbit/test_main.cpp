#include <unity.h>

#include <cmath>
#include <cstring>

#include "astro.h"
#include "orbit.h"
#include "passes.h"

using namespace cupola;

void setUp() {}
void tearDown() {}

static const Observer kHome{43.5528, 7.0174, 25};

// Cas de vérification officiel de SGP4 (Vallado, « Revisiting Spacetrack Report #3 », satellite 00005).
static OrbitalElements vallado5() {
  OrbitalElements e;
  e.noradId = 5;
  e.epochUnix = 946684800.0 + (179.78495062 - 1.0) * 86400.0;  // jour 179,78495062 de l'an 2000
  e.meanMotionRevPerDay = 10.82419157;
  e.eccentricity = 0.1859667;
  e.inclinationDeg = 34.2682;
  e.raanDeg = 348.7242;
  e.argPerigeeDeg = 331.7664;
  e.meanAnomalyDeg = 19.3264;
  e.bstar = 0.28098e-4;
  return e;
}

// ISS, jeu d'éléments public de septembre 2008 (exemple de la page Wikipédia sur les TLE).
static OrbitalElements iss2008() {
  OrbitalElements e;
  strcpy(e.name, "ISS (ZARYA)");
  e.noradId = 25544;
  e.epochUnix = 1199145600.0 + (264.51782528 - 1.0) * 86400.0;
  e.meanMotionRevPerDay = 15.72125391;
  e.eccentricity = 0.0006703;
  e.inclinationDeg = 51.6416;
  e.raanDeg = 247.4627;
  e.argPerigeeDeg = 130.5360;
  e.meanAnomalyDeg = 325.0288;
  e.bstar = -0.11606e-4;
  return e;
}

void test_sgp4_matches_reference_vectors() {
  Satellite sat;
  TEST_ASSERT_TRUE(sat.init(vallado5()));
  Vec3 r;
  TEST_ASSERT_TRUE(sat.positionTeme(vallado5().epochUnix, &r));
  TEST_ASSERT_DOUBLE_WITHIN(1e-3, 7022.46529266, r.x);
  TEST_ASSERT_DOUBLE_WITHIN(1e-3, -1400.08296755, r.y);
  TEST_ASSERT_DOUBLE_WITHIN(1e-3, 0.03995155, r.z);
  TEST_ASSERT_TRUE(sat.positionTeme(vallado5().epochUnix + 360 * 60, &r));
  TEST_ASSERT_DOUBLE_WITHIN(1e-3, -7154.03120202, r.x);
  TEST_ASSERT_DOUBLE_WITHIN(1e-3, -3783.17682504, r.y);
  TEST_ASSERT_DOUBLE_WITHIN(1e-3, -3536.19412294, r.z);
}

void test_parse_omm_json() {
  const char* json =
      "[{\"OBJECT_NAME\":\"ISS (ZARYA)\",\"OBJECT_ID\":\"1998-067A\",\"EPOCH\":\"2008-09-20T12:25:40.104192\","
      "\"MEAN_MOTION\":15.72125391,\"ECCENTRICITY\":0.0006703,\"INCLINATION\":51.6416,"
      "\"RA_OF_ASC_NODE\":247.4627,\"ARG_OF_PERICENTER\":130.536,\"MEAN_ANOMALY\":325.0288,"
      "\"EPHEMERIS_TYPE\":0,\"CLASSIFICATION_TYPE\":\"U\",\"NORAD_CAT_ID\":25544,\"ELEMENT_SET_NO\":292,"
      "\"REV_AT_EPOCH\":56353,\"BSTAR\":-1.1606e-5,\"MEAN_MOTION_DOT\":-2.182e-5,\"MEAN_MOTION_DDOT\":0}]";
  OrbitalElements e;
  TEST_ASSERT_TRUE(parseOmmJson(json, &e));
  TEST_ASSERT_EQUAL_STRING("ISS (ZARYA)", e.name);
  TEST_ASSERT_EQUAL_UINT32(25544, e.noradId);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, iss2008().epochUnix, e.epochUnix);
  TEST_ASSERT_DOUBLE_WITHIN(1e-9, 15.72125391, e.meanMotionRevPerDay);
  TEST_ASSERT_DOUBLE_WITHIN(1e-9, 51.6416, e.inclinationDeg);
  TEST_ASSERT_DOUBLE_WITHIN(1e-12, -1.1606e-5, e.bstar);

  // Numéro NORAD à 6 chiffres (MTG-I2).
  const char* six = "[{\"OBJECT_NAME\":\"MTG-I2\",\"EPOCH\":\"2026-11-24T00:00:00\",\"MEAN_MOTION\":1.0027,"
                    "\"ECCENTRICITY\":0.0001,\"INCLINATION\":0.05,\"RA_OF_ASC_NODE\":10,\"ARG_OF_PERICENTER\":20,"
                    "\"MEAN_ANOMALY\":30,\"NORAD_CAT_ID\":100530,\"BSTAR\":0}]";
  TEST_ASSERT_TRUE(parseOmmJson(six, &e));
  TEST_ASSERT_EQUAL_UINT32(100530, e.noradId);
  TEST_ASSERT_DOUBLE_WITHIN(1e-6, 1795478400.0, e.epochUnix);

  TEST_ASSERT_FALSE(parseOmmJson("[]", &e));
  TEST_ASSERT_FALSE(parseOmmJson("No GP data found", &e));
}

void test_iss_altitude_is_plausible() {
  Satellite sat;
  TEST_ASSERT_TRUE(sat.init(iss2008()));
  for (int minute = 0; minute < 95; minute += 5) {
    Vec3 p;
    TEST_ASSERT_TRUE(sat.positionEcef(iss2008().epochUnix + minute * 60, &p));
    const double altitude = std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z) - 6371.0;
    TEST_ASSERT_TRUE(altitude > 330 && altitude < 380);
  }
}

void test_passes_are_consistent() {
  Satellite sat;
  sat.init(iss2008());
  PassOptions opt;
  int64_t t = static_cast<int64_t>(iss2008().epochUnix);
  const int64_t end = t + 5 * 86400;
  int count = 0, visible = 0, hidden = 0;
  Pass pass;
  while (t < end && findNextPass(sat, kHome, t, opt, &pass)) {
    count++;
    TEST_ASSERT_TRUE(pass.riseUnix < pass.peakUnix && pass.peakUnix < pass.setUnix);
    TEST_ASSERT_TRUE(pass.setUnix - pass.riseUnix < 12 * 60);
    TEST_ASSERT_TRUE(pass.peakElDeg >= 10 && pass.peakElDeg <= 90);

    Vec3 p;
    sat.positionEcef(static_cast<double>(pass.riseUnix), &p);
    TEST_ASSERT_DOUBLE_WITHIN(0.1, 0.0, lookAngles(kHome, p).elevationDeg);
    sat.positionEcef(static_cast<double>(pass.peakUnix), &p);
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, pass.peakElDeg, lookAngles(kHome, p).elevationDeg);
    // Juste avant et juste après la culmination, le satellite est plus bas.
    sat.positionEcef(static_cast<double>(pass.peakUnix - 20), &p);
    TEST_ASSERT_TRUE(lookAngles(kHome, p).elevationDeg < pass.peakElDeg);
    sat.positionEcef(static_cast<double>(pass.peakUnix + 20), &p);
    TEST_ASSERT_TRUE(lookAngles(kHome, p).elevationDeg < pass.peakElDeg);

    if (pass.visible) {
      visible++;
      TEST_ASSERT_TRUE(pass.visibleFromUnix >= pass.riseUnix && pass.visibleToUnix <= pass.setUnix);
      TEST_ASSERT_TRUE(lookAngles(kHome, sunEcef(pass.visibleFromUnix)).elevationDeg <= -6.0);
      sat.positionEcef(static_cast<double>(pass.visibleFromUnix), &p);
      TEST_ASSERT_TRUE(sunlitFraction(p, sunEcef(pass.visibleFromUnix)) >= 0.5);
    } else {
      hidden++;
    }
    t = pass.setUnix + 60;
  }
  // À 43,6° N, l'ISS fait typiquement 3 à 6 passages par jour au-dessus de 10°.
  TEST_ASSERT_TRUE(count >= 12 && count <= 32);
  TEST_ASSERT_TRUE(hidden > 0);
  TEST_MESSAGE(visible ? "au moins un passage visible sur 5 jours" : "aucun passage visible sur 5 jours");
}

void test_pass_in_progress_is_returned_and_visible_only_filters() {
  Satellite sat;
  sat.init(iss2008());
  PassOptions opt;
  Pass first, again;
  const int64_t start = static_cast<int64_t>(iss2008().epochUnix);
  TEST_ASSERT_TRUE(findNextPass(sat, kHome, start, opt, &first));
  TEST_ASSERT_TRUE(findNextPass(sat, kHome, first.peakUnix, opt, &again));
  TEST_ASSERT_EQUAL_INT64(first.riseUnix, again.riseUnix);
  TEST_ASSERT_EQUAL_INT64(first.setUnix, again.setUnix);

  opt.visibleOnly = true;
  opt.searchSeconds = 30 * 86400;
  Pass seen;
  TEST_ASSERT_TRUE(findNextPass(sat, kHome, start, opt, &seen));
  TEST_ASSERT_TRUE(seen.visible);
}

void test_geostationary_satellite_stays_put() {
  OrbitalElements e;
  e.noradId = 100530;
  e.epochUnix = 1795478400.0;
  e.meanMotionRevPerDay = 1.00273791;
  e.eccentricity = 0.0001;
  e.inclinationDeg = 0.05;
  e.raanDeg = 10;
  e.argPerigeeDeg = 20;
  e.meanAnomalyDeg = 30;
  Satellite sat;
  TEST_ASSERT_TRUE(sat.init(e));
  Vec3 p;
  TEST_ASSERT_TRUE(sat.positionEcef(e.epochUnix, &p));
  const double lon0 = subSatelliteLonDeg(p);
  for (int hour = 0; hour <= 24; hour += 3) {
    TEST_ASSERT_TRUE(sat.positionEcef(e.epochUnix + hour * 3600, &p));
    TEST_ASSERT_DOUBLE_WITHIN(30.0, kGeoRadiusKm, std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z));
    TEST_ASSERT_DOUBLE_WITHIN(0.2, lon0, subSatelliteLonDeg(p));
  }
  // Un géostationnaire ne « passe » pas : la recherche ne doit pas tourner en rond.
  Pass pass;
  PassOptions opt;
  opt.searchSeconds = 86400;
  findNextPass(sat, kHome, static_cast<int64_t>(e.epochUnix), opt, &pass);
}

void test_cardinal_names() {
  TEST_ASSERT_EQUAL_STRING("nord", cardinalFr(350));
  TEST_ASSERT_EQUAL_STRING("nord", cardinalFr(10));
  TEST_ASSERT_EQUAL_STRING("sud", cardinalFr(176));
  TEST_ASSERT_EQUAL_STRING("sud-ouest", cardinalFr(225));
  TEST_ASSERT_EQUAL_STRING("nord-ouest", cardinalFr(-45));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_sgp4_matches_reference_vectors);
  RUN_TEST(test_parse_omm_json);
  RUN_TEST(test_iss_altitude_is_plausible);
  RUN_TEST(test_passes_are_consistent);
  RUN_TEST(test_pass_in_progress_is_returned_and_visible_only_filters);
  RUN_TEST(test_geostationary_satellite_stays_put);
  RUN_TEST(test_cardinal_names);
  return UNITY_END();
}
