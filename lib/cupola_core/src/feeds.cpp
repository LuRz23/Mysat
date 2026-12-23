#include "feeds.h"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

#include "astro.h"
#include "json_lite.h"

namespace cupola {

namespace {

const Fit kSame{};
// SDO et SOHO publient en 512 px : on garde le carré central. Le disque visible (HMI) remplit
// presque toute l'image : on le réduit pour qu'il tienne dans l'écran rond.
const Fit kSun512{16, 16, 480, 480};
const Fit kSunHmi{0, 0, 512, 456};
// GOES : 678 px, avec un bandeau en bas de l'image.
const Fit kGoes{0, 0, 678, 456, false, 227, 452};
// Himawari : 601 px, disque décentré, texte dans les coins.
const Fit kHimawari{36, 26, 552, 456, false, 227};
// EPIC : 1080 px décodés à moitié (540 px) ; la Terre n'y occupe qu'environ 85 % de la largeur.
const Fit kEpic{30, 30, 480, 456, true, 227};

const char* kEumetsat = "MTG-I1 - EUMETSAT";

// Couleurs vraies et type de nuages ne sont en ligne qu'une heure environ après la prise de vue
// (mesuré le 10/12/2026 : 55 min), contre 25 min pour les autres canaux : on vise 80 min.
const FeedView kChannels[] = {
    {"Couleurs vraies", kEumetsat, FeedSource::WmsBox, "mtg_fd:rgb_truecolour", false, false, kSame, 120, 170, 255, 0, 8, true},
    {"Infrarouge 10,5 µm", kEumetsat, FeedSource::WmsBox, "mtg_fd:ir105_hrfi", true, false, kSame, 200, 200, 210, 0},
    {"Type de nuages", kEumetsat, FeedSource::WmsBox, "mtg_fd:rgb_cloudtype", false, false, kSame, 255, 90, 60, 0, 8, true},
    {"Poussières", kEumetsat, FeedSource::WmsBox, "mtg_fd:rgb_dust", false, false, kSame, 230, 60, 200, 0},
    {"Éclairs • Europe", "Lightning Imager - EUMETSAT", FeedSource::WmsLightning, "mtg_fd:li_afa", true, false, kSame, 200, 180, 255, 0},
    {"Éclairs • Afrique", "Lightning Imager - EUMETSAT", FeedSource::WmsLightning, "mtg_fd:li_afa", true, true, kSame, 200, 180, 255, 0},
};

const FeedView kSun[] = {
    {"Visible • taches", "SDO/HMI - NASA", FeedSource::Url, "https://sdo.gsfc.nasa.gov/assets/img/latest/latest_512_HMIIC.jpg", false, false, kSunHmi, 255, 150, 20, 0},
    {"171 Å • boucles", "SDO/AIA - NASA", FeedSource::Url, "https://sdo.gsfc.nasa.gov/assets/img/latest/latest_512_0171.jpg", false, false, kSun512, 255, 190, 30, 0},
    {"193 Å • couronne", "SDO/AIA - NASA", FeedSource::Url, "https://sdo.gsfc.nasa.gov/assets/img/latest/latest_512_0193.jpg", false, false, kSun512, 200, 140, 80, 0},
    {"304 Å • chromosphère", "SDO/AIA - NASA", FeedSource::Url, "https://sdo.gsfc.nasa.gov/assets/img/latest/latest_512_0304.jpg", false, false, kSun512, 255, 50, 20, 0},
    {"Coronographe C2", "SOHO/LASCO - ESA/NASA", FeedSource::Url, "https://soho.nascom.nasa.gov/data/realtime/c2/512/latest.jpg", false, false, kSun512, 255, 80, 30, 0},
    {"Coronographe C3", "SOHO/LASCO - ESA/NASA", FeedSource::Url, "https://soho.nascom.nasa.gov/data/realtime/c3/512/latest.jpg", false, false, kSun512, 50, 110, 255, 0},
};

const FeedView kEarths[] = {
    {"Meteosat • 0°", "MTG-I1 - EUMETSAT", FeedSource::SharedDisk, "", false, false, kSame, 150, 190, 255, 0.0f},
    {"GOES-19 • 75° O", "GOES-19 - NOAA", FeedSource::Url, "https://cdn.star.nesdis.noaa.gov/GOES19/ABI/FD/GEOCOLOR/678x678.jpg", false, false, kGoes, 150, 190, 255, -75.2f},
    {"Himawari • 141° E", "Himawari-9 - JMA", FeedSource::UrlByTime, "https://www.data.jma.go.jp/mscweb/data/himawari/img/fd_/fd__trm_HHMM.jpg", false, false, kHimawari, 150, 190, 255, 140.7f},
    {"DSCOVR • 1,5 million km", "DSCOVR/EPIC - NASA", FeedSource::Epic, "https://epic.gsfc.nasa.gov/api/natural", false, false, kEpic, 255, 230, 160, kLonSun},
};

const Feed kFeeds[kFeedCount] = {
    {"Canaux MTG", kChannels, sizeof kChannels / sizeof kChannels[0], 600},
    {"Soleil", kSun, sizeof kSun / sizeof kSun[0], 900},
    {"Terres", kEarths, sizeof kEarths / sizeof kEarths[0], 600},
};

// Jours écoulés depuis 1970 pour une date du calendrier grégorien.
int64_t daysFromCivil(int y, int m, int d) {
  y -= m <= 2;
  const int64_t era = (y >= 0 ? y : y - 399) / 400;
  const int yoe = static_cast<int>(y - era * 400);
  const int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}

int64_t toUnix(int y, int mo, int d, int h, int mi, int s) {
  return daysFromCivil(y, mo, d) * 86400 + h * 3600 + mi * 60 + s;
}

}  // namespace

const Feed& feed(int index) { return kFeeds[index < 0 || index >= kFeedCount ? 0 : index]; }

BBox feedBBox(const Config& config, const FeedView& view) {
  if (view.wide) return {-38.0, -33.0, 42.0, 47.0};  // Europe du Sud et Afrique, 80° de côté
  return squareBBox(config.home.latDeg, config.home.lonDeg, 28.0);
}

int64_t feedImageTime(const FeedView& view, int64_t nowUnix) {
  if (nowUnix < 1700000000) return 0;
  switch (view.source) {
    case FeedSource::WmsBox:
    case FeedSource::WmsLightning:
      return (nowUnix / 600 - (view.lagSteps ? view.lagSteps : 3)) * 600;  // publiées avec du retard
    case FeedSource::UrlByTime:
      return ((nowUnix - 20 * 60) / 600) * 600;  // en ligne une douzaine de minutes après la prise de vue
    default:
      return 0;
  }
}

std::string feedUrl(const Config& config, const FeedView& view, int64_t imageTime) {
  const std::string stamp = imageTime ? wmsTime(imageTime) : std::string();
  switch (view.source) {
    case FeedSource::WmsBox:
      return wmsUrlBBox(view.ref, feedBBox(config, view), 480, stamp, view.png ? "png" : "jpeg");
    case FeedSource::WmsLightning:
      return wmsUrlBBox(config.imageLayer, feedBBox(config, view), 480, stamp);
    case FeedSource::UrlByTime: {
      std::string url = view.ref;
      const size_t at = url.find("HHMM");
      if (at == std::string::npos || !imageTime) return "";
      char hhmm[8];
      const int minutes = static_cast<int>(imageTime % 86400 / 60);
      snprintf(hhmm, sizeof hhmm, "%02d%02d", minutes / 60, minutes % 60);
      return url.replace(at, 4, hhmm);
    }
    case FeedSource::SharedDisk:
      return "";
    default:
      return view.ref;
  }
}

std::string feedOverlayUrl(const Config& config, const FeedView& view, int64_t imageTime) {
  if (view.source != FeedSource::WmsLightning) return "";
  const std::string stamp = imageTime ? wmsTime(imageTime) : std::string();
  return wmsUrlBBox(view.ref, feedBBox(config, view), 480, stamp, "png") + "&transparent=true";
}

bool epicLatest(const char* json, std::string* url, int64_t* timeUnix) {
  // La liste est dans l'ordre du temps : on prend la dernière entrée.
  const char* last = nullptr;
  for (const char* p = json; (p = strstr(p, "\"identifier\"")); p++) last = p;
  if (!last) return false;
  char image[64], date[32];
  if (!json::readString(last, "image", image, sizeof image) || !json::readString(last, "date", date, sizeof date))
    return false;
  int y, mo, d, h, mi, s;
  if (sscanf(date, "%d-%d-%d %d:%d:%d", &y, &mo, &d, &h, &mi, &s) != 6) return false;
  for (const char* c = image; *c; c++)
    if (!(isalnum(static_cast<unsigned char>(*c)) || *c == '_')) return false;  // le nom part dans une adresse
  char buf[160];
  snprintf(buf, sizeof buf, "https://epic.gsfc.nasa.gov/archive/natural/%04d/%02d/%02d/jpg/%s.jpg", y, mo, d, image);
  *url = buf;
  *timeUnix = toUnix(y, mo, d, h, mi, s);
  return true;
}

bool parseHttpDate(const char* text, int64_t* unixSeconds) {
  static const char* months = "JanFebMarAprMayJunJulAugSepOctNovDec";
  char name[4] = "";
  int d, y, h, mi, s;
  const char* comma = strchr(text, ',');
  if (!comma || sscanf(comma + 1, " %d %3s %d %d:%d:%d", &d, name, &y, &h, &mi, &s) != 6) return false;
  const char* found = strstr(months, name);
  if (!found || (found - months) % 3 || d < 1 || d > 31 || y < 1970) return false;
  *unixSeconds = toUnix(y, static_cast<int>(found - months) / 3 + 1, d, h, mi, s);
  return true;
}

double bearingDeg(double fromLatDeg, double fromLonDeg, double toLatDeg, double toLonDeg) {
  const double p1 = fromLatDeg * kDeg, p2 = toLatDeg * kDeg, dl = (toLonDeg - fromLonDeg) * kDeg;
  const double b = atan2(sin(dl) * cos(p2), cos(p1) * sin(p2) - sin(p1) * cos(p2) * cos(dl)) / kDeg;
  return b < 0 ? b + 360.0 : b;
}

FitWriter::FitWriter(const Fit& fit, uint16_t* screen, int screenSize)
    : fit_(fit), screen_(screen), size_(screenSize), offset_((screenSize - fit.dstSize) / 2) {}

void FitWriter::clear(uint16_t* screen, int screenSize) {
  memset(screen, 0, static_cast<size_t>(screenSize) * screenSize * 2);
}

void FitWriter::block(const uint16_t* pixels, int x, int y, int w, int h, int stride) {
  // Pixel d de la destination <- pixel srcX + sourceOf(d) de la source. On cherche les d dont
  // la source tombe dans le bloc.
  const int n = fit_.dstSize, s = fit_.srcSize;
  auto firstAtLeast = [&](int source) {  // plus petit d tel que sourceOf(d) >= source
    if (source <= 0) return 0;
    int d = static_cast<int>((static_cast<int64_t>(2) * source * n) / (2 * s)) - 1;
    if (d < 0) d = 0;
    while (d < n && sourceOf(d) < source) d++;
    return d;
  };
  const int dy0 = firstAtLeast(y - fit_.srcY), dy1 = firstAtLeast(y + h - fit_.srcY);
  const int dx0 = firstAtLeast(x - fit_.srcX), dx1 = firstAtLeast(x + w - fit_.srcX);
  for (int dy = dy0; dy < dy1 && dy < n; dy++) {
    const uint16_t* from = pixels + (fit_.srcY + sourceOf(dy) - y) * stride - x + fit_.srcX;
    uint16_t* to = screen_ + (dy + offset_) * size_ + offset_;
    for (int dx = dx0; dx < dx1 && dx < n; dx++) to[dx] = from[sourceOf(dx)];
  }
}

void FitWriter::finish() {
  const int half = size_ / 2, r2 = fit_.maskRadius * fit_.maskRadius;
  for (int y = 0; y < size_; y++) {
    uint16_t* line = screen_ + y * size_;
    if (y >= fit_.blackFromY) {
      memset(line, 0, size_ * 2);
      continue;
    }
    if (fit_.maskRadius <= 0) continue;
    const int dy = y - half;
    for (int x = 0; x < size_; x++) {
      const int dx = x - half;
      if (dx * dx + dy * dy > r2) line[x] = 0;
    }
  }
}

void LightningBins::add(int x, int y, int weight) {
  const double lat = box_.latMax - (y + 0.5) / size_ * (box_.latMax - box_.latMin);
  const double lon = box_.lonMin + (x + 0.5) / size_ * (box_.lonMax - box_.lonMin);
  const int bin = static_cast<int>(lround(bearingDeg(home_.latDeg, home_.lonDeg, lat, lon) / 15.0)) % 24;
  bins_[bin] += weight;
}

uint32_t LightningBins::result(uint8_t out[24]) const {
  uint32_t top = 0, total = 0;
  for (uint32_t v : bins_) {
    if (v > top) top = v;
    total += v;
  }
  for (int i = 0; i < 24; i++) out[i] = top ? static_cast<uint8_t>((static_cast<uint64_t>(bins_[i]) * 255 + top - 1) / top) : 0;
  return total;
}

}  // namespace cupola
