#include "settings.h"

#include <cstdio>

#include "json_lite.h"

namespace cupola {

std::string settingsToJson(const Config& c) {
  char buf[512];
  snprintf(buf, sizeof buf,
           "{\"lat\":%.4f,\"lon\":%.4f,\"altM\":%.0f,\"mtgI2Lon\":%.2f,"
           "\"ringNorthOffset\":%.0f,\"ringClockwise\":%s,\"ringBrightness\":%d,\"screenBrightness\":%d,"
           "\"nightStart\":%d,\"nightEnd\":%d,\"nightScreenBrightness\":%d,"
           "\"inactivityS\":%u,\"nightlightMinutes\":%d,\"issVisibleOnly\":%s,\"autoLight\":%s}",
           c.home.latDeg, c.home.lonDeg, c.home.altM, c.mtgI2LonDeg, c.ring.northOffsetDeg,
           c.ring.clockwise ? "true" : "false", c.ringMaxBrightness, c.screenBrightness, c.nightStartHour,
           c.nightEndHour, c.nightScreenBrightness, static_cast<unsigned>(c.inactivityS), c.nightlightMinutes,
           c.issVisibleOnly ? "true" : "false", c.autoLight ? "true" : "false");
  return buf;
}

namespace {
// Lit un nombre optionnel ; renvoie false seulement s'il est présent et hors limites.
bool number(const char* text, const char* key, double lo, double hi, double* value) {
  double v;
  if (!json::readNumber(text, key, &v)) return true;
  if (!(v >= lo && v <= hi)) return false;
  *value = v;
  return true;
}
}  // namespace

bool settingsFromJson(const char* text, Config* config) {
  Config c = *config;
  double lat = c.home.latDeg, lon = c.home.lonDeg, alt = c.home.altM, sat = c.mtgI2LonDeg;
  double offset = c.ring.northOffsetDeg, ringB = c.ringMaxBrightness, screenB = c.screenBrightness;
  double nightStart = c.nightStartHour, nightEnd = c.nightEndHour, nightB = c.nightScreenBrightness;
  double inactivity = c.inactivityS, nightlight = c.nightlightMinutes;
  const bool ok = number(text, "lat", -90, 90, &lat) && number(text, "lon", -180, 180, &lon) &&
                  number(text, "altM", -500, 9000, &alt) && number(text, "mtgI2Lon", -180, 180, &sat) &&
                  number(text, "ringNorthOffset", 0, 360, &offset) &&
                  // Plafond matériel de l'anneau : environ 30 % (voir le cahier des charges).
                  number(text, "ringBrightness", 0, 76, &ringB) && number(text, "screenBrightness", 10, 255, &screenB) &&
                  number(text, "nightStart", 0, 23, &nightStart) && number(text, "nightEnd", 0, 23, &nightEnd) &&
                  number(text, "nightScreenBrightness", 0, 255, &nightB) &&
                  number(text, "inactivityS", 30, 3600, &inactivity) &&
                  number(text, "nightlightMinutes", 5, 180, &nightlight);
  if (!ok) return false;
  c.home = {lat, lon, alt};
  c.mtgI2LonDeg = sat;
  c.ring.northOffsetDeg = offset;
  c.ringMaxBrightness = static_cast<uint8_t>(ringB);
  c.screenBrightness = static_cast<uint8_t>(screenB);
  c.nightStartHour = static_cast<uint8_t>(nightStart);
  c.nightEndHour = static_cast<uint8_t>(nightEnd);
  c.nightScreenBrightness = static_cast<uint8_t>(nightB);
  c.inactivityS = static_cast<uint32_t>(inactivity);
  c.nightlightMinutes = static_cast<uint8_t>(nightlight);
  json::readBool(text, "ringClockwise", &c.ring.clockwise);
  json::readBool(text, "issVisibleOnly", &c.issVisibleOnly);
  json::readBool(text, "autoLight", &c.autoLight);
  *config = c;
  return true;
}

bool isNightHour(int hour, int start, int end) {
  if (start == end) return false;  // plage vide = pas de veille
  return start < end ? (hour >= start && hour < end) : (hour >= start || hour < end);
}

}  // namespace cupola
