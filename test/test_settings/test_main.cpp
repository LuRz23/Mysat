#include <unity.h>

#include <cstring>
#include <string>

#include "crew.h"
#include "event_log.h"
#include "json_lite.h"
#include "ota.h"
#include "settings.h"

using namespace cupola;

void setUp() {}
void tearDown() {}

void test_json_lite() {
  const char* text = "{\"name\":\"url\",\"url\":\"https://x.fr/a\",\"n\": -3.5e2, \"on\":true,\"quoted\":\"12.5\"}";
  char buf[32];
  TEST_ASSERT_TRUE(json::readString(text, "url", buf, sizeof buf));  // "url" apparaît d'abord comme valeur
  TEST_ASSERT_EQUAL_STRING("https://x.fr/a", buf);
  double n = 0;
  TEST_ASSERT_TRUE(json::readNumber(text, "n", &n));
  TEST_ASSERT_EQUAL_DOUBLE(-350.0, n);
  TEST_ASSERT_TRUE(json::readNumber(text, "quoted", &n));
  TEST_ASSERT_EQUAL_DOUBLE(12.5, n);
  bool on = false;
  TEST_ASSERT_TRUE(json::readBool(text, "on", &on));
  TEST_ASSERT_TRUE(on);
  TEST_ASSERT_FALSE(json::readNumber(text, "absent", &n));
  char tiny[4];
  TEST_ASSERT_FALSE(json::readString(text, "url", tiny, sizeof tiny));  // trop long : refusé, pas tronqué
}

void test_settings_round_trip() {
  Config a;
  a.home = {48.8566, 2.3522, 35};
  a.ring.northOffsetDeg = 135;
  a.ring.clockwise = false;
  a.ringMaxBrightness = 40;
  a.nightStartHour = 21;
  a.issVisibleOnly = true;
  a.autoLight = false;
  Config b;
  TEST_ASSERT_TRUE(settingsFromJson(settingsToJson(a).c_str(), &b));
  TEST_ASSERT_DOUBLE_WITHIN(1e-4, 48.8566, b.home.latDeg);
  TEST_ASSERT_DOUBLE_WITHIN(1e-4, 2.3522, b.home.lonDeg);
  TEST_ASSERT_EQUAL_DOUBLE(135, b.ring.northOffsetDeg);
  TEST_ASSERT_FALSE(b.ring.clockwise);
  TEST_ASSERT_EQUAL(40, b.ringMaxBrightness);
  TEST_ASSERT_EQUAL(21, b.nightStartHour);
  TEST_ASSERT_TRUE(b.issVisibleOnly);
  TEST_ASSERT_FALSE(b.autoLight);
  TEST_ASSERT_TRUE(Config().autoLight);  // activé d'office : sans capteur, il ne change rien
}

void test_settings_partial_and_invalid() {
  Config c;
  TEST_ASSERT_TRUE(settingsFromJson("{\"screenBrightness\":120}", &c));
  TEST_ASSERT_EQUAL(120, c.screenBrightness);
  TEST_ASSERT_DOUBLE_WITHIN(1e-4, 43.5528, c.home.latDeg);  // le reste ne bouge pas

  // Une valeur hors limites fait tout refuser, y compris les valeurs valides du même envoi.
  TEST_ASSERT_FALSE(settingsFromJson("{\"screenBrightness\":200,\"lat\":123}", &c));
  TEST_ASSERT_EQUAL(120, c.screenBrightness);
  // L'anneau ne peut pas dépasser son plafond de 30 %.
  TEST_ASSERT_FALSE(settingsFromJson("{\"ringBrightness\":255}", &c));
  TEST_ASSERT_EQUAL(76, c.ringMaxBrightness);
}

void test_night_hours() {
  TEST_ASSERT_TRUE(isNightHour(23, 22, 7));
  TEST_ASSERT_TRUE(isNightHour(0, 22, 7));
  TEST_ASSERT_TRUE(isNightHour(6, 22, 7));
  TEST_ASSERT_FALSE(isNightHour(7, 22, 7));
  TEST_ASSERT_FALSE(isNightHour(21, 22, 7));
  TEST_ASSERT_TRUE(isNightHour(2, 1, 5));
  TEST_ASSERT_FALSE(isNightHour(5, 1, 5));
  TEST_ASSERT_FALSE(isNightHour(3, 8, 8));
}

#define SHA "0123456789abcdef0123456789abcdef0123456789abcdef0123456789ABCDEF"
#define SIG "3045022100aabbccddeeff00112233445566778899"

void test_ota_manifest() {
  const char* good = "{\"version\":\"0.2.0\",\"url\":\"https://exemple.fr/fw.bin\",\"sha256\":\"" SHA
                     "\",\"signature\":\"" SIG "\"}";
  OtaManifest m;
  TEST_ASSERT_TRUE(parseOtaManifest(good, &m));
  TEST_ASSERT_EQUAL_STRING("0.2.0", m.version);
  TEST_ASSERT_EQUAL_STRING("https://exemple.fr/fw.bin", m.url);
  // Le texte signé lie la version à l'empreinte, toujours en minuscules.
  TEST_ASSERT_EQUAL_STRING("cupola-ota:0.2.0:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
                           otaSignedMessage(m).c_str());

  // Refusés : HTTP simple, empreinte trop courte, signature absente ou invalide, page d'erreur.
  TEST_ASSERT_FALSE(parseOtaManifest("{\"version\":\"0.2.0\",\"url\":\"http://exemple.fr/fw.bin\",\"sha256\":\"" SHA
                                     "\",\"signature\":\"" SIG "\"}", &m));
  TEST_ASSERT_FALSE(parseOtaManifest("{\"version\":\"0.2.0\",\"url\":\"https://exemple.fr/fw.bin\",\"sha256\":\"abc\","
                                     "\"signature\":\"" SIG "\"}", &m));
  TEST_ASSERT_FALSE(parseOtaManifest("{\"version\":\"0.2.0\",\"url\":\"https://exemple.fr/fw.bin\",\"sha256\":\"" SHA "\"}", &m));
  TEST_ASSERT_FALSE(parseOtaManifest("{\"version\":\"0.2.0\",\"url\":\"https://exemple.fr/fw.bin\",\"sha256\":\"" SHA
                                     "\",\"signature\":\"zz\"}", &m));
  TEST_ASSERT_FALSE(parseOtaManifest("<html>404</html>", &m));
}

void test_hex_to_bytes() {
  uint8_t out[4];
  TEST_ASSERT_EQUAL(3, hexToBytes("00ff7A", out, sizeof out));
  TEST_ASSERT_EQUAL_HEX8(0x00, out[0]);
  TEST_ASSERT_EQUAL_HEX8(0xff, out[1]);
  TEST_ASSERT_EQUAL_HEX8(0x7a, out[2]);
  TEST_ASSERT_EQUAL(-1, hexToBytes("abc", out, sizeof out));         // longueur impaire
  TEST_ASSERT_EQUAL(-1, hexToBytes("zz", out, sizeof out));          // pas de l'hexadécimal
  TEST_ASSERT_EQUAL(-1, hexToBytes("0011223344", out, sizeof out));  // trop long
}

void test_version_comparison() {
  TEST_ASSERT_TRUE(compareVersions("0.2.0", "0.1.9") > 0);
  TEST_ASSERT_TRUE(compareVersions("0.10.0", "0.9.0") > 0);  // numérique, pas alphabétique
  TEST_ASSERT_TRUE(compareVersions("1.0.0", "1.0.0") == 0);
  TEST_ASSERT_TRUE(compareVersions("0.9.9", "1.0.0") < 0);

  OtaManifest m;
  strcpy(m.version, "0.2.0");
  TEST_ASSERT_TRUE(shouldUpdate("0.1.0", m));
  TEST_ASSERT_FALSE(shouldUpdate("0.2.0", m));
  TEST_ASSERT_FALSE(shouldUpdate("0.3.0", m));
}

void test_event_log_keeps_latest_lines() {
  static EventLog log;
  for (int i = 0; i < EventLog::kLines + 5; i++) {
    char text[32];
    snprintf(text, sizeof text, "ligne %d", i);
    log.add(1000 + i, text);
  }
  TEST_ASSERT_EQUAL(EventLog::kLines, log.size());
  const std::string dump = log.dump();
  TEST_ASSERT_NULL(strstr(dump.c_str(), "ligne 4\n"));
  TEST_ASSERT_EQUAL(0, dump.find("1005\tligne 5\n"));
  TEST_ASSERT_NOT_NULL(strstr(dump.c_str(), "ligne 52\n"));
}

void test_crew_parsing() {
  const char* text =
      "{\"people\": [{\"craft\": \"ISS\", \"name\": \"Sophie Adenot\"}, {\"name\": \"Zhang Lu\", \"craft\": \"Tiangong\"},"
      " {\"craft\": \"ISS\", \"name\": \"Jos\xC3\xA9 M\xC3\xBCller\"}, {\"craft\": \"ISS\", \"name\": \"\xD0\x9E\xD0\xBB\xD0\xB5\xD0\xB3 K\"}],"
      " \"number\": 4, \"message\": \"success\"}";
  Crew crew;
  TEST_ASSERT_TRUE(parseCrew(text, "ISS", &crew));
  TEST_ASSERT_EQUAL(3, crew.count);
  TEST_ASSERT_EQUAL_STRING("Sophie Adenot", crew.names[0]);
  TEST_ASSERT_EQUAL_STRING("Jos\xC3\xA9 M\xC3\xBCller", crew.names[1]);  // les accents latins sont gardés
  TEST_ASSERT_EQUAL_STRING("???? K", crew.names[2]);                       // le cyrillique est remplacé
  TEST_ASSERT_TRUE(parseCrew(text, "Tiangong", &crew));
  TEST_ASSERT_EQUAL(1, crew.count);
  TEST_ASSERT_TRUE(parseCrew("{\"people\": [], \"number\": 0}", "ISS", &crew));
  TEST_ASSERT_EQUAL(0, crew.count);
  TEST_ASSERT_FALSE(parseCrew("<html>erreur</html>", "ISS", &crew));
  TEST_ASSERT_FALSE(parseCrew("{\"people\": \"aucun\"}", "ISS", &crew));
}

static unsigned g_seed = 12345;
static unsigned fakeRandom() { return g_seed = g_seed * 1103515245u + 12345u; }

void test_access_code() {
  char a[9], b[9];
  makeAccessCode(fakeRandom, a);
  makeAccessCode(fakeRandom, b);
  TEST_ASSERT_EQUAL(8, strlen(a));
  TEST_ASSERT_TRUE(strcmp(a, b) != 0);
  TEST_ASSERT_NULL(strpbrk(a, "01loi"));  // pas de caractères qu'on confond en recopiant
  for (const char* p = a; *p; p++) TEST_ASSERT_TRUE((*p >= 'a' && *p <= 'z') || (*p >= '2' && *p <= '9'));
}

void test_nightlight_setting() {
  Config c;
  TEST_ASSERT_EQUAL(30, c.nightlightMinutes);
  TEST_ASSERT_TRUE(settingsFromJson("{\"nightlightMinutes\":45}", &c));
  TEST_ASSERT_EQUAL(45, c.nightlightMinutes);
  TEST_ASSERT_FALSE(settingsFromJson("{\"nightlightMinutes\":600}", &c));
  Config d;
  TEST_ASSERT_TRUE(settingsFromJson(settingsToJson(c).c_str(), &d));
  TEST_ASSERT_EQUAL(45, d.nightlightMinutes);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_json_lite);
  RUN_TEST(test_settings_round_trip);
  RUN_TEST(test_settings_partial_and_invalid);
  RUN_TEST(test_night_hours);
  RUN_TEST(test_ota_manifest);
  RUN_TEST(test_hex_to_bytes);
  RUN_TEST(test_version_comparison);
  RUN_TEST(test_event_log_keeps_latest_lines);
  RUN_TEST(test_crew_parsing);
  RUN_TEST(test_access_code);
  RUN_TEST(test_nightlight_setting);
  return UNITY_END();
}
