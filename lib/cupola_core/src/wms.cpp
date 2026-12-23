#include "wms.h"

#include <cmath>
#include <cstdio>
#include <ctime>

#include "astro.h"

namespace cupola {

namespace {
const char* kBase = "https://view.eumetsat.int/geoserver/wms?service=WMS&version=1.3.0&request=GetMap";
const char* kGibsBase = "https://gibs.earthdata.nasa.gov/wms/epsg4326/best/wms.cgi?service=WMS&version=1.3.0&request=GetMap";

std::string common(const char* base, const std::string& layer, int sizePx, const std::string& time, const char* format) {
  char buf[96];
  std::snprintf(buf, sizeof buf, "&styles=&width=%d&height=%d&format=image/%s", sizePx, sizePx, format);
  std::string s = std::string(base) + "&layers=" + layer + buf;
  if (!time.empty()) s += "&time=" + time;
  return s;
}
}  // namespace

BBox squareBBox(double lat, double lon, double heightDeg) {
  const double halfLat = heightDeg / 2.0;
  const double halfLon = halfLat / std::cos(lat * kDeg);
  return {lat - halfLat, lon - halfLon, lat + halfLat, lon + halfLon};
}

bool latLonToPixel(const BBox& b, int sizePx, double lat, double lon, int* x, int* y) {
  const double fx = (lon - b.lonMin) / (b.lonMax - b.lonMin);
  const double fy = (b.latMax - lat) / (b.latMax - b.latMin);
  if (fx < 0 || fx >= 1 || fy < 0 || fy >= 1) return false;
  *x = static_cast<int>(fx * sizePx);
  *y = static_cast<int>(fy * sizePx);
  return true;
}

namespace {
double clampTo(double v, double lo, double hi) { return v < lo ? lo : v > hi ? hi : v; }
}  // namespace

void panCenter(double* lat, double* lon, double heightDeg, int sizePx, int dxPx, int dyPx) {
  const double degPerPx = heightDeg / sizePx;
  const double newLat = clampTo(*lat + dyPx * degPerPx, 25.0, 65.0);
  // La largeur d'un pixel en longitude dépend de la latitude du centre de l'image affichée.
  *lon = clampTo(*lon - dxPx * degPerPx / std::cos(*lat * kDeg), -30.0, 45.0);
  *lat = newLat;
}

void centerOffsetPx(double imageLat, double imageLon, double wantedLat, double wantedLon, double heightDeg, int sizePx,
                    int* dxPx, int* dyPx) {
  const double pxPerDeg = sizePx / heightDeg;
  *dxPx = static_cast<int>(std::lround((imageLon - wantedLon) * std::cos(imageLat * kDeg) * pxPerDeg));
  *dyPx = static_cast<int>(std::lround((wantedLat - imageLat) * pxPerDeg));
}

std::string wmsTime(int64_t unixSeconds, int stepsBack) {
  const int64_t step = 600;
  time_t t = static_cast<time_t>((unixSeconds / step - stepsBack) * step);
  struct tm tmv;
  gmtime_r(&t, &tmv);
  char buf[32];
  std::strftime(buf, sizeof buf, "%Y-%m-%dT%H:%M:%SZ", &tmv);
  return buf;
}

namespace {
std::string bboxArgs(const BBox& b) {
  char buf[128];
  // WMS 1.3.0 + EPSG:4326 : l'ordre des axes est latitude puis longitude.
  std::snprintf(buf, sizeof buf, "&crs=EPSG:4326&bbox=%.4f,%.4f,%.4f,%.4f", b.latMin, b.lonMin, b.latMax, b.lonMax);
  return buf;
}
}  // namespace

std::string wmsUrlBBox(const std::string& layer, const BBox& b, int sizePx, const std::string& time, const char* format) {
  return common(kBase, layer, sizePx, time, format) + bboxArgs(b);
}

std::string gibsUrl(const std::string& layer, const BBox& b, int sizePx, const std::string& date) {
  return common(kGibsBase, layer, sizePx, date, "jpeg") + bboxArgs(b);
}

std::string wmsUrlDisk(const std::string& layer, double centerLonDeg, int sizePx, const std::string& time,
                       const char* format) {
  char buf[128];
  std::snprintf(buf, sizeof buf, "&crs=AUTO:42003,1,%.2f,0&bbox=-6378137,-6378137,6378137,6378137", centerLonDeg);
  return common(kBase, layer, sizePx, time, format) + buf;
}

}  // namespace cupola
