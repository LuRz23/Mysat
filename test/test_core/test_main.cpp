#include <unity.h>

#include <cmath>
#include <cstring>
#include <string>

#include "astro.h"
#include "config.h"
#include "mode_manager.h"
#include "ring.h"
#include "wms.h"

using namespace cupola;

void setUp() {}
void tearDown() {}

static const Observer kHome{43.5528, 7.0174, 25};

// 2026-09-23 23:20 UTC : équinoxe d'automne, minuit solaire à 9,5° E.
static const int64_t kEquinoxMidnight = 1790205600;
// 2026-12-21 23:20 UTC : solstice, même heure.
static const int64_t kSolsticeMidnight = 1797895200;

void test_mtg_i2_look_angles_from_home() {
  const LookAngles la = lookAngles(kHome, geoSatEcef(9.5));
  TEST_ASSERT_DOUBLE_WITHIN(1.0, 176.0, la.azimuthDeg);
  TEST_ASSERT_DOUBLE_WITHIN(1.0, 40.0, la.elevationDeg);
  TEST_ASSERT_DOUBLE_WITHIN(150.0, 37800.0, la.rangeKm);
  TEST_ASSERT_DOUBLE_WITHIN(2.0, 126.0, signalDelayMs(la.rangeKm));
}

void test_look_angles_cardinal_directions() {
  const Observer equator{0, 0, 0};
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 90.0, lookAngles(equator, geoSatEcef(0)).elevationDeg);
  TEST_ASSERT_DOUBLE_WITHIN(0.5, 90.0, lookAngles(equator, geoSatEcef(40)).azimuthDeg);
  TEST_ASSERT_DOUBLE_WITHIN(0.5, 270.0, lookAngles(equator, geoSatEcef(-40)).azimuthDeg);
}

void test_julian_date_and_gmst() {
  TEST_ASSERT_DOUBLE_WITHIN(1e-6, 2451545.0, julianDate(946728000));  // J2000.0
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 280.46, gmstRad(2451545.0) / kDeg);
}

void test_sun_is_overhead_near_greenwich_at_noon_utc() {
  // 2026-03-20 12:00 UTC, équinoxe de printemps : Soleil sur l'équateur, près de 0° de longitude.
  const Vec3 s = sunEcef(1774008000);
  const Observer nullIsland{0, 0, 0};
  const LookAngles la = lookAngles(nullIsland, s);
  TEST_ASSERT_TRUE(la.elevationDeg > 87.0);
  TEST_ASSERT_DOUBLE_WITHIN(0.02 * kAuKm, kAuKm, la.rangeKm);
}

void test_sun_elevation_at_home_noon_in_winter() {
  // 2026-12-21 11:30 UTC, proche du midi solaire : hauteur = 90 - 43,6 - 23,4 = 23°.
  const LookAngles la = lookAngles(kHome, sunEcef(1797852600));
  TEST_ASSERT_DOUBLE_WITHIN(1.0, 23.0, la.elevationDeg);
  TEST_ASSERT_DOUBLE_WITHIN(5.0, 180.0, la.azimuthDeg);
}

void test_eclipse_at_equinox_midnight_only() {
  const Vec3 sat = geoSatEcef(9.5);
  TEST_ASSERT_EQUAL_DOUBLE(0.0, sunlitFraction(sat, sunEcef(kEquinoxMidnight)));
  TEST_ASSERT_EQUAL_DOUBLE(1.0, sunlitFraction(sat, sunEcef(kSolsticeMidnight)));
  // Même jour d'équinoxe à midi : plein soleil.
  TEST_ASSERT_EQUAL_DOUBLE(1.0, sunlitFraction(sat, sunEcef(kEquinoxMidnight - 12 * 3600)));
}

void test_eclipse_lasts_about_70_minutes_with_soft_edges() {
  const Vec3 sat = geoSatEcef(9.5);
  int dark = 0, partial = 0;
  for (int64_t t = kEquinoxMidnight - 2 * 3600; t < kEquinoxMidnight + 2 * 3600; t += 60) {
    const double f = sunlitFraction(sat, sunEcef(t));
    if (f == 0.0) dark++;
    else if (f < 1.0) partial++;
  }
  TEST_ASSERT_INT_WITHIN(6, 68, dark);
  TEST_ASSERT_TRUE(partial >= 2 && partial <= 8);
}

void test_bbox_keeps_visual_ratio() {
  const BBox b = squareBBox(43.5528, 7.0174, 20);
  TEST_ASSERT_DOUBLE_WITHIN(1e-9, 33.5528, b.latMin);
  TEST_ASSERT_DOUBLE_WITHIN(1e-9, 53.5528, b.latMax);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 27.6, b.lonMax - b.lonMin);
  int x, y;
  TEST_ASSERT_TRUE(latLonToPixel(b, 480, 43.5528, 7.0174, &x, &y));
  TEST_ASSERT_EQUAL(240, x);
  TEST_ASSERT_EQUAL(240, y);
  TEST_ASSERT_FALSE(latLonToPixel(b, 480, 60, 6.9, &x, &y));
}

void test_wms_urls() {
  const std::string t = wmsTime(1795538821, 0);  // 2026-11-24 16:47:01 UTC
  TEST_ASSERT_EQUAL_STRING("2026-11-24T16:40:00Z", t.c_str());
  TEST_ASSERT_EQUAL_STRING("2026-11-24T16:20:00Z", wmsTime(1795538821, 2).c_str());

  const std::string u = wmsUrlBBox("mtg_fd:rgb_geocolour", {33.6, -6.9, 53.6, 20.7}, 480, t);
  TEST_ASSERT_EQUAL_STRING(
      "https://view.eumetsat.int/geoserver/wms?service=WMS&version=1.3.0&request=GetMap"
      "&layers=mtg_fd:rgb_geocolour&styles=&width=480&height=480&format=image/jpeg"
      "&time=2026-11-24T16:40:00Z&crs=EPSG:4326&bbox=33.6000,-6.9000,53.6000,20.7000",
      u.c_str());

  const std::string d = wmsUrlDisk("mtg_fd:rgb_geocolour", 0, 480);
  TEST_ASSERT_NOT_NULL(strstr(d.c_str(), "&crs=AUTO:42003,1,0.00,0&bbox=-6378137,-6378137,6378137,6378137"));
  TEST_ASSERT_NULL(strstr(d.c_str(), "&time="));
  TEST_ASSERT_NOT_NULL(strstr(d.c_str(), "&format=image/png"));
}

void test_pan_center() {
  double lat = 43.6, lon = 6.9;
  // Vue « France » : 11° de haut sur 480 pixels. Tirer l'image de 240 px vers la droite et vers le bas
  // montre ce qui était à gauche et en haut : le centre part vers l'ouest et vers le nord.
  panCenter(&lat, &lon, 11.0, 480, 240, 240);
  TEST_ASSERT_DOUBLE_WITHIN(1e-6, 43.6 + 5.5, lat);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 6.9 - 5.5 / std::cos(43.6 * kDeg), lon);

  // En attendant la nouvelle image, l'ancienne est décalée d'autant que le doigt.
  int dx, dy;
  centerOffsetPx(43.6, 6.9, lat, lon, 11.0, 480, &dx, &dy);
  TEST_ASSERT_INT_WITHIN(1, 240, dx);
  TEST_ASSERT_INT_WITHIN(1, 240, dy);
  centerOffsetPx(43.6, 6.9, 43.6, 6.9, 11.0, 480, &dx, &dy);
  TEST_ASSERT_EQUAL(0, dx);
  TEST_ASSERT_EQUAL(0, dy);

  // On ne sort pas de la zone utile.
  for (int i = 0; i < 50; i++) panCenter(&lat, &lon, 28.0, 480, -400, 400);
  TEST_ASSERT_EQUAL_DOUBLE(65.0, lat);
  TEST_ASSERT_EQUAL_DOUBLE(45.0, lon);
}

void test_ring_mapping() {
  RingGeometry g;
  TEST_ASSERT_EQUAL(0, ringLed(g, 0));
  TEST_ASSERT_EQUAL(6, ringLed(g, 90));
  TEST_ASSERT_EQUAL(12, ringLed(g, 176));
  TEST_ASSERT_EQUAL(0, ringLed(g, 359));

  g.northOffsetDeg = 90;  // LED 0 pointe vers l'est
  TEST_ASSERT_EQUAL(0, ringLed(g, 90));
  TEST_ASSERT_EQUAL(18, ringLed(g, 0));

  g.clockwise = false;
  TEST_ASSERT_EQUAL(6, ringLed(g, 0));

  RingGeometry h;
  TEST_ASSERT_DOUBLE_WITHIN(1e-9, 0.5, ringWeight(h, 11.5, 11));
  TEST_ASSERT_DOUBLE_WITHIN(1e-9, 0.5, ringWeight(h, 11.5, 12));
  TEST_ASSERT_DOUBLE_WITHIN(1e-9, 0.5, ringWeight(h, 23.5, 0));  // passage par zéro
  TEST_ASSERT_EQUAL_DOUBLE(0.0, ringWeight(h, 11.5, 14));
}

struct FakeMode : Mode {
  const char* label;
  int enters = 0, exits = 0, clicks = 0, updates = 0;
  bool eatsEncoder = false;
  explicit FakeMode(const char* l) : label(l) {}
  const char* name() const override { return label; }
  void enter() override { enters++; }
  void exit() override { exits++; }
  void update(uint32_t) override { updates++; }
  void onClick() override { clicks++; }
  bool onEncoder(int) override { return eatsEncoder; }
  bool onBack() override { return eatsEncoder; }
};

void test_mode_manager_navigation_and_inactivity() {
  FakeMode a("a"), b("b"), c("c");
  ModeManager m;
  m.add(&a);
  m.add(&b);
  m.add(&c);
  m.setInactivityMs(1000);
  m.begin(0);
  TEST_ASSERT_EQUAL_PTR(&a, m.current());
  TEST_ASSERT_EQUAL(1, a.enters);

  m.rotate(-1, 10);  // rebouclage vers le dernier
  TEST_ASSERT_EQUAL_PTR(&c, m.current());
  TEST_ASSERT_EQUAL(1, a.exits);
  m.rotate(2, 20);
  TEST_ASSERT_EQUAL_PTR(&b, m.current());

  m.click(30);
  TEST_ASSERT_EQUAL(1, b.clicks);

  m.tick(900);
  TEST_ASSERT_EQUAL_PTR(&b, m.current());
  m.tick(1030);  // 1000 ms après la dernière action
  TEST_ASSERT_EQUAL_PTR(&a, m.current());

  TEST_ASSERT_FALSE(m.back(1050));  // appui long hors prise en main : le menu, pas le mode
  a.eatsEncoder = true;  // le mode garde la couronne pour lui
  m.rotate(1, 1100);
  TEST_ASSERT_EQUAL_PTR(&a, m.current());
  TEST_ASSERT_TRUE(m.back(1200));  // et l'appui long l'y fait renoncer
}

void test_mode_manager_takeover() {
  FakeMode a("a"), b("b"), iss("iss");
  ModeManager m;
  m.add(&a);
  m.add(&b);
  m.begin(0);
  m.rotate(1, 0);

  m.takeOver(&iss, 100);
  TEST_ASSERT_TRUE(m.overridden());
  TEST_ASSERT_EQUAL_PTR(&iss, m.current());
  TEST_ASSERT_EQUAL(1, b.exits);
  m.rotate(1, 200);  // la couronne ne change pas de mode pendant la prise de main
  TEST_ASSERT_EQUAL_PTR(&iss, m.current());

  m.release(300);
  TEST_ASSERT_EQUAL_PTR(&b, m.current());
  TEST_ASSERT_EQUAL(2, b.enters);
  TEST_ASSERT_EQUAL(1, iss.exits);
}

void test_config_defaults() {
  Config c;
  // 27/08/2026 20:11:00 UTC (22h11 à Paris)
  TEST_ASSERT_EQUAL_STRING("2026-08-27T20:10:00Z", wmsTime(c.mtgI2LaunchUnix).c_str());
  TEST_ASSERT_EQUAL(60, c.mtgI2LaunchUnix % 600);
  TEST_ASSERT_EQUAL(24, c.ring.ledCount);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_mtg_i2_look_angles_from_home);
  RUN_TEST(test_look_angles_cardinal_directions);
  RUN_TEST(test_julian_date_and_gmst);
  RUN_TEST(test_sun_is_overhead_near_greenwich_at_noon_utc);
  RUN_TEST(test_sun_elevation_at_home_noon_in_winter);
  RUN_TEST(test_eclipse_at_equinox_midnight_only);
  RUN_TEST(test_eclipse_lasts_about_70_minutes_with_soft_edges);
  RUN_TEST(test_bbox_keeps_visual_ratio);
  RUN_TEST(test_wms_urls);
  RUN_TEST(test_pan_center);
  RUN_TEST(test_ring_mapping);
  RUN_TEST(test_mode_manager_navigation_and_inactivity);
  RUN_TEST(test_mode_manager_takeover);
  RUN_TEST(test_config_defaults);
  return UNITY_END();
}
