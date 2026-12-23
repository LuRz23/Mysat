#include <unity.h>

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>

#include "astro.h"
#include "cities.h"
#include "orbit.h"
#include "under.h"

using namespace cupola;

void setUp() {}
void tearDown() {}

static const int64_t kNow = 1796585600;  // 6 décembre 2026, 19 h 33 UTC

// Orbite de type ISS, calée sur l'instant du test.
static OrbitalElements issLike() {
  OrbitalElements e;
  e.noradId = 25544;
  e.epochUnix = static_cast<double>(kNow);
  e.meanMotionRevPerDay = 15.5;
  e.eccentricity = 0.0006703;
  e.inclinationDeg = 51.6416;
  e.raanDeg = 247.4627;
  e.argPerigeeDeg = 130.5360;
  e.meanAnomalyDeg = 325.0288;
  e.bstar = 0.1e-4;
  return e;
}

void test_sub_point_of_known_positions() {
  double lat, lon;
  subPoint(geoSatEcef(9.5), &lat, &lon);
  TEST_ASSERT_DOUBLE_WITHIN(1e-6, 0.0, lat);
  TEST_ASSERT_DOUBLE_WITHIN(1e-6, 9.5, lon);
  // Un point à 420 km au-dessus de Cannes se projette sur Cannes.
  subPoint(observerEcef({43.5528, 7.0174, 420000}), &lat, &lon);
  TEST_ASSERT_DOUBLE_WITHIN(0.03, 43.5528, lat);
  TEST_ASSERT_DOUBLE_WITHIN(1e-6, 7.0174, lon);
}

void test_plan_is_centred_ahead_of_the_station() {
  Satellite iss;
  TEST_ASSERT_TRUE(iss.init(issLike()));
  UnderView view;
  TEST_ASSERT_TRUE(planUnderView(iss, kNow, &view));
  TEST_ASSERT_TRUE(std::fabs(view.centerLatDeg) < 52.0);

  // La station est dans la vue pendant toute la durée d'affichage, et au centre à mi-parcours.
  for (int ahead : {0, kUnderLeadS, kUnderRefreshS}) {
    Vec3 p;
    TEST_ASSERT_TRUE(iss.positionEcef(static_cast<double>(kNow + ahead), &p));
    double lat, lon;
    subPoint(p, &lat, &lon);
    int x, y;
    underPixel(view, 480, lat, lon, &x, &y);
    const int reach = ahead == kUnderLeadS ? 2 : 110;
    TEST_ASSERT_INT_WITHIN(reach, 240, x);
    TEST_ASSERT_INT_WITHIN(reach, 240, y);
  }
}

void test_plan_picks_day_or_night_from_the_sun() {
  Satellite iss;
  TEST_ASSERT_TRUE(iss.init(issLike()));
  int days = 0, nights = 0;
  for (int minute = 0; minute < 93; minute += 3) {
    UnderView view;
    TEST_ASSERT_TRUE(planUnderView(iss, kNow + minute * 60, &view));
    const int64_t at = kNow + minute * 60 + kUnderLeadS;
    const Vec3 sun = sunEcef(at);
    const double sunLon = std::atan2(sun.y, sun.x) / kDeg;
    double away = std::fabs(view.centerLonDeg - sunLon);
    if (away > 180) away = 360 - away;
    // Loin du terminateur, le choix ne fait aucun doute.
    if (away < 60) TEST_ASSERT_FALSE(view.night);
    if (away > 120) TEST_ASSERT_TRUE(view.night);
    (view.night ? nights : days)++;
    TEST_ASSERT_TRUE(view.night ? view.dayUnix == 0 : view.dayUnix % 86400 == 0);
  }
  TEST_ASSERT_TRUE(days > 5 && nights > 5);  // une orbite passe par les deux
}

void test_day_image_is_old_enough_to_be_complete() {
  UnderView view;
  view.dayUnix = ((kNow - 30 * 3600) / 86400) * 86400;
  const std::string url = underUrl(view, 480);
  TEST_ASSERT_NOT_NULL(strstr(url.c_str(), "gibs.earthdata.nasa.gov"));
  TEST_ASSERT_NOT_NULL(strstr(url.c_str(), "VIIRS_NOAA20_CorrectedReflectance_TrueColor"));
  TEST_ASSERT_NOT_NULL(strstr(url.c_str(), "&time=2026-12-05"));
  TEST_ASSERT_NOT_NULL(strstr(url.c_str(), "width=480&height=480&format=image/jpeg"));
  TEST_ASSERT_NOT_NULL(strstr(url.c_str(), "bbox=-12.0000,-12.0000,12.0000,12.0000"));
}

void test_night_image_has_no_date() {
  UnderView view;
  view.night = true;
  const std::string url = underUrl(view, 480);
  TEST_ASSERT_NOT_NULL(strstr(url.c_str(), "VIIRS_CityLights_2012"));
  TEST_ASSERT_NULL(strstr(url.c_str(), "&time="));
}

void test_view_never_crosses_the_date_line() {
  Satellite iss;
  TEST_ASSERT_TRUE(iss.init(issLike()));
  double nearest = 360;
  for (int second = 0; second < 2 * 93 * 60; second += 20) {
    UnderView view;
    TEST_ASSERT_TRUE(planUnderView(iss, kNow + second, &view));
    const BBox box = squareBBox(view.centerLatDeg, view.centerLonDeg, kUnderHeightDeg);
    TEST_ASSERT_TRUE(box.lonMin >= -180.0001 && box.lonMax <= 180.0001);
    nearest = std::fmin(nearest, 180.0 - std::fabs(view.centerLonDeg));
  }
  TEST_ASSERT_TRUE(nearest < 25);  // le test a bien approché la ligne
}

void test_pixel_wraps_longitude_towards_the_centre() {
  UnderView view;
  view.centerLatDeg = 0;
  view.centerLonDeg = 168;
  int x, y;
  underPixel(view, 480, 0, 168, &x, &y);
  TEST_ASSERT_EQUAL(240, x);
  TEST_ASSERT_EQUAL(240, y);
  underPixel(view, 480, 6, -178, &x, &y);  // 14° à l'est du centre, de l'autre côté de la ligne
  TEST_ASSERT_EQUAL(240 + 14 * 20, x);
  TEST_ASSERT_EQUAL(240 - 6 * 20, y);
}

void test_next_sun_event_is_where_the_light_changes() {
  Satellite iss;
  TEST_ASSERT_TRUE(iss.init(issLike()));
  int64_t at = kNow;
  bool expectSunrise = false;
  for (int i = 0; i < 3; i++) {
    int seconds = 0;
    bool sunrise = false;
    TEST_ASSERT_TRUE(nextGroundSunEvent(iss, at, &seconds, &sunrise));
    TEST_ASSERT_TRUE(seconds > 0 && seconds < 70 * 60);
    if (i) TEST_ASSERT_TRUE(sunrise == expectSunrise);  // levers et couchers alternent
    bool lit[2];
    for (int k = 0; k < 2; k++) {
      const int64_t when = at + seconds + (k ? 30 : -30);
      Vec3 p;
      iss.positionEcef(static_cast<double>(when), &p);
      double lat, lon;
      subPoint(p, &lat, &lon);
      lit[k] = lookAngles({lat, lon, 0}, sunEcef(when)).elevationDeg >= 0;
    }
    const bool litBefore = lit[0], litAfter = lit[1];
    TEST_ASSERT_TRUE(litBefore != sunrise);
    TEST_ASSERT_TRUE(litAfter == sunrise);
    expectSunrise = !sunrise;
    at += seconds + 60;
  }
}

static const City* cityNamed(const char* name) {
  for (int i = 0; i < kCityCount; i++)
    if (!strcmp(kCities[i].name, name)) return &kCities[i];
  return nullptr;
}

void test_city_table_is_sane() {
  TEST_ASSERT_TRUE(kCityCount > 300);
  const City* paris = cityNamed("Paris");
  TEST_ASSERT_NOT_NULL(paris);
  TEST_ASSERT_INT_WITHIN(10, 4886, paris->lat100);
  TEST_ASSERT_INT_WITHIN(10, 235, paris->lon100);
  TEST_ASSERT_NOT_NULL(cityNamed("Londres"));  // noms français
  TEST_ASSERT_NOT_NULL(cityNamed("Le Caire"));
  for (int i = 0; i < kCityCount; i++) {
    if (i) TEST_ASSERT_TRUE(kCities[i].populationK <= kCities[i - 1].populationK);
    TEST_ASSERT_TRUE(std::abs(kCities[i].lat100) <= 6200);
    // Les polices de l'objet s'arrêtent à U+00FF : en UTF-8, aucun octet de tête au-delà de 0xC3.
    for (const unsigned char* c = reinterpret_cast<const unsigned char*>(kCities[i].name); *c; c++)
      TEST_ASSERT_TRUE(*c < 0xC4);
  }
}

void test_cities_in_view_are_the_big_ones_and_do_not_overlap() {
  UnderView view;
  view.centerLatDeg = 47.0;
  view.centerLonDeg = 3.0;
  CityInView found[5];
  const int count = citiesInView(view, 480, 5, found);
  TEST_ASSERT_EQUAL(5, count);
  TEST_ASSERT_EQUAL_STRING("Paris", found[0].city->name);  // la plus peuplée de la zone
  for (int i = 0; i < count; i++) {
    const int dx = found[i].x - 240, dy = found[i].y - 240;
    TEST_ASSERT_TRUE(dx * dx + dy * dy <= 204 * 204);
    TEST_ASSERT_TRUE(found[i].y >= 115 && found[i].y <= 355);
    if (i) TEST_ASSERT_TRUE(found[i].city->populationK <= found[i - 1].city->populationK);
    for (int k = 0; k < i; k++)
      TEST_ASSERT_TRUE(std::abs(found[i].x - found[k].x) >= 144 || std::abs(found[i].y - found[k].y) >= 28);
  }
  // Paris est là où la projection de la vue le place.
  int x, y;
  underPixel(view, 480, 48.87, 2.33, &x, &y);
  TEST_ASSERT_INT_WITHIN(1, x, found[0].x);
  TEST_ASSERT_INT_WITHIN(1, y, found[0].y);

  view.centerLatDeg = -40.0;  // en plein Pacifique sud : rien à montrer
  view.centerLonDeg = -130.0;
  TEST_ASSERT_EQUAL(0, citiesInView(view, 480, 5, found));
}

static double groundDistanceKm(const Satellite& iss, int64_t at, const City& city) {
  Vec3 p;
  iss.positionEcef(static_cast<double>(at), &p);
  double lat, lon;
  subPoint(p, &lat, &lon);
  double dLon = city.lon100 / 100.0 - lon;
  if (dLon > 180) dLon -= 360;
  if (dLon < -180) dLon += 360;
  const double dx = dLon * std::cos(lat * kDeg), dy = city.lat100 / 100.0 - lat;
  return std::sqrt(dx * dx + dy * dy) * 111.19;
}

void test_next_city_is_announced_when_it_comes_into_range() {
  Satellite iss;
  TEST_ASSERT_TRUE(iss.init(issLike()));
  int announced = 0, overhead = 0, none = 0;
  for (int minute = 0; minute < 6 * 93; minute += 2) {  // six orbites
    const int64_t at = kNow + minute * 60;
    CityAhead next;
    if (!nextCityOnTrack(iss, at, &next)) {
      none++;
      continue;
    }
    TEST_ASSERT_NOT_NULL(next.city);
    TEST_ASSERT_TRUE(next.seconds >= 0 && next.seconds <= 600);
    TEST_ASSERT_TRUE(groundDistanceKm(iss, at + next.seconds, *next.city) <= kCityRangeKm + 1);
    if (next.seconds > 0) {
      // Un instant plus tôt, aucune ville n'était encore à portée.
      CityAhead earlier;
      TEST_ASSERT_TRUE(nextCityOnTrack(iss, at + next.seconds - 15, &earlier));
      TEST_ASSERT_TRUE(earlier.seconds > 0);
      announced++;
    } else {
      overhead++;
    }
  }
  TEST_ASSERT_TRUE(announced > 10 && overhead > 3 && none > 10);  // les trois cas se présentent
}

void test_unknown_orbit_gives_no_view() {
  Satellite none;
  UnderView view;
  int seconds;
  bool sunrise;
  TEST_ASSERT_FALSE(planUnderView(none, kNow, &view));
  TEST_ASSERT_FALSE(nextGroundSunEvent(none, kNow, &seconds, &sunrise));
  CityAhead next;
  TEST_ASSERT_FALSE(nextCityOnTrack(none, kNow, &next));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_sub_point_of_known_positions);
  RUN_TEST(test_plan_is_centred_ahead_of_the_station);
  RUN_TEST(test_plan_picks_day_or_night_from_the_sun);
  RUN_TEST(test_day_image_is_old_enough_to_be_complete);
  RUN_TEST(test_night_image_has_no_date);
  RUN_TEST(test_view_never_crosses_the_date_line);
  RUN_TEST(test_pixel_wraps_longitude_towards_the_centre);
  RUN_TEST(test_next_sun_event_is_where_the_light_changes);
  RUN_TEST(test_city_table_is_sane);
  RUN_TEST(test_cities_in_view_are_the_big_ones_and_do_not_overlap);
  RUN_TEST(test_next_city_is_announced_when_it_comes_into_range);
  RUN_TEST(test_unknown_orbit_gives_no_view);
  return UNITY_END();
}
