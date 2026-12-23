#include "photo.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace cupola {

namespace {

// Copie le champ qui commence en `p` (jusqu'à `;` ou la fin de ligne). Renvoie false s'il est
// vide ou trop long alors qu'il est obligatoire.
const char* field(const char* p, char* out, size_t size, bool* ok) {
  size_t n = 0;
  while (*p && *p != ';' && *p != '\n' && *p != '\r') {
    if (n + 1 < size) out[n] = *p;
    n++;
    p++;
  }
  out[n < size ? n : size - 1] = '\0';
  *ok = n > 0 && n < size;
  return *p == ';' ? p + 1 : p;
}

bool number(const char* text, double lo, double hi, double* out) {
  char* end = nullptr;
  *out = std::strtod(text, &end);
  return end != text && *end == '\0' && *out >= lo && *out <= hi;
}

// Un identifiant sert à fabriquer une adresse : on n'accepte que lettres, chiffres et tirets.
bool safeId(const char* id) {
  if (!std::strchr(id, '-')) return false;
  for (const char* c = id; *c; c++)
    if (!((*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') || *c == '-')) return false;
  return true;
}

}  // namespace

int parsePhotoIndex(const char* text, PhotoRef* out, int capacity) {
  int count = 0;
  const char* p = text;
  while (*p && count < capacity) {
    PhotoRef photo;
    char lat[16], lon[16], date[16];
    bool okId, okLat, okLon, okDate, okPlace;
    const char* q = field(p, photo.id, sizeof photo.id, &okId);
    q = field(q, lat, sizeof lat, &okLat);
    q = field(q, lon, sizeof lon, &okLon);
    q = field(q, date, sizeof date, &okDate);
    q = field(q, photo.place, sizeof photo.place, &okPlace);  // facultatif, tronqué s'il est long
    while (*q && *q != '\n') q++;
    p = *q ? q + 1 : q;
    double latDeg, lonDeg, dateValue;
    if (!okId || !okLat || !okLon || !okDate || !safeId(photo.id)) continue;
    if (!number(lat, -90, 90, &latDeg) || !number(lon, -180, 180, &lonDeg)) continue;
    if (!number(date, 19600101, 21001231, &dateValue)) continue;
    photo.latDeg = static_cast<float>(latDeg);
    photo.lonDeg = static_cast<float>(lonDeg);
    photo.date = static_cast<uint32_t>(dateValue);
    out[count++] = photo;
  }
  return count;
}

const PhotoRef* nearestPhoto(const PhotoRef* photos, int count, double latDeg, double lonDeg, double maxKm) {
  const float kmPerDeg = 111.19f;
  const float cosLat = static_cast<float>(std::cos(latDeg * 3.14159265358979 / 180.0));
  const PhotoRef* best = nullptr;
  float bestKm2 = static_cast<float>(maxKm * maxKm);
  for (int i = 0; i < count; i++) {
    float dLon = photos[i].lonDeg - static_cast<float>(lonDeg);
    if (dLon > 180) dLon -= 360;
    if (dLon < -180) dLon += 360;
    const float dx = dLon * cosLat * kmPerDeg, dy = (photos[i].latDeg - static_cast<float>(latDeg)) * kmPerDeg;
    const float km2 = dx * dx + dy * dy;
    if (km2 <= bestKm2) {
      bestKm2 = km2;
      best = &photos[i];
    }
  }
  return best;
}

std::string photoUrl(const PhotoRef& photo) {
  const char* dash = std::strchr(photo.id, '-');
  const std::string mission(photo.id, dash ? static_cast<size_t>(dash - photo.id) : 0);
  return "https://eol.jsc.nasa.gov/DatabaseImages/ESC/small/" + mission + "/" + photo.id + ".JPG";
}

std::string photoDateFr(uint32_t date) {
  static const char* months[12] = {"janv.", "févr.", "mars", "avr.", "mai",  "juin",
                                   "juil.", "août",  "sept.", "oct.", "nov.", "déc."};
  const unsigned year = date / 10000, month = date / 100 % 100, day = date % 100;
  if (month < 1 || month > 12 || day < 1 || day > 31) return "";
  char buf[32];
  std::snprintf(buf, sizeof buf, "%u %s %u", day, months[month - 1], year);
  return buf;
}

namespace {
inline int red(uint16_t c) { return c >> 11; }
inline int green(uint16_t c) { return (c >> 5) & 63; }
inline int blue(uint16_t c) { return c & 31; }
}  // namespace

void cropScaleRgb565(const uint16_t* src, int w, int h, uint16_t* dst, int size) {
  const int side = w < h ? w : h;
  const int left = (w - side) / 2, top = (h - side) / 2;
  // Coordonnées source en virgule fixe 16.16, centre de pixel sur centre de pixel.
  const int32_t step = static_cast<int32_t>((static_cast<int64_t>(side) << 16) / size);
  for (int y = 0; y < size; y++) {
    int32_t sy = y * step + step / 2 - 32768;
    if (sy < 0) sy = 0;
    int y0 = sy >> 16;
    if (y0 > side - 1) y0 = side - 1;
    const int y1 = y0 + 1 < side ? y0 + 1 : y0;
    const int fy = (sy >> 8) & 255;
    const uint16_t* row0 = src + (top + y0) * w + left;
    const uint16_t* row1 = src + (top + y1) * w + left;
    for (int x = 0; x < size; x++) {
      int32_t sx = x * step + step / 2 - 32768;
      if (sx < 0) sx = 0;
      int x0 = sx >> 16;
      if (x0 > side - 1) x0 = side - 1;
      const int x1 = x0 + 1 < side ? x0 + 1 : x0;
      const int fx = (sx >> 8) & 255;
      const uint16_t a = row0[x0], b = row0[x1], c = row1[x0], d = row1[x1];
      const int wa = (256 - fx) * (256 - fy), wb = fx * (256 - fy), wc = (256 - fx) * fy, wd = fx * fy;
      const int r = (red(a) * wa + red(b) * wb + red(c) * wc + red(d) * wd + 32768) >> 16;
      const int g = (green(a) * wa + green(b) * wb + green(c) * wc + green(d) * wd + 32768) >> 16;
      const int bl = (blue(a) * wa + blue(b) * wb + blue(c) * wc + blue(d) * wd + 32768) >> 16;
      dst[y * size + x] = static_cast<uint16_t>((r << 11) | (g << 5) | bl);
    }
  }
}

}  // namespace cupola
