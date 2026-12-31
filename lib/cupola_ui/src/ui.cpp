#include "ui.h"

#include <lvgl.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>

#include "astro.h"
#include "cities.h"
#include "portal.h"
#include "ring.h"
#include "sky.h"
#include "sky_data.h"

LV_FONT_DECLARE(font_cupola_16)
LV_FONT_DECLARE(font_cupola_22)
LV_FONT_DECLARE(font_cupola_30)
LV_FONT_DECLARE(font_cupola_56)

namespace cupola {
namespace ui {

namespace {

Host* g_host = nullptr;

const lv_color_t kAmber = lv_color_hex(0xFFA000);
const lv_color_t kGrey = lv_color_hex(0x9AA4B2);

// Hauteur en degrés de latitude des vues zoomées.
const double kZoomHeightDeg[kZoomCount] = {0, 28, 11};

lv_obj_t* newScreen() {
  lv_obj_t* old = lv_scr_act();
  lv_obj_t* scr = lv_obj_create(nullptr);
  lv_obj_set_style_bg_color(scr, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
  lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
  lv_scr_load(scr);
  if (old) lv_obj_del(old);
  return scr;
}

lv_obj_t* label(lv_obj_t* parent, const char* text, const lv_font_t* font, lv_color_t color) {
  lv_obj_t* l = lv_label_create(parent);
  lv_label_set_text(l, text);
  lv_obj_set_style_text_font(l, font, 0);
  lv_obj_set_style_text_color(l, color, 0);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  return l;
}

// Étiquette lisible par-dessus une image : fond sombre translucide.
lv_obj_t* pill(lv_obj_t* parent, const char* text, const lv_font_t* font) {
  lv_obj_t* l = label(parent, text, font, lv_color_white());
  lv_obj_set_style_bg_color(l, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(l, LV_OPA_60, 0);
  lv_obj_set_style_radius(l, 14, 0);
  lv_obj_set_style_pad_hor(l, 12, 0);
  lv_obj_set_style_pad_ver(l, 5, 0);
  return l;
}

lv_obj_t* dot(lv_obj_t* parent, int cx, int cy, int diameter, lv_color_t fill, lv_color_t border) {
  lv_obj_t* d = lv_obj_create(parent);
  lv_obj_remove_style_all(d);
  lv_obj_set_size(d, diameter, diameter);
  lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(d, fill, 0);
  lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);
  lv_obj_set_style_border_color(d, border, 0);
  lv_obj_set_style_border_width(d, 2, 0);
  lv_obj_set_pos(d, cx - diameter / 2, cy - diameter / 2);
  return d;
}

// Nombre entier avec espaces entre les milliers : 37827 -> "37 827".
std::string thousands(long long v) {
  std::string digits = std::to_string(v);
  std::string out;
  for (size_t i = 0; i < digits.size(); i++) {
    if (i && (digits.size() - i) % 3 == 0) out += ' ';
    out += digits[i];
  }
  return out;
}

std::string localTime(int64_t unixSeconds, const char* format) {
  time_t t = static_cast<time_t>(unixSeconds);
  struct tm tmv;
  localtime_r(&t, &tmv);
  char buf[48];
  strftime(buf, sizeof buf, format, &tmv);
  return buf;
}

void ringClear() { memset(g_host->ring.rgb, 0, sizeof g_host->ring.rgb); }

// Ajoute un point lumineux à l'azimut donné (les couleurs se cumulent).
void ringAdd(double azimuthDeg, int r, int g, int b, double width) {
  const RingGeometry& geo = g_host->config.ring;
  const double pos = ringPosition(geo, azimuthDeg);
  for (int i = 0; i < geo.ledCount && i < 24; i++) {
    const double w = ringWeight(geo, pos, i, width);
    uint8_t* px = g_host->ring.rgb[i];
    px[0] = static_cast<uint8_t>(fmin(255.0, px[0] + r * w));
    px[1] = static_cast<uint8_t>(fmin(255.0, px[1] + g * w));
    px[2] = static_cast<uint8_t>(fmin(255.0, px[2] + b * w));
  }
}

// ---------------------------------------------------------------- Règle de navigation
// Tourner la couronne passe d'un mode à l'autre ; un appui agit dans le mode. Dans la vue Terre et
// les onglets, l'appui « prend en main » le mode : un cadre ambre entoure l'écran, une consigne dit
// ce que font la couronne et l'appui, et la couronne agit dans le mode (remonter le temps, changer de
// vue) au lieu de changer de mode. Un appui long, ou 20 secondes sans y toucher, rend la main.
// L'écran tactile suit la même règle : toucher = appuyer, balayer = tourner.
// Cadre et consigne sont posés sur la couche du dessus : ils restent quand l'écran est reconstruit.

const uint32_t kControlIdleMs = 20000;
lv_obj_t* g_frame = nullptr;
lv_obj_t* g_hint = nullptr;
bool g_hintTimed = false;
uint32_t g_hintUntilMs = 0;

void hideHint() {
  if (g_hint) lv_obj_del(g_hint);
  g_hint = nullptr;
  g_hintTimed = false;
}

// Consigne en bas de l'écran ; durationMs = 0 pour la garder (prise en main).
void showHint(const char* text, uint32_t durationMs) {
  hideHint();
  g_hint = pill(lv_layer_top(), text, &font_cupola_16);
  lv_obj_set_style_text_color(g_hint, kAmber, 0);
  lv_obj_align(g_hint, LV_ALIGN_BOTTOM_MID, 0, -112);
  g_hintTimed = durationMs > 0;
  g_hintUntilMs = lv_tick_get() + durationMs;
}

// Prise en main du mode (consigne donnée), ou fin de la prise en main (nullptr).
void setControl(const char* hint) {
  if (hint && !g_frame) {
    g_frame = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(g_frame);
    lv_obj_set_size(g_frame, kScreenSize, kScreenSize);
    lv_obj_set_style_radius(g_frame, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_color(g_frame, kAmber, 0);
    lv_obj_set_style_border_opa(g_frame, LV_OPA_80, 0);
    lv_obj_set_style_border_width(g_frame, 5, 0);
    lv_obj_clear_flag(g_frame, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_center(g_frame);
  } else if (!hint && g_frame) {
    lv_obj_del(g_frame);
    g_frame = nullptr;
  }
  if (hint) {
    // Seconde ligne, plus discrète : comment sortir de la prise en main.
    std::string text = std::string(hint) + "\n#9AA4B2 Appui long : retour#";
    showHint(text.c_str(), 0);
    lv_label_set_recolor(g_hint, true);
  } else {
    hideHint();
  }
}

// ---------------------------------------------------------------- Vue par MTG-I1

class ViewMode : public Mode {
 public:
  const char* name() const override { return "Vue par MTG-I1"; }

  void enter() override {
    engaged_ = false;
    steps_ = 0;
    request();
    build();
  }
  void exit() override {
    if (engaged_) setControl(nullptr);
    engaged_ = false;
  }

  const char* pressHint() const override { return "Appuyer : remonter le temps, zoomer"; }

  // Premier appui : prise en main (la couronne remonte le temps). Ensuite, chaque appui change de zoom.
  void onClick() override {
    if (!engaged_) {
      engaged_ = true;
      setControl("Tourner : remonter le temps  •  Appuyer : zoom");
      lastActionMs_ = lv_tick_get();
    } else {
      zoom_ = (zoom_ + 1) % kZoomCount;
      request();
    }
    build();
  }

  // Appui long : fin de la prise en main, retour à l'image en direct.
  bool onBack() override {
    if (!engaged_) return false;
    release();
    return true;
  }

  // Pendant la prise en main, la couronne recule ou avance de 10 minutes par cran.
  bool onEncoder(int delta) override {
    if (!engaged_) return false;
    const int wanted = steps_ - delta;
    steps_ = wanted < 0 ? 0 : wanted > kMaxStepsBack ? kMaxStepsBack : wanted;
    request();
    build();
    return true;
  }

  // Glisser le doigt déplace les vues zoomées (pas le disque complet).
  bool onDrag(int dx, int dy) override {
    if (zoom_ == 0) return false;
    ViewRequest& view = g_host->view;
    panCenter(&view.centerLatDeg, &view.centerLonDeg, kZoomHeightDeg[zoom_], kScreenSize, dx, dy);
    request();
    build();
    return true;
  }

  void update(uint32_t) override {
    const Config& cfg = g_host->config;
    ViewRequest& view = g_host->view;
    const uint32_t idle = lv_tick_elaps(lastActionMs_);
    if (engaged_ && idle > kControlIdleMs) release();  // retour au direct
    const bool moved = view.centerLatDeg != cfg.home.latDeg || view.centerLonDeg != cfg.home.lonDeg;
    if (moved && idle > 120000) {  // retour sur la maison
      view.centerLatDeg = cfg.home.latDeg;
      view.centerLonDeg = cfg.home.lonDeg;
      request();
      build();
    }
    if (g_host->imageVersion != builtVersion_) build();
    else if (g_host->nowUnix / 60 != clockMinute_) setClock();

    // Anneau : en remontant le temps, il se remplit à rebours, un tour complet pour trois heures.
    ringClear();
    if (engaged_) {
      const int count = g_host->config.ring.ledCount;
      const int lit = steps_ * count / kMaxStepsBack;
      for (int i = 0; i < lit && i < 24; i++) {
        uint8_t* px = g_host->ring.rgb[(count - 1 - i) % 24];
        px[0] = 30;
        px[1] = 70;
        px[2] = 150;
      }
    }
  }

 private:
  void release() {
    engaged_ = false;
    steps_ = 0;
    setControl(nullptr);
    request();
    build();
  }

  // Sur le disque complet, la maison est vers y = 75 : l'horloge passe au-dessus, la ligne de la
  // vue en dessous, pour ne pas la cacher.
  int clockY() const { return zoom_ == 0 ? 18 : 26; }
  int subtitleY() const { return zoom_ == 0 ? 96 : 80; }

  // Heure qu'il est, en haut de l'écran (l'heure de l'image est en dessous, en petit).
  void setClock() {
    const int64_t now = g_host->nowUnix;
    clockMinute_ = now / 60;
    if (!clock_) return;
    if (!timeIsValid(now)) {
      lv_obj_add_flag(clock_, LV_OBJ_FLAG_HIDDEN);
      return;
    }
    lv_label_set_text(clock_, localTime(now, "%H:%M").c_str());
    lv_obj_clear_flag(clock_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_align(clock_, LV_ALIGN_TOP_MID, 0, clockY());
  }

  // Transmet à la plateforme ce que la vue veut afficher.
  void request() {
    ViewRequest& view = g_host->view;
    view.zoom = zoom_;
    view.stepsBack = steps_;
    view.version++;
    lastActionMs_ = lv_tick_get();
  }

  void build() {
    builtVersion_ = g_host->imageVersion;
    lv_obj_t* scr = newScreen();
    const Config& cfg = g_host->config;
    const ViewRequest& view = g_host->view;
    const EarthImage& image = g_host->images[zoom_];
    clock_ = nullptr;
    if (!image.pixels) {
      lv_obj_center(label(scr, "Image en attente...", &font_cupola_22, kGrey));
      clock_ = pill(scr, "", &font_cupola_30);
      setClock();
      return;
    }
    // Tant que l'image du nouveau centre n'est pas arrivée, on décale l'ancienne.
    int shiftX = 0, shiftY = 0;
    if (zoom_ > 0)
      centerOffsetPx(image.centerLatDeg, image.centerLonDeg, view.centerLatDeg, view.centerLonDeg,
                     kZoomHeightDeg[zoom_], kScreenSize, &shiftX, &shiftY);

    dsc_.header.always_zero = 0;
    dsc_.header.cf = LV_IMG_CF_TRUE_COLOR;
    dsc_.header.w = kScreenSize;
    dsc_.header.h = kScreenSize;
    dsc_.data_size = kScreenSize * kScreenSize * 2;
    dsc_.data = reinterpret_cast<const uint8_t*>(image.pixels);
    lv_obj_t* img = lv_img_create(scr);
    lv_img_cache_invalidate_src(&dsc_);
    lv_img_set_src(img, &dsc_);
    lv_obj_align(img, LV_ALIGN_CENTER, shiftX, shiftY);

    int x = 0, y = 0;
    if (homePixel(cfg, image, &x, &y)) {
      x += shiftX;
      y += shiftY;
      dot(scr, x, y, 18, lv_color_white(), lv_color_white());
      lv_obj_set_style_bg_opa(lv_obj_get_child(scr, -1), LV_OPA_30, 0);
      dot(scr, x, y, 8, kAmber, lv_color_white());
    }

    // En haut, l'heure qu'il est ; dessous, la vue et l'heure de l'image (publiée avec 20 à 30 min
    // de retard), à ne pas confondre avec l'heure actuelle.
    clock_ = pill(scr, "", &font_cupola_30);
    setClock();
    std::string top = zoomName(zoom_);
    if (timeIsValid(image.timeUnix)) top += "  •  image de " + localTime(image.timeUnix, "%H:%M");
    lv_obj_align(pill(scr, top.c_str(), &font_cupola_16), LV_ALIGN_TOP_MID, 0, subtitleY());

    if (engaged_) {
      char text[64];
      const int minutes = steps_ * 10;
      if (steps_ == 0) snprintf(text, sizeof text, "En direct");
      else if (minutes < 60) snprintf(text, sizeof text, "il y a %d min", minutes);
      else if (minutes % 60 == 0) snprintf(text, sizeof text, "il y a %d h", minutes / 60);
      else snprintf(text, sizeof text, "il y a %d h %02d", minutes / 60, minutes % 60);
      std::string line = text;
      if (image.stepsBack != steps_) line += "  ...";  // l'image demandée n'est pas encore arrivée
      lv_obj_t* p = pill(scr, line.c_str(), &font_cupola_16);
      lv_obj_set_style_text_color(p, kAmber, 0);
      lv_obj_align(p, LV_ALIGN_TOP_MID, 0, subtitleY() + 36);
    }
    lv_obj_align(pill(scr, cfg.imageCredit, &font_cupola_16), LV_ALIGN_BOTTOM_MID, 0, -30);
  }

  // Position de la maison dans l'image telle qu'elle a été demandée au serveur.
  bool homePixel(const Config& cfg, const EarthImage& image, int* x, int* y) const {
    if (zoom_ > 0) {
      const BBox box = squareBBox(image.centerLatDeg, image.centerLonDeg, kZoomHeightDeg[zoom_]);
      const double fx = (cfg.home.lonDeg - box.lonMin) / (box.lonMax - box.lonMin);
      const double fy = (box.latMax - cfg.home.latDeg) / (box.latMax - box.latMin);
      *x = static_cast<int>(fx * kScreenSize);
      *y = static_cast<int>(fy * kScreenSize);
      return true;  // peut être hors de l'image : le décalage d'affichage décide de sa visibilité
    }
    // Disque complet : projection orthographique centrée sur le satellite imageur.
    const double lat = cfg.home.latDeg * kDeg;
    const double dLon = (cfg.home.lonDeg - cfg.imageSatLonDeg) * kDeg;
    if (cos(lat) * cos(dLon) <= 0) return false;  // face cachée
    const double half = kScreenSize / 2.0;
    *x = static_cast<int>(half + half * cos(lat) * sin(dLon));
    *y = static_cast<int>(half - half * sin(lat));
    return true;
  }

  int zoom_ = 0;
  bool engaged_ = false;
  int steps_ = 0;
  uint32_t lastActionMs_ = 0;
  uint32_t builtVersion_ = 0;
  int64_t clockMinute_ = -1;
  lv_obj_t* clock_ = nullptr;
  lv_img_dsc_t dsc_{};
};

// ---------------------------------------------------------------- Mon satellite

class SatelliteMode : public Mode {
 public:
  const char* name() const override { return "Mon satellite"; }

  void enter() override {
    lv_obj_t* scr = newScreen();
    const Config& cfg = g_host->config;
    look_ = lookAngles(cfg.home, geoSatEcef(cfg.mtgI2LonDeg));

    lv_obj_align(label(scr, "MON SATELLITE", &font_cupola_16, kGrey), LV_ALIGN_TOP_MID, 0, 62);
    lv_obj_align(label(scr, "MTG-I2", &font_cupola_56, lv_color_white()), LV_ALIGN_TOP_MID, 0, 92);
    lv_obj_align(label(scr, "Meteosat-14", &font_cupola_22, kAmber), LV_ALIGN_TOP_MID, 0, 158);

    char buf[96];
    snprintf(buf, sizeof buf, "Azimut %.0f°   •   Élévation %.0f°", look_.azimuthDeg, look_.elevationDeg);
    lv_obj_align(label(scr, buf, &font_cupola_22, lv_color_white()), LV_ALIGN_TOP_MID, 0, 212);
    snprintf(buf, sizeof buf, "%s km   •   signal %.0f ms", thousands(llround(look_.rangeKm)).c_str(),
             signalDelayMs(look_.rangeKm));
    lv_obj_align(label(scr, buf, &font_cupola_22, lv_color_white()), LV_ALIGN_TOP_MID, 0, 248);

    orbit_ = label(scr, "", &font_cupola_22, kGrey);
    lv_obj_align(orbit_, LV_ALIGN_TOP_MID, 0, 300);
    status_ = label(scr, "", &font_cupola_16, kAmber);
    lv_obj_align(status_, LV_ALIGN_TOP_MID, 0, 372);

    // Repère de direction au bord de l'écran, nord en haut, comme sur l'anneau.
    const double a = look_.azimuthDeg * kDeg;
    const int r = kScreenSize / 2 - 16;
    dot(scr, kScreenSize / 2 + static_cast<int>(r * sin(a)), kScreenSize / 2 - static_cast<int>(r * cos(a)), 16,
        kAmber, lv_color_white());
    lv_obj_align(label(scr, "N", &font_cupola_16, kGrey), LV_ALIGN_TOP_MID, 0, 8);

    lastSecond_ = -1;
    update(0);
  }

  void update(uint32_t nowMs) override {
    const Config& cfg = g_host->config;
    const int64_t now = g_host->nowUnix;
    const Vec3 sun = sunEcef(now);
    const double lit = timeIsValid(now) ? sunlitFraction(geoSatEcef(cfg.mtgI2LonDeg), sun) : 1.0;

    // Anneau : le satellite en ambre (respiration lente, éteint dans l'ombre de la Terre),
    // et le Soleil en doré qui fait le tour en 24 h (au sud à midi solaire).
    ringClear();
    const double breath = 0.75 + 0.25 * sin(nowMs / 1000.0 * 2 * kPi / 4.0);
    const double level = lit * breath;
    ringAdd(look_.azimuthDeg, static_cast<int>(255 * level), static_cast<int>(140 * level), 0, 1.6);
    const double subSolarLon = atan2(sun.y, sun.x) / kDeg;
    if (timeIsValid(now)) ringAdd(180.0 + (cfg.home.lonDeg - subSolarLon), 90, 70, 10, 1.0);

    if (now == lastSecond_) return;
    lastSecond_ = now;
    const double seconds = static_cast<double>(now - cfg.mtgI2LaunchUnix);
    char buf[128];
    if (!timeIsValid(now)) {
      snprintf(buf, sizeof buf, "En attente de l’heure");
    } else if (seconds < 0) {
      snprintf(buf, sizeof buf, "Pas encore lancé");
    } else {
      const double millionsKm = seconds * kGeoSpeedKmS / 1e6;
      snprintf(buf, sizeof buf, "Jour %lld en orbite\n%.1f millions de km parcourus",
               static_cast<long long>(seconds / 86400) + 1, millionsKm);
      for (char* p = buf; *p; p++)
        if (*p == '.') *p = ',';  // virgule décimale
    }
    lv_label_set_text(orbit_, buf);
    lv_label_set_text(status_, !timeIsValid(now) ? ""
                               : lit <= 0.0 ? "Dans l’ombre de la Terre"
                               : lit < 1.0 ? "Entre dans l’ombre de la Terre"
                                           : "En plein soleil");
    lv_obj_align(orbit_, LV_ALIGN_TOP_MID, 0, 300);
    lv_obj_align(status_, LV_ALIGN_TOP_MID, 0, 372);
  }

 private:
  LookAngles look_{};
  lv_obj_t* orbit_ = nullptr;
  lv_obj_t* status_ = nullptr;
  int64_t lastSecond_ = -1;
};

// ---------------------------------------------------------------- ISS

std::string countdown(int64_t seconds) {
  char buf[32];
  if (seconds >= 86400) snprintf(buf, sizeof buf, "%lld j %lld h", (long long)(seconds / 86400), (long long)(seconds % 86400 / 3600));
  else if (seconds >= 3600) snprintf(buf, sizeof buf, "%lld h %02lld", (long long)(seconds / 3600), (long long)(seconds % 3600 / 60));
  else if (seconds >= 60) snprintf(buf, sizeof buf, "%lld min %02lld", (long long)(seconds / 60), (long long)(seconds % 60));
  else snprintf(buf, sizeof buf, "%lld s", (long long)(seconds < 0 ? 0 : seconds));
  return buf;
}

// "aujourd’hui à 18:42", "demain à 06:10", "jeudi à 19:05".
std::string whenFr(int64_t nowUnix, int64_t thenUnix) {
  static const char* days[7] = {"dimanche", "lundi", "mardi", "mercredi", "jeudi", "vendredi", "samedi"};
  time_t a = static_cast<time_t>(nowUnix), b = static_cast<time_t>(thenUnix);
  struct tm ta, tb;
  localtime_r(&a, &ta);
  localtime_r(&b, &tb);
  time_t next = a + 86400;
  struct tm tn;
  localtime_r(&next, &tn);
  const bool today = tb.tm_year == ta.tm_year && tb.tm_yday == ta.tm_yday;
  const bool tomorrow = tb.tm_year == tn.tm_year && tb.tm_yday == tn.tm_yday;
  const char* day = today ? "aujourd’hui" : tomorrow ? "demain" : days[tb.tm_wday];
  char buf[48];
  snprintf(buf, sizeof buf, "%s à %02d:%02d", day, tb.tm_hour, tb.tm_min);
  return buf;
}

class IssMode : public Mode {
 public:
  const char* name() const override { return "ISS"; }

  void enter() override {
    state_ = kNone;
    showCrew_ = false;
    update(0);
  }

  const char* pressHint() const override {
    return g_host->crew.count && state_ != kPassing ? "Appuyer : l’équipage à bord" : nullptr;
  }

  // En dehors d'un passage, un appui montre qui est à bord (si on le sait), un second revient.
  void onClick() override {
    if (state_ == kPassing || g_host->crew.count == 0) return;
    showCrew_ = !showCrew_;
    crewShownMs_ = lv_tick_get();
  }

  void update(uint32_t nowMs) override {
    const IssState& iss = g_host->iss;
    const int64_t now = g_host->nowUnix;
    State wanted = kNoData;
    if (iss.satellite && iss.satellite->valid() && iss.hasPass)
      wanted = (now >= iss.pass.riseUnix && now <= iss.pass.setUnix) ? kPassing : kWaiting;
    if (showCrew_ && (wanted == kPassing || lv_tick_elaps(crewShownMs_) > 15000)) showCrew_ = false;
    if (showCrew_) wanted = kCrew;
    if (wanted != state_ || (wanted != kNoData && iss.pass.riseUnix != builtFor_)) {
      state_ = wanted;
      builtFor_ = iss.pass.riseUnix;
      if (state_ == kNoData) buildNoData();
      else if (state_ == kCrew) buildCrew();
      else if (state_ == kWaiting) buildWaiting();
      else buildPassing();
      lastSecond_ = -1;
    }
    ringClear();
    if (state_ == kWaiting) updateWaiting(nowMs);
    if (state_ == kPassing) updatePassing();
    lastSecond_ = now;
  }

 private:
  enum State { kNone, kNoData, kWaiting, kPassing, kCrew };

  void buildCrew() {
    const Crew& crew = g_host->crew;
    lv_obj_t* scr = newScreen();
    lv_obj_align(label(scr, "À BORD DE L’ISS", &font_cupola_16, kGrey), LV_ALIGN_TOP_MID, 0, 62);
    const int shown = crew.count > 11 ? 11 : crew.count;
    const int step = 28, top = kScreenSize / 2 - shown * step / 2 + 8;
    for (int i = 0; i < shown; i++)
      lv_obj_align(label(scr, crew.names[i], &font_cupola_16, lv_color_white()), LV_ALIGN_TOP_MID, 0, top + i * step);
  }

  void header(lv_obj_t* scr) {
    lv_obj_align(label(scr, "STATION SPATIALE", &font_cupola_16, kGrey), LV_ALIGN_TOP_MID, 0, 62);
  }

  void buildNoData() {
    lv_obj_t* scr = newScreen();
    header(scr);
    lv_obj_align(label(scr, "ISS", &font_cupola_56, lv_color_white()), LV_ALIGN_CENTER, 0, -30);
    lv_obj_align(label(scr, "En attente des données orbitales", &font_cupola_16, kGrey), LV_ALIGN_CENTER, 0, 30);
  }

  void buildWaiting() {
    const Pass& pass = g_host->iss.pass;
    lv_obj_t* scr = newScreen();
    header(scr);
    lv_obj_align(label(scr, "Prochain passage de l’ISS", &font_cupola_22, lv_color_white()), LV_ALIGN_TOP_MID, 0, 104);
    big_ = label(scr, "", &font_cupola_56, lv_color_white());
    when_ = label(scr, "", &font_cupola_22, kAmber);
    char buf[96];
    snprintf(buf, sizeof buf, "Culmine à %.0f° au %s", pass.peakElDeg, cardinalFr(pass.peakAzDeg));
    lv_obj_align(label(scr, buf, &font_cupola_22, lv_color_white()), LV_ALIGN_TOP_MID, 0, 290);
    snprintf(buf, sizeof buf, "Du %s vers le %s", cardinalFr(pass.riseAzDeg), cardinalFr(pass.setAzDeg));
    lv_obj_align(label(scr, buf, &font_cupola_16, kGrey), LV_ALIGN_TOP_MID, 0, 324);
    lv_obj_align(label(scr, pass.visible ? "Visible à l’œil nu" : "Non visible à l’œil nu", &font_cupola_16,
                       pass.visible ? kAmber : kGrey),
                 LV_ALIGN_TOP_MID, 0, 372);
  }

  void updateWaiting(uint32_t nowMs) {
    const Pass& pass = g_host->iss.pass;
    const int64_t now = g_host->nowUnix;
    const int64_t remaining = pass.riseUnix - now;
    if (now != lastSecond_) {
      lv_label_set_text(big_, countdown(remaining).c_str());
      lv_obj_align(big_, LV_ALIGN_TOP_MID, 0, 150);
      lv_label_set_text(when_, whenFr(now, pass.riseUnix).c_str());
      lv_obj_align(when_, LV_ALIGN_TOP_MID, 0, 222);
    }
    // L'anneau se remplit pendant la dernière heure ; il respire quand l'alerte est active.
    const RingGeometry& geo = g_host->config.ring;
    const double fill = remaining >= 3600 ? 0.0 : 1.0 - remaining / 3600.0;
    const bool alert = pass.visible && remaining <= static_cast<int64_t>(g_host->config.issAlertS);
    const double breath = alert ? 0.6 + 0.4 * sin(nowMs / 1000.0 * 2 * kPi / 2.5) : 0.45;
    const int lit = static_cast<int>(fill * geo.ledCount + 0.5);
    for (int i = 0; i < geo.ledCount && i < 24; i++) {
      const bool on = i < lit || (i == 0 && lit == 0);
      const double level = on ? breath * (lit == 0 ? 0.3 : 1.0) : 0.0;
      g_host->ring.rgb[i][0] = static_cast<uint8_t>(120 * level);
      g_host->ring.rgb[i][1] = static_cast<uint8_t>(170 * level);
      g_host->ring.rgb[i][2] = static_cast<uint8_t>(255 * level);
    }
  }

  // Carte du ciel vue de dessus : centre = zénith, bord = horizon, nord en haut, est à droite.
  static lv_point_t skyPoint(const LookAngles& la) {
    const double r = kDomeRadius * (90.0 - fmax(0.0, la.elevationDeg)) / 90.0;
    const double a = la.azimuthDeg * kDeg;
    return {static_cast<lv_coord_t>(kScreenSize / 2 + r * sin(a)), static_cast<lv_coord_t>(kScreenSize / 2 - r * cos(a))};
  }

  void buildPassing() {
    const IssState& iss = g_host->iss;
    lv_obj_t* scr = newScreen();
    for (int elevation : {0, 30, 60}) {
      const int d = 2 * kDomeRadius * (90 - elevation) / 90;
      lv_obj_t* c = dot(scr, kScreenSize / 2, kScreenSize / 2, d, lv_color_black(), lv_color_hex(0x2A3340));
      lv_obj_set_style_bg_opa(c, LV_OPA_TRANSP, 0);
      lv_obj_set_style_border_width(c, 1, 0);
    }
    lv_obj_align(label(scr, "N", &font_cupola_16, kGrey), LV_ALIGN_TOP_MID, 0, 6);
    lv_obj_align(label(scr, "S", &font_cupola_16, kGrey), LV_ALIGN_BOTTOM_MID, 0, -6);
    lv_obj_align(label(scr, "E", &font_cupola_16, kGrey), LV_ALIGN_RIGHT_MID, -8, 0);
    lv_obj_align(label(scr, "O", &font_cupola_16, kGrey), LV_ALIGN_LEFT_MID, 8, 0);

    for (int i = 0; i < kTrackPoints; i++) {
      const double t = iss.pass.riseUnix + (iss.pass.setUnix - iss.pass.riseUnix) * (i / double(kTrackPoints - 1));
      Vec3 p;
      LookAngles la{};
      if (iss.satellite->positionEcef(t, &p)) la = lookAngles(g_host->config.home, p);
      track_[i] = skyPoint(la);
    }
    lv_obj_t* line = lv_line_create(scr);
    lv_line_set_points(line, track_, kTrackPoints);
    lv_obj_set_style_line_color(line, kAmber, 0);
    lv_obj_set_style_line_width(line, 3, 0);
    lv_obj_set_style_line_rounded(line, true, 0);

    marker_ = dot(scr, 0, 0, 18, lv_color_white(), kAmber);
    big_ = pill(scr, "", &font_cupola_30);
    when_ = pill(scr, "", &font_cupola_16);
  }

  void updatePassing() {
    const IssState& iss = g_host->iss;
    const int64_t now = g_host->nowUnix;
    Vec3 p;
    if (!iss.satellite->positionEcef(static_cast<double>(now), &p)) return;
    const LookAngles la = lookAngles(g_host->config.home, p);
    const bool lit = sunlitFraction(p, sunEcef(now)) >= 0.5;

    // Anneau : la LED suit l'azimut, la luminosité suit l'élévation.
    const double level = 0.15 + 0.85 * fmax(0.0, la.elevationDeg) / 90.0;
    ringAdd(la.azimuthDeg, static_cast<int>(255 * level), static_cast<int>(240 * level), static_cast<int>(200 * level), 1.6);

    if (now == lastSecond_) return;
    const lv_point_t pos = skyPoint(la);
    lv_obj_set_pos(marker_, pos.x - 9, pos.y - 9);
    char buf[96];
    snprintf(buf, sizeof buf, "%.0f°  %s", la.elevationDeg, cardinalFr(la.azimuthDeg));
    lv_label_set_text(big_, buf);
    snprintf(buf, sizeof buf, "%s  •  encore %s", lit ? "ISS éclairée" : "ISS dans l’ombre",
             countdown(iss.pass.setUnix - now).c_str());
    lv_label_set_text(when_, buf);
    // Le texte se place à l'opposé de la trajectoire pour ne pas la masquer.
    const int side = pos.y > kScreenSize / 2 ? -1 : 1;
    lv_obj_align(big_, LV_ALIGN_CENTER, 0, side * 96);
    lv_obj_align(when_, LV_ALIGN_CENTER, 0, side * 96 + 44);
  }

  static constexpr int kDomeRadius = 218;
  static constexpr int kTrackPoints = 40;
  State state_ = kNone;
  bool showCrew_ = false;
  uint32_t crewShownMs_ = 0;
  int64_t builtFor_ = 0;
  int64_t lastSecond_ = -1;
  lv_obj_t* big_ = nullptr;
  lv_obj_t* when_ = nullptr;
  lv_obj_t* marker_ = nullptr;
  lv_point_t track_[kTrackPoints];
};

// ---------------------------------------------------------------- Sous l'ISS

// "12,3° N   52,4° O"
std::string positionFr(double latDeg, double lonDeg) {
  char buf[48];
  snprintf(buf, sizeof buf, "%.1f° %c   %.1f° %c", fabs(latDeg), latDeg >= 0 ? 'N' : 'S', fabs(lonDeg),
           lonDeg >= 0 ? 'E' : 'O');
  for (char* p = buf; *p; p++)
    if (*p == '.') *p = ',';  // virgule décimale
  return buf;
}

// "5 déc." (jour UTC)
std::string dayMonthFr(int64_t unixSeconds) {
  time_t t = static_cast<time_t>(unixSeconds);
  struct tm day;
  gmtime_r(&t, &day);
  const std::string full = photoDateFr(static_cast<uint32_t>((day.tm_year + 1900) * 10000 + (day.tm_mon + 1) * 100 + day.tm_mday));
  return full.substr(0, full.rfind(' '));
}

// La Terre à la verticale de la station : image satellite de jour, lumières des villes de nuit.
// La station avance sur l'image, qui est renouvelée toutes les deux minutes.
// Quand un astronaute a photographié la région, un appui montre sa photo ; un second revient.
class UnderMode : public Mode {
 public:
  const char* name() const override { return "Sous l’ISS"; }

  void enter() override {
    g_host->underWanted = true;
    showPhoto_ = false;
    build();
  }
  void exit() override {
    g_host->underWanted = false;
    showPhoto_ = false;
  }

  void onClick() override {
    if (showPhoto_) {
      showPhoto_ = false;
    } else if (hasNear_) {
      showPhoto_ = true;
      photoShownMs_ = lv_tick_get();
      wanted_ = near_;
      g_host->photoRequest = wanted_;
      g_host->photoRequestVersion++;
    }
    build();
  }

  void update(uint32_t) override {
    const int64_t now = g_host->nowUnix;
    Vec3 p;
    const bool known = station(now, &p);
    if (showPhoto_ && lv_tick_elaps(photoShownMs_) > 60000) {  // retour à la carte
      showPhoto_ = false;
      build();
    } else if (g_host->imageVersion != builtVersion_ || known != builtKnown_) {
      build();
    } else if (now != lastSecond_) {
      if (known && now % 5 == 0 && findNearPhoto(p) != builtNear_ && !showPhoto_) build();  // l'invitation apparaît ou disparaît
      else refresh();
    }
    lastSecond_ = now;

    // Anneau : direction de la station vue de la maison, plus vive quand elle est au-dessus de l'horizon.
    ringClear();
    if (!known) return;
    const LookAngles la = lookAngles(g_host->config.home, p);
    const double level = la.elevationDeg > 0 ? 0.4 + 0.6 * la.elevationDeg / 90.0 : 0.12;
    ringAdd(la.azimuthDeg, static_cast<int>(120 * level), static_cast<int>(170 * level), static_cast<int>(255 * level), 1.4);
  }

 private:
  static constexpr int kTrackPoints = 25;
  static constexpr int kTrackHalfS = 8 * 60;
  static constexpr int kCityLabels = 5;

  static bool station(int64_t unixSeconds, Vec3* out) {
    const IssState& iss = g_host->iss;
    return timeIsValid(unixSeconds) && iss.satellite && iss.satellite->valid() &&
           iss.satellite->positionEcef(static_cast<double>(unixSeconds), out);
  }

  // Position de la station dans l'image affichée.
  bool stationPixel(int64_t unixSeconds, int* x, int* y) const {
    Vec3 p;
    if (!station(unixSeconds, &p)) return false;
    double lat, lon;
    subPoint(p, &lat, &lon);
    underPixel(g_host->under.view, kScreenSize, lat, lon, x, y);
    return true;
  }

  // Y a-t-il une photo d'astronaute prise près du point survolé ? La retient dans near_.
  bool findNearPhoto(const Vec3& p) {
    double lat, lon;
    subPoint(p, &lat, &lon);
    const PhotoRef* found = nearestPhoto(g_host->photos, g_host->photoCount, lat, lon);
    hasNear_ = found != nullptr;
    if (found) near_ = *found;
    return hasNear_;
  }

  void showPixels(lv_obj_t* scr, const uint16_t* pixels) {
    dsc_.header.always_zero = 0;
    dsc_.header.cf = LV_IMG_CF_TRUE_COLOR;
    dsc_.header.w = kScreenSize;
    dsc_.header.h = kScreenSize;
    dsc_.data_size = kScreenSize * kScreenSize * 2;
    dsc_.data = reinterpret_cast<const uint8_t*>(pixels);
    lv_obj_t* img = lv_img_create(scr);
    lv_img_cache_invalidate_src(&dsc_);
    lv_img_set_src(img, &dsc_);
    lv_obj_center(img);
  }

  void buildPhoto(lv_obj_t* scr) {
    const PhotoImage& photo = g_host->photo;
    const bool arrived = photo.pixels && !strcmp(photo.ref.id, wanted_.id);
    if (arrived) showPixels(scr, photo.pixels);
    else lv_obj_center(label(scr, g_host->net.online ? "Photo en cours..." : "Hors ligne", &font_cupola_22, kGrey));
    lv_obj_align(pill(scr, wanted_.place[0] ? wanted_.place : "Photo d’astronaute", &font_cupola_22), LV_ALIGN_TOP_MID, 0, 34);
    // Mention demandée par la NASA : le numéro de la photo et sa provenance.
    std::string id = wanted_.id;
    const std::string date = photoDateFr(wanted_.date);
    if (!date.empty()) id += "  •  " + date;
    lv_obj_align(pill(scr, id.c_str(), &font_cupola_16), LV_ALIGN_BOTTOM_MID, 0, -66);
    lv_obj_align(pill(scr, "NASA Johnson Space Center", &font_cupola_16), LV_ALIGN_BOTTOM_MID, 0, -30);
  }

  void build() {
    builtVersion_ = g_host->imageVersion;
    marker_ = position_ = sun_ = nullptr;
    sunEventUnix_ = cityCheckUnix_ = 0;
    lv_obj_t* scr = newScreen();
    const int64_t now = g_host->nowUnix;
    Vec3 p;
    builtKnown_ = station(now, &p);
    if (showPhoto_) {
      buildPhoto(scr);
      return;
    }
    builtNear_ = builtKnown_ && findNearPhoto(p);
    if (!builtKnown_) {
      lv_obj_align(label(scr, "SOUS L’ISS", &font_cupola_16, kGrey), LV_ALIGN_TOP_MID, 0, 62);
      lv_obj_center(label(scr, timeIsValid(now) ? "En attente des données orbitales" : "En attente de l’heure",
                          &font_cupola_16, kGrey));
      return;
    }

    // Une image trop ancienne ne montre plus l'endroit survolé : mieux vaut ne rien afficher.
    const UnderImage& image = g_host->under;
    int x = 0, y = 0;
    hasImage_ = image.pixels && stationPixel(now, &x, &y) && x > -40 && y > -40 && x < kScreenSize + 40 && y < kScreenSize + 40;
    if (hasImage_) {
      showPixels(scr, image.pixels);

      // Trace au sol : d'où vient la station et où elle va.
      for (int i = 0; i < kTrackPoints; i++) {
        int tx = 0, ty = 0;
        stationPixel(now - kTrackHalfS + 2 * kTrackHalfS * i / (kTrackPoints - 1), &tx, &ty);
        track_[i] = {static_cast<lv_coord_t>(tx), static_cast<lv_coord_t>(ty)};
      }
      lv_obj_t* line = lv_line_create(scr);
      lv_line_set_points(line, track_, kTrackPoints);
      lv_obj_set_style_line_color(line, kAmber, 0);
      lv_obj_set_style_line_opa(line, LV_OPA_70, 0);
      lv_obj_set_style_line_width(line, 2, 0);

      // Les grandes villes de l'image, nommées du côté où il reste de la place.
      CityInView cities[kCityLabels];
      const int count = citiesInView(image.view, kScreenSize, kCityLabels, cities);
      for (int i = 0; i < count; i++) {
        dot(scr, cities[i].x, cities[i].y, 8, lv_color_white(), lv_color_black());
        lv_obj_t* name = pill(scr, cities[i].city->name, &font_cupola_16);
        lv_obj_set_style_bg_opa(name, LV_OPA_50, 0);
        lv_obj_set_style_pad_hor(name, 6, 0);
        lv_obj_set_style_pad_ver(name, 1, 0);
        lv_obj_update_layout(name);
        const int width = lv_obj_get_width(name), height = lv_obj_get_height(name);
        lv_obj_set_pos(name, cities[i].x < kScreenSize / 2 ? cities[i].x + 8 : cities[i].x - 8 - width, cities[i].y - height / 2);
      }
      marker_ = dot(scr, 0, 0, 18, lv_color_white(), kAmber);
    } else {
      lv_obj_center(label(scr, g_host->net.online ? "Image en attente..." : "Hors ligne", &font_cupola_22, kGrey));
    }

    lv_obj_align(pill(scr, "Sous l’ISS", &font_cupola_22), LV_ALIGN_TOP_MID, 0, 34);
    position_ = pill(scr, "", &font_cupola_16);
    sun_ = pill(scr, "", &font_cupola_16);
    lv_obj_set_style_text_color(sun_, kAmber, 0);
    lv_obj_set_style_bg_opa(sun_, LV_OPA_80, 0);  // l'ambre se lit mal sur des nuages blancs
    if (builtNear_) {
      lv_obj_align(pill(scr, "Appuyer : photo d’astronaute", &font_cupola_16), LV_ALIGN_BOTTOM_MID, 0, -30);
    } else if (hasImage_) {
      std::string credit = "Lumières nocturnes - NASA";
      if (!image.view.night) credit = "Image NASA du " + dayMonthFr(image.view.dayUnix);
      lv_obj_align(pill(scr, credit.c_str(), &font_cupola_16), LV_ALIGN_BOTTOM_MID, 0, -30);
    }
    refresh();
  }

  // Ce qui change chaque seconde : la station avance, les comptes à rebours défilent.
  void refresh() {
    if (!position_) return;
    const int64_t now = g_host->nowUnix;
    Vec3 p;
    if (!station(now, &p)) return;
    double lat, lon;
    subPoint(p, &lat, &lon);
    // Deuxième ligne : la grande ville survolée ou qui approche, sinon les coordonnées.
    if (now >= cityCheckUnix_) {
      hasCity_ = nextCityOnTrack(*g_host->iss.satellite, now, &city_);
      cityArrivalUnix_ = now + city_.seconds;
      // Pendant un survol, on regarde régulièrement si la station s'est éloignée.
      cityCheckUnix_ = hasCity_ && city_.seconds > 0 ? cityArrivalUnix_ : now + 30;
    }
    std::string second = positionFr(lat, lon);
    if (hasCity_ && now < cityArrivalUnix_) second = std::string(city_.city->name) + " dans " + countdown(cityArrivalUnix_ - now);
    else if (hasCity_) second = std::string("Survol : ") + city_.city->name;
    lv_label_set_text(position_, second.c_str());
    lv_obj_align(position_, LV_ALIGN_TOP_MID, 0, 82);
    int x = 0, y = 0;
    if (marker_ && stationPixel(now, &x, &y)) {
      if (x < -40 || y < -40 || x > kScreenSize + 40 || y > kScreenSize + 40) {
        build();  // la station a quitté l'image sans qu'une nouvelle arrive
        return;
      }
      lv_obj_set_pos(marker_, x - 9, y - 9);
    }

    if (now >= sunEventUnix_) {
      int seconds = 0;
      hasSunEvent_ = nextGroundSunEvent(*g_host->iss.satellite, now, &seconds, &sunrise_);
      sunEventUnix_ = hasSunEvent_ ? now + seconds : now + 600;
    }
    if (hasSunEvent_) {
      const std::string text = std::string(sunrise_ ? "Lever" : "Coucher") + " de soleil dans " + countdown(sunEventUnix_ - now);
      lv_label_set_text(sun_, text.c_str());
      lv_obj_clear_flag(sun_, LV_OBJ_FLAG_HIDDEN);
      lv_obj_align(sun_, LV_ALIGN_BOTTOM_MID, 0, hasImage_ || builtNear_ ? -66 : -60);
    } else {
      lv_obj_add_flag(sun_, LV_OBJ_FLAG_HIDDEN);
    }
  }

  uint32_t builtVersion_ = 0;
  bool builtKnown_ = false, hasImage_ = false, builtNear_ = false;
  bool showPhoto_ = false, hasNear_ = false;
  uint32_t photoShownMs_ = 0;
  PhotoRef near_, wanted_;
  int64_t lastSecond_ = -1;
  int64_t sunEventUnix_ = 0;
  bool hasSunEvent_ = false, sunrise_ = false;
  int64_t cityCheckUnix_ = 0, cityArrivalUnix_ = 0;
  bool hasCity_ = false;
  CityAhead city_;
  lv_obj_t* marker_ = nullptr;
  lv_obj_t* position_ = nullptr;
  lv_obj_t* sun_ = nullptr;
  lv_point_t track_[kTrackPoints];
  lv_img_dsc_t dsc_{};
};

// ---------------------------------------------------------------- Configuration Wi-Fi

class WifiSetupMode : public Mode {
 public:
  const char* name() const override { return "Wi-Fi"; }
  void enter() override {
    lv_obj_t* scr = newScreen();
    const NetStatus& net = g_host->net;
    lv_obj_align(label(scr, "Bonjour !", &font_cupola_30, lv_color_white()), LV_ALIGN_TOP_MID, 0, 44);
    lv_obj_align(label(scr, "Scanne ce code pour me\nconnecter au Wi-Fi", &font_cupola_16, kGrey), LV_ALIGN_TOP_MID, 0, 84);

    // Code « rejoindre un réseau Wi-Fi » : le téléphone se connecte au réseau de réglage (le code
    // porte aussi le mot de passe), puis la page de configuration s'ouvre toute seule.
    const std::string payload = wifiQrText(net.apName, net.apPassword);
    lv_obj_t* qr = lv_qrcode_create(scr, 170, lv_color_black(), lv_color_white());
    lv_qrcode_update(qr, payload.c_str(), payload.size());
    lv_obj_set_style_border_color(qr, lv_color_white(), 0);
    lv_obj_set_style_border_width(qr, 8, 0);
    lv_obj_align(qr, LV_ALIGN_CENTER, 0, -4);

    // Pour qui ne peut pas scanner : le mot de passe est à taper tel quel, tirets compris.
    const std::string byHand = std::string("ou rejoins le réseau ") + net.apName + "\navec le mot de passe";
    lv_obj_align(label(scr, byHand.c_str(), &font_cupola_16, kGrey), LV_ALIGN_BOTTOM_MID, 0, -88);
    lv_obj_align(label(scr, net.apPassword, &font_cupola_22, kAmber), LV_ALIGN_BOTTOM_MID, 0, -54);
  }
  void update(uint32_t nowMs) override {
    // Un point bleu fait lentement le tour de l'anneau.
    ringClear();
    ringAdd(fmod(nowMs / 1000.0 * 45.0, 360.0), 40, 90, 255, 2.0);
  }
};

// ---------------------------------------------------------------- Mise à jour en cours

class UpdatingMode : public Mode {
 public:
  const char* name() const override { return "Mise à jour"; }
  void enter() override {
    lv_obj_t* scr = newScreen();
    lv_obj_align(label(scr, "Mise à jour", &font_cupola_30, lv_color_white()), LV_ALIGN_CENTER, 0, -30);
    lv_obj_align(label(scr, "Ne pas débrancher\nRedémarrage automatique", &font_cupola_16, kGrey), LV_ALIGN_CENTER, 0, 30);
  }
  void update(uint32_t nowMs) override {
    ringClear();
    ringAdd(fmod(nowMs / 1000.0 * 120.0, 360.0), 255, 140, 0, 3.0);
  }
};

// ---------------------------------------------------------------- Veilleuse

bool g_nightlightOn = false;

// Anneau chaud et doux, écran presque éteint, extinction automatique. Lancée depuis le menu.
class NightlightMode : public Mode {
 public:
  const char* name() const override { return "Veilleuse"; }

  void enter() override {
    startMs_ = lv_tick_get();
    durationS_ = g_host->config.nightlightMinutes * 60;
    g_host->nightlight = true;
    shownMinutes_ = -1;
    lv_obj_t* scr = newScreen();
    lv_obj_align(label(scr, "Veilleuse", &font_cupola_22, lv_color_hex(0x5A4630)), LV_ALIGN_CENTER, 0, -16);
    remaining_ = label(scr, "", &font_cupola_16, lv_color_hex(0x4A3B2A));
  }
  void exit() override {
    g_host->nightlight = false;
    g_nightlightOn = false;
  }

  // La couronne allonge ou raccourcit la durée par pas de 5 minutes ; un appui éteint.
  bool onEncoder(int delta) override {
    const int elapsed = static_cast<int>(lv_tick_elaps(startMs_) / 1000);
    int wanted = durationS_ + delta * 300;
    if (wanted < elapsed + 300) wanted = elapsed + 300;
    if (wanted > elapsed + 180 * 60) wanted = elapsed + 180 * 60;
    durationS_ = wanted;
    return true;
  }
  void onClick() override { g_nightlightOn = false; }

  void update(uint32_t nowMs) override {
    const int left = durationS_ - static_cast<int>(lv_tick_elaps(startMs_) / 1000);
    if (left <= 0) {
      g_nightlightOn = false;
      ringClear();
      return;
    }
    const int minutes = (left + 59) / 60;
    if (minutes != shownMinutes_) {
      shownMinutes_ = minutes;
      char text[48];
      snprintf(text, sizeof text, "Extinction dans %d min", minutes);
      lv_label_set_text(remaining_, text);
      lv_obj_align(remaining_, LV_ALIGN_CENTER, 0, 22);
    }
    // Lumière chaude qui respire très lentement, et qui s'éteint en douceur la dernière minute.
    double level = 0.55 + 0.08 * sin(nowMs / 1000.0 * 2 * kPi / 8.0);
    if (left < 60) level *= left / 60.0;
    for (int i = 0; i < 24; i++) {
      g_host->ring.rgb[i][0] = static_cast<uint8_t>(255 * level);
      g_host->ring.rgb[i][1] = static_cast<uint8_t>(110 * level);
      g_host->ring.rgb[i][2] = static_cast<uint8_t>(25 * level);
    }
  }

 private:
  uint32_t startMs_ = 0;
  int durationS_ = 0;
  int shownMinutes_ = -1;
  lv_obj_t* remaining_ = nullptr;
};

// ---------------------------------------------------------------- Menu rapide

bool g_menuOpen = false;

class MenuMode : public Mode {
 public:
  const char* name() const override { return "Menu"; }

  void enter() override {
    page_ = kMain;
    selected_ = 0;
    editing_ = false;
    touch();
    build();
  }
  void exit() override {
    if (editing_) g_host->requests.saveConfig = true;
    editing_ = false;
  }

  bool onEncoder(int delta) override {
    touch();
    if (editing_) {
      int level = g_host->config.screenBrightness + delta * 13;  // pas d'environ 5 %
      g_host->config.screenBrightness = static_cast<uint8_t>(level < 10 ? 10 : level > 255 ? 255 : level);
    } else if (page_ != kInfo) {
      const int count = page_ == kMain ? kItemCount : 2;
      selected_ = selected_ + delta < 0 ? 0 : selected_ + delta >= count ? count - 1 : selected_ + delta;
    }
    build();
    return true;
  }

  void onClick() override {
    touch();
    if (page_ == kInfo) {
      page_ = kMain;
    } else if (page_ == kWifiConfirm) {
      if (selected_ == 1) {
        g_host->requests.wifiPortal = true;
        g_menuOpen = false;
        return;
      }
      page_ = kMain;
      selected_ = kWifi;
    } else if (selected_ == kBrightness) {
      if (editing_) g_host->requests.saveConfig = true;
      editing_ = !editing_;
    } else if (selected_ == kSleep) {
      g_host->requests.sleepNow = true;
      g_menuOpen = false;
      return;
    } else if (selected_ == kNightlight) {
      g_nightlightOn = true;
      g_menuOpen = false;
      return;
    } else if (selected_ == kNetwork) {
      page_ = kInfo;
    } else if (selected_ == kWifi) {
      page_ = kWifiConfirm;
      selected_ = 0;
    } else {
      g_menuOpen = false;
      return;
    }
    build();
  }

  void update(uint32_t) override {
    ringClear();
    if (lv_tick_elaps(lastActionMs_) > 20000) g_menuOpen = false;  // se referme tout seul
  }

 private:
  enum Page { kMain, kInfo, kWifiConfirm };
  enum Item { kBrightness, kSleep, kNightlight, kNetwork, kWifi, kClose, kItemCount };

  void touch() { lastActionMs_ = lv_tick_get(); }

  void list(lv_obj_t* scr, const char* const* texts, int count) {
    const int step = 44, top = kScreenSize / 2 - (count - 1) * step / 2 + 14;
    for (int i = 0; i < count; i++) {
      const bool current = i == selected_;
      lv_obj_t* l = label(scr, texts[i], current ? &font_cupola_22 : &font_cupola_16,
                          current ? (editing_ ? kAmber : lv_color_white()) : kGrey);
      lv_obj_align(l, LV_ALIGN_TOP_MID, 0, top + i * step - (current ? 14 : 10));
    }
  }

  void build() {
    lv_obj_t* scr = newScreen();
    if (page_ == kInfo) {
      const NetStatus& net = g_host->net;
      lv_obj_align(label(scr, "RÉSEAU", &font_cupola_16, kGrey), LV_ALIGN_TOP_MID, 0, 70);
      char buf[160];
      if (net.online) snprintf(buf, sizeof buf, "%s\n%s\nhttp://cupola.local", net.ssid, net.ip);
      else snprintf(buf, sizeof buf, "Hors ligne");
      lv_obj_align(label(scr, buf, &font_cupola_22, lv_color_white()), LV_ALIGN_CENTER, 0, -36);
      // Identifiants de la page locale : seul quelqu'un qui a l'objet sous les yeux peut les lire.
      snprintf(buf, sizeof buf, "Identifiant  cupola\nMot de passe  %s", net.accessCode);
      lv_obj_align(label(scr, buf, &font_cupola_16, kAmber), LV_ALIGN_CENTER, 0, 62);
      snprintf(buf, sizeof buf, "Version %s", g_host->version);
      lv_obj_align(label(scr, buf, &font_cupola_16, kGrey), LV_ALIGN_BOTTOM_MID, 0, -62);
      return;
    }
    if (page_ == kWifiConfirm) {
      lv_obj_align(label(scr, "Changer de Wi-Fi ?", &font_cupola_22, lv_color_white()), LV_ALIGN_TOP_MID, 0, 110);
      static const char* const choices[2] = {"Annuler", "Oui, reconfigurer"};
      list(scr, choices, 2);
      return;
    }
    lv_obj_align(label(scr, "MENU", &font_cupola_16, kGrey), LV_ALIGN_TOP_MID, 0, 62);
    char brightness[40];
    snprintf(brightness, sizeof brightness, "Luminosité  %d %%", (g_host->config.screenBrightness * 100 + 127) / 255);
    const char* const items[kItemCount] = {brightness,       "Mettre en veille", "Veilleuse",
                                           "Réseau",         "Changer de Wi-Fi", "Fermer"};
    list(scr, items, kItemCount);
    if (editing_)
      lv_obj_align(label(scr, "Tourner pour régler, appuyer pour valider", &font_cupola_16, kAmber), LV_ALIGN_BOTTOM_MID, 0, -70);
  }

  Page page_ = kMain;
  int selected_ = 0;
  bool editing_ = false;
  uint32_t lastActionMs_ = 0;
};

// ---------------------------------------------------------------- Carte du ciel

// Zénith au centre, horizon au bord, nord en haut. L'est est à droite par défaut, pour rester
// cohérent avec l'anneau et l'écran ISS (réglage skyEastLeft pour une carte classique).
// Les étoiles sont dessinées directement dans un tampon.
class SkyMode : public Mode {
 public:
  const char* name() const override { return "Carte du ciel"; }

  void enter() override {
    if (!pixels_)
      pixels_ = static_cast<lv_color_t*>(g_host->allocLarge(kScreenSize * kScreenSize * sizeof(lv_color_t)));
    build();
  }
  const char* pressHint() const override {
    return showLines_ ? "Appuyer : masquer les constellations" : "Appuyer : montrer les constellations";
  }
  void onClick() override {
    showLines_ = !showLines_;
    build();
  }
  void update(uint32_t) override {
    const int64_t now = g_host->nowUnix;
    if (now / 60 != builtMinute_) build();  // le ciel tourne d'un quart de degré par minute
    else if (now != lastSecond_) placeIss();
    lastSecond_ = now;

    ringClear();
    if (!timeIsValid(now)) return;
    const Config& cfg = g_host->config;
    const Horizontal moon = bodyHorizontal(Body::Moon, cfg.home, now), sun = bodyHorizontal(Body::Sun, cfg.home, now);
    if (moon.altitudeDeg > 0) ringAdd(moon.azimuthDeg, 110, 110, 125, 1.4);
    if (sun.altitudeDeg > 0) ringAdd(sun.azimuthDeg, 120, 90, 15, 1.4);
    ringAdd(lookAngles(cfg.home, geoSatEcef(cfg.mtgI2LonDeg)).azimuthDeg, 110, 60, 0, 1.2);
  }

 private:
  static constexpr int kRadius = 226;
  static constexpr int kCenter = kScreenSize / 2;

  static void place(double azimuthDeg, double altitudeDeg, float* x, float* y) {
    const double r = kRadius * (90.0 - altitudeDeg) / 90.0, a = azimuthDeg * kDeg;
    *x = static_cast<float>(kCenter + (g_host->config.skyEastLeft ? -r : r) * sin(a));
    *y = static_cast<float>(kCenter - r * cos(a));
  }

  void addPixel(int x, int y, int r, int g, int b) {
    if (x < 0 || y < 0 || x >= kScreenSize || y >= kScreenSize) return;
    lv_color_t& px = pixels_[y * kScreenSize + x];
    const uint32_t c = lv_color_to32(px);
    const int nr = ((c >> 16) & 255) + r, ng = ((c >> 8) & 255) + g, nb = (c & 255) + b;
    px = lv_color_make(nr > 255 ? 255 : nr, ng > 255 ? 255 : ng, nb > 255 ? 255 : nb);
  }

  // Disque aux bords adoucis, ajouté à ce qui est déjà dessiné.
  void disc(float cx, float cy, float radius, int r, int g, int b) {
    const int reach = static_cast<int>(radius + 1.5f);
    for (int y = static_cast<int>(cy) - reach; y <= static_cast<int>(cy) + reach; y++)
      for (int x = static_cast<int>(cx) - reach; x <= static_cast<int>(cx) + reach; x++) {
        const float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
        float cover = radius + 0.5f - sqrtf(dx * dx + dy * dy);
        if (cover <= 0) continue;
        if (cover > 1) cover = 1;
        addPixel(x, y, static_cast<int>(r * cover), static_cast<int>(g * cover), static_cast<int>(b * cover));
      }
  }

  void segment(float x0, float y0, float x1, float y1) {
    const float dx = x1 - x0, dy = y1 - y0;
    const int steps = static_cast<int>(fmaxf(fabsf(dx), fabsf(dy))) + 1;
    for (int i = 0; i <= steps; i++)
      addPixel(static_cast<int>(x0 + dx * i / steps), static_cast<int>(y0 + dy * i / steps), 22, 34, 58);
  }

  void drawSky(const SkyProjector& projector) {
    for (int y = 0; y < kScreenSize; y++)
      for (int x = 0; x < kScreenSize; x++) {
        const int dx = x - kCenter, dy = y - kCenter, d2 = dx * dx + dy * dy;
        pixels_[y * kScreenSize + x] = d2 <= kRadius * kRadius ? lv_color_make(3, 5, 12) : lv_color_black();
      }
    for (int i = 0; i < 720; i++) {  // cercle de l'horizon
      const float a = i * 3.14159265f / 360.0f;
      addPixel(static_cast<int>(kCenter + kRadius * cosf(a)), static_cast<int>(kCenter + kRadius * sinf(a)), 46, 56, 76);
    }

    if (showLines_) {
      for (int word = 0; word < kSkyLineWords;) {
        const int points = kSkyLines[word++];
        bool havePrevious = false;
        float px = 0, py = 0;
        for (int k = 0; k < points; k++, word += 2) {
          float az, alt, x, y;
          const bool up = projector.project(skyRaRad(kSkyLines[word]), skyDecRad(static_cast<int16_t>(kSkyLines[word + 1])), &az, &alt);
          if (up) {
            place(az / kDeg, alt / kDeg, &x, &y);
            if (havePrevious) segment(px, py, x, y);
            px = x;
            py = y;
          }
          havePrevious = up;
        }
      }
    }

    for (int i = 0; i < kSkyStarCount; i++) {
      const SkyStar& star = kSkyStars[i];
      float az, alt, x, y;
      if (!projector.project(skyRaRad(star.ra), skyDecRad(star.dec), &az, &alt)) continue;
      place(az / kDeg, alt / kDeg, &x, &y);
      const float mag = skyMagnitude(star.mag);
      const float radius = mag < 0 ? 2.6f : mag < 1 ? 2.2f : mag < 2 ? 1.8f : mag < 3 ? 1.3f : mag < 4 ? 0.9f : 0.6f;
      float level = 1.15f - 0.16f * mag;
      level = level > 1 ? 1 : level < 0.3f ? 0.3f : level;
      const float bv = star.bv / 100.0f - 0.5f;  // couleur : bleutée, blanche, jaune ou orangée
      const int r = bv < 0 ? 190 : 255, g = bv < 0 ? 210 : bv < 0.6f ? 255 : bv < 1.1f ? 238 : 205;
      const int b = bv < 0.6f ? 255 : bv < 1.1f ? 205 : 160;
      disc(x, y, radius, static_cast<int>(r * level), static_cast<int>(g * level), static_cast<int>(b * level));
    }
  }

  void tag(lv_obj_t* scr, float x, float y, const char* text, lv_color_t color) {
    lv_obj_t* l = label(scr, text, &font_cupola_16, color);
    lv_obj_set_pos(l, static_cast<int>(x) + 9, static_cast<int>(y) - 9);
  }

  void build() {
    const Config& cfg = g_host->config;
    const int64_t now = g_host->nowUnix;
    builtMinute_ = now / 60;
    issDot_ = issTag_ = nullptr;
    lv_obj_t* scr = newScreen();
    if (!pixels_ || !timeIsValid(now)) {
      lv_obj_center(label(scr, pixels_ ? "En attente de l’heure" : "Mémoire insuffisante", &font_cupola_22, kGrey));
      return;
    }
    drawSky(SkyProjector(cfg.home, now));

    struct Look { Body body; float radius; int r, g, b; };
    static const Look looks[kBodyCount] = {
        {Body::Sun, 7, 255, 205, 70},      {Body::Moon, 6, 225, 225, 232},  {Body::Mercury, 2.6f, 200, 200, 200},
        {Body::Venus, 3.2f, 255, 250, 230}, {Body::Mars, 2.8f, 255, 130, 95}, {Body::Jupiter, 3.2f, 255, 225, 180},
        {Body::Saturn, 2.8f, 240, 215, 150}};
    float x, y;
    struct Tag { float x, y; char text[20]; } tags[kBodyCount];
    int tagCount = 0;
    for (const Look& look : looks) {
      const Horizontal h = bodyHorizontal(look.body, cfg.home, now);
      if (h.altitudeDeg <= 0) continue;
      place(h.azimuthDeg, h.altitudeDeg, &x, &y);
      disc(x, y, look.radius, look.r, look.g, look.b);
      Tag& t = tags[tagCount++];
      t.x = x;
      t.y = y;
      if (look.body == Body::Moon)
        snprintf(t.text, sizeof t.text, "Lune %.0f %%", moonIlluminatedFraction(now) * 100.0);
      else
        snprintf(t.text, sizeof t.text, "%s", bodyNameFr(look.body));
    }

    dsc_.header.always_zero = 0;
    dsc_.header.cf = LV_IMG_CF_TRUE_COLOR;
    dsc_.header.w = kScreenSize;
    dsc_.header.h = kScreenSize;
    dsc_.data_size = kScreenSize * kScreenSize * sizeof(lv_color_t);
    dsc_.data = reinterpret_cast<const uint8_t*>(pixels_);
    lv_obj_t* img = lv_img_create(scr);
    lv_img_cache_invalidate_src(&dsc_);
    lv_img_set_src(img, &dsc_);
    lv_obj_center(img);

    for (int i = 0; i < tagCount; i++) tag(scr, tags[i].x, tags[i].y, tags[i].text, lv_color_white());

    // MTG-I2, fixe dans le ciel.
    const LookAngles mtg = lookAngles(cfg.home, geoSatEcef(cfg.mtgI2LonDeg));
    place(mtg.azimuthDeg, mtg.elevationDeg, &x, &y);
    lv_obj_t* ring = dot(scr, static_cast<int>(x), static_cast<int>(y), 14, lv_color_black(), kAmber);
    lv_obj_set_style_bg_opa(ring, LV_OPA_TRANSP, 0);
    tag(scr, x, y, "MTG-I2", kAmber);

    issDot_ = dot(scr, 0, 0, 10, lv_color_white(), lv_color_white());
    issTag_ = label(scr, "ISS", &font_cupola_16, lv_color_white());
    placeIss();

    lv_obj_align(label(scr, "N", &font_cupola_16, kGrey), LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_align(label(scr, "S", &font_cupola_16, kGrey), LV_ALIGN_BOTTOM_MID, 0, 0);
    const bool eastLeft = cfg.skyEastLeft;
    lv_obj_align(label(scr, eastLeft ? "E" : "O", &font_cupola_16, kGrey), LV_ALIGN_LEFT_MID, 2, 0);
    lv_obj_align(label(scr, eastLeft ? "O" : "E", &font_cupola_16, kGrey), LV_ALIGN_RIGHT_MID, -2, 0);
    lv_obj_align(pill(scr, localTime(now, "%H:%M").c_str(), &font_cupola_16), LV_ALIGN_BOTTOM_MID, 0, -30);
  }

  void placeIss() {
    if (!issDot_) return;
    const IssState& iss = g_host->iss;
    Vec3 p;
    bool up = false;
    if (iss.satellite && iss.satellite->valid() && iss.satellite->positionEcef(static_cast<double>(g_host->nowUnix), &p)) {
      const LookAngles la = lookAngles(g_host->config.home, p);
      if (la.elevationDeg > 0) {
        float x, y;
        place(la.azimuthDeg, la.elevationDeg, &x, &y);
        lv_obj_set_pos(issDot_, static_cast<int>(x) - 5, static_cast<int>(y) - 5);
        lv_obj_set_pos(issTag_, static_cast<int>(x) + 9, static_cast<int>(y) - 9);
        up = true;
      }
    }
    if (up) {
      lv_obj_clear_flag(issDot_, LV_OBJ_FLAG_HIDDEN);
      lv_obj_clear_flag(issTag_, LV_OBJ_FLAG_HIDDEN);
    } else {
      lv_obj_add_flag(issDot_, LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(issTag_, LV_OBJ_FLAG_HIDDEN);
    }
  }

  lv_color_t* pixels_ = nullptr;
  lv_img_dsc_t dsc_{};
  bool showLines_ = true;
  int64_t builtMinute_ = -1, lastSecond_ = -1;
  lv_obj_t* issDot_ = nullptr;
  lv_obj_t* issTag_ = nullptr;
};

// ---------------------------------------------------------------- Onglets en direct

// Un onglet d'images scientifiques (canaux MTG, Soleil, Terres). Un appui sur la couronne ou sur
// l'écran prend le mode en main : la couronne choisit alors la vue, dans un sens ou dans l'autre,
// et un nouvel appui termine. La plateforme télécharge la vue demandée.
class FeedMode : public Mode {
 public:
  explicit FeedMode(int feedIndex) : feed_(feedIndex) {}
  const char* name() const override { return feed(feed_).name; }

  void enter() override {
    engaged_ = false;
    request();
    build();
  }
  void exit() override {
    g_host->feedRequest.feed = -1;  // plus rien à télécharger pour ces onglets
    g_host->feedRequest.version++;
    if (engaged_) setControl(nullptr);
    engaged_ = false;
  }

  const char* pressHint() const override { return "Appuyer : choisir la vue"; }

  void onClick() override {
    engaged_ = !engaged_;
    setControl(engaged_ ? "Tourner : changer de vue  •  Appuyer : terminer" : nullptr);
    lastActionMs_ = lv_tick_get();
  }
  bool onBack() override {
    if (!engaged_) return false;
    onClick();
    return true;
  }
  bool onEncoder(int delta) override {
    if (!engaged_) return false;
    const int count = feed(feed_).count;
    view_ = ((view_ + delta) % count + count) % count;
    lastActionMs_ = lv_tick_get();
    request();
    build();
    return true;
  }

  void update(uint32_t nowMs) override {
    if (engaged_ && lv_tick_elaps(lastActionMs_) > kControlIdleMs) onClick();  // rend la main
    const uint32_t version = shared() ? g_host->imageVersion : g_host->feedVersion;
    if (version != builtVersion_ || g_host->net.online != builtOnline_) build();
    drawRing(nowMs);
  }

 private:
  const FeedView& view() const { return feed(feed_).views[view_]; }
  bool shared() const { return view().source == FeedSource::SharedDisk; }

  void request() {
    FeedRequest& r = g_host->feedRequest;
    r.feed = feed_;
    r.view = view_;
    r.version++;
    changedMs_ = lv_tick_get();
  }

  void build() {
    const FeedView& v = view();
    const FeedImage& got = g_host->feedImage;
    builtVersion_ = shared() ? g_host->imageVersion : g_host->feedVersion;
    builtOnline_ = g_host->net.online;
    lv_obj_t* scr = newScreen();

    const bool mine = got.feed == feed_ && got.view == view_;
    const uint16_t* pixels = shared() ? g_host->images[0].pixels : mine ? got.pixels : nullptr;
    const int64_t imageTime = shared() ? g_host->images[0].timeUnix : mine ? got.timeUnix : 0;
    hasImage_ = pixels != nullptr;

    if (pixels) {
      dsc_.header.always_zero = 0;
      dsc_.header.cf = LV_IMG_CF_TRUE_COLOR;
      dsc_.header.w = kScreenSize;
      dsc_.header.h = kScreenSize;
      dsc_.data_size = kScreenSize * kScreenSize * 2;
      dsc_.data = reinterpret_cast<const uint8_t*>(pixels);
      lv_obj_t* img = lv_img_create(scr);
      lv_img_cache_invalidate_src(&dsc_);
      lv_img_set_src(img, &dsc_);
      lv_obj_center(img);

      // Repère de la maison sur les vues de l'Europe et de l'Afrique.
      const bool map = v.source == FeedSource::WmsBox || v.source == FeedSource::WmsLightning;
      int x = 0, y = 0;
      const Config& cfg = g_host->config;
      // Un canal fait de lumière visible est noir la nuit : on le dit plutôt que de laisser un écran vide.
      const bool night = v.dayOnly && timeIsValid(imageTime) && bodyHorizontal(Body::Sun, cfg.home, imageTime).altitudeDeg < 0;
      if (night) lv_obj_center(label(scr, "Nuit sur l’Europe\nCanal visible de jour seulement", &font_cupola_22, kGrey));
      if (!night && map && latLonToPixel(feedBBox(cfg, v), kScreenSize, cfg.home.latDeg, cfg.home.lonDeg, &x, &y) && y > 80) {
        dot(scr, x, y, 18, lv_color_white(), lv_color_white());
        lv_obj_set_style_bg_opa(lv_obj_get_child(scr, -1), LV_OPA_30, 0);
        dot(scr, x, y, 8, kAmber, lv_color_white());
      }
    } else {
      const char* state = mine && got.failed ? "Image indisponible" : g_host->net.online ? "Chargement..." : "Hors ligne";
      lv_obj_center(label(scr, state, &font_cupola_22, kGrey));
    }

    lv_obj_align(pill(scr, v.label, &font_cupola_22), LV_ALIGN_TOP_MID, 0, 34);
    if (pixels && timeIsValid(imageTime)) {
      // L'heure seule pour une image du jour ; la date en plus pour une image plus ancienne (DSCOVR).
      const bool old = g_host->nowUnix - imageTime > 18 * 3600;
      static const char* months[12] = {"janv.", "févr.", "mars", "avr.", "mai", "juin",
                                       "juil.", "août", "sept.", "oct.", "nov.", "déc."};
      time_t t = static_cast<time_t>(imageTime);
      struct tm tmv;
      localtime_r(&t, &tmv);
      char when[40];
      if (old) snprintf(when, sizeof when, "%d %s  •  %02d:%02d", tmv.tm_mday, months[tmv.tm_mon], tmv.tm_hour, tmv.tm_min);
      else snprintf(when, sizeof when, "%02d:%02d", tmv.tm_hour, tmv.tm_min);
      lv_obj_align(pill(scr, when, &font_cupola_16), LV_ALIGN_TOP_MID, 0, 82);
    }

    // Une pastille par vue, celle affichée en ambre.
    const int count = feed(feed_).count, step = 16;
    for (int i = 0; i < count; i++) {
      const int x = kScreenSize / 2 + (2 * i - (count - 1)) * step / 2;
      lv_obj_t* d = dot(scr, x, kScreenSize - 78, 8, i == view_ ? kAmber : lv_color_white(), lv_color_black());
      lv_obj_set_style_border_width(d, 1, 0);
      if (i != view_) lv_obj_set_style_bg_opa(d, LV_OPA_50, 0);
    }
    lv_obj_align(pill(scr, v.credit, &font_cupola_16), LV_ALIGN_BOTTOM_MID, 0, -30);
    // L'image affichée est l'ancienne : la nouvelle la remplacera dès son arrivée.
    if (pixels && !shared() && mine && got.updating) {
      lv_obj_t* p = pill(scr, "Mise à jour...", &font_cupola_16);
      lv_obj_set_style_text_color(p, kAmber, 0);
      lv_obj_align(p, LV_ALIGN_TOP_MID, 0, 120);
    }
  }

  void drawRing(uint32_t nowMs) {
    ringClear();
    const FeedView& v = view();
    const Config& cfg = g_host->config;
    const int64_t now = g_host->nowUnix;
    const int leds = cfg.ring.ledCount > 24 ? 24 : cfg.ring.ledCount;

    // Pendant la prise en main, et deux secondes après un changement, l'anneau montre quelle vue
    // est choisie : il est découpé en autant d'arcs qu'il y a de vues, et l'arc de la vue est allumé.
    if (engaged_ || lv_tick_elaps(changedMs_) < 2000) {
      const int count = feed(feed_).count;
      for (int i = 0; i < leds; i++) {
        const int arc = i * count / leds;
        const bool edge = i > 0 && (i - 1) * count / leds != arc;  // un creux sépare les arcs
        const double level = arc != view_ ? 0.04 : edge ? 0.2 : 0.7;
        uint8_t* px = g_host->ring.rgb[i];
        px[0] = static_cast<uint8_t>(v.r * level);
        px[1] = static_cast<uint8_t>(v.g * level);
        px[2] = static_cast<uint8_t>(v.b * level);
      }
      return;
    }

    const Horizontal sun = timeIsValid(now) ? bodyHorizontal(Body::Sun, cfg.home, now) : Horizontal{0, -90};
    if (feed_ == kFeedChannels) {
      const FeedImage& got = g_host->feedImage;
      if (v.source == FeedSource::WmsLightning) {
        // Les LED scintillent dans la direction réelle des orages, d'autant plus souvent que le
        // secteur est actif. L'état n'est retiré que toutes les 60 ms pour un scintillement lisible.
        if (!hasImage_ || got.feed != feed_ || got.view != view_) return;
        if (nowMs - flickerMs_ >= 60) {
          flickerMs_ = nowMs;
          for (int i = 0; i < 24; i++) {
            const int activity = got.bearings[i];
            const bool flash = activity && rand() % 255 < 12 + activity / 3;
            flicker_[i] = flash ? static_cast<uint8_t>(90 + rand() % 166) : activity ? 10 : 0;
          }
        }
        for (int i = 0; i < 24; i++) ringAdd(i * 15.0, flicker_[i] * 230 / 255, flicker_[i] * 215 / 255, flicker_[i], 1.0);
      } else if (sun.altitudeDeg > -6) {
        ringAdd(sun.azimuthDeg, 120, 90, 15, 1.4);  // le Soleil qui éclaire la scène, comme sur la carte du ciel
      }
    } else if (feed_ == kFeedSun) {
      // L'anneau respire dans la couleur de la longueur d'onde ; une LED blanche montre où est le Soleil.
      const double breath = 0.16 + 0.10 * sin(nowMs / 1000.0 * 2 * kPi / 8.0);
      for (int i = 0; i < leds; i++) {
        uint8_t* px = g_host->ring.rgb[i];
        px[0] = static_cast<uint8_t>(v.r * breath);
        px[1] = static_cast<uint8_t>(v.g * breath);
        px[2] = static_cast<uint8_t>(v.b * breath);
      }
      if (sun.altitudeDeg > 0) ringAdd(sun.azimuthDeg, 255, 255, 255, 1.3);
    } else {
      // L'anneau devient l'équateur vu comme sur une carte : Greenwich en haut, l'est à droite.
      // Un point par satellite à sa longitude, celui affiché pulse ; le Soleil est en doré.
      if (!timeIsValid(now)) return;
      const Vec3 s = sunEcef(now);
      const double sunLon = atan2(s.y, s.x) / kDeg;
      for (int i = 0; i < leds; i++) g_host->ring.rgb[i][2] = 18;
      ringAdd(sunLon, 200, 135, 25, 1.5);
      const double pulse = 0.7 + 0.3 * sin(nowMs / 1000.0 * 2 * kPi / 2.0);
      const Feed& f = feed(feed_);
      for (int i = 0; i < f.count; i++) {
        const bool current = i == view_;
        if (f.views[i].lonDeg == kLonSun) {
          if (current) ringAdd(sunLon, static_cast<int>(255 * pulse), static_cast<int>(230 * pulse), static_cast<int>(160 * pulse), 1.0);
          continue;
        }
        const double level = current ? pulse : 0.2;
        ringAdd(f.views[i].lonDeg, static_cast<int>(150 * level), static_cast<int>(190 * level), static_cast<int>(255 * level), 1.0);
      }
    }
  }

  int feed_;
  int view_ = 0;
  bool engaged_ = false;
  bool hasImage_ = false, builtOnline_ = false;
  uint32_t builtVersion_ = 0, changedMs_ = 0, flickerMs_ = 0, lastActionMs_ = 0;
  uint8_t flicker_[24] = {};
  lv_img_dsc_t dsc_{};
};

ViewMode g_view;
SatelliteMode g_satellite;
IssMode g_iss;
UnderMode g_under;
WifiSetupMode g_wifi;
UpdatingMode g_updating;
MenuMode g_menu;
NightlightMode g_nightlight;
SkyMode g_sky;
FeedMode g_channels(kFeedChannels), g_sun(kFeedSun), g_earths(kFeedEarths);

}  // namespace

const char* zoomName(int zoom) {
  static const char* names[kZoomCount] = {"Disque complet", "Europe", "France"};
  return names[zoom];
}

std::string zoomUrl(const Config& cfg, int zoom, const std::string& time, double centerLatDeg, double centerLonDeg) {
  if (zoom == 0) return wmsUrlDisk(cfg.imageLayer, cfg.imageSatLonDeg, kScreenSize, time);
  return wmsUrlBBox(cfg.imageLayer, squareBBox(centerLatDeg, centerLonDeg, kZoomHeightDeg[zoom]), kScreenSize, time);
}

void begin(Host* host, ModeManager* modes) {
  g_host = host;
  host->view.centerLatDeg = host->config.home.latDeg;
  host->view.centerLonDeg = host->config.home.lonDeg;
  modes->add(&g_view);
  modes->add(&g_satellite);
  modes->add(&g_iss);
  modes->add(&g_under);
  modes->add(&g_sky);
  modes->add(&g_channels);
  modes->add(&g_sun);
  modes->add(&g_earths);
}

void toggleMenu() { g_menuOpen = !g_menuOpen; }

void supervise(ModeManager* modes) {
  const IssState& iss = g_host->iss;
  const int64_t now = g_host->nowUnix;
  const bool issDue = iss.hasPass && iss.pass.visible &&
                      now >= iss.pass.riseUnix - static_cast<int64_t>(g_host->config.issAlertS) &&
                      now <= iss.pass.setUnix;
  Mode* wanted = g_host->net.updating ? static_cast<Mode*>(&g_updating)
                 : g_host->net.portalActive ? static_cast<Mode*>(&g_wifi)
                 : g_menuOpen ? static_cast<Mode*>(&g_menu)
                 : g_nightlightOn ? static_cast<Mode*>(&g_nightlight)  // passe avant l'ISS : on ne réveille personne
                 : issDue ? static_cast<Mode*>(&g_iss)
                          : nullptr;
  if (wanted) {
    if (modes->current() != wanted) modes->takeOver(wanted, lv_tick_get());
  } else if (modes->overridden()) {
    modes->release(lv_tick_get());
  }

  // En arrivant sur un mode, rappel de ce que fait un appui, pendant quelques secondes.
  static Mode* shown = nullptr;
  if (modes->current() != shown) {
    shown = modes->current();
    const char* hint = shown->pressHint();
    if (!g_frame) {
      if (hint) showHint(hint, 3500);
      else hideHint();
    }
  }
  if (g_hint && g_hintTimed && static_cast<int32_t>(lv_tick_get() - g_hintUntilMs) >= 0) hideHint();
}

}  // namespace ui
}  // namespace cupola
