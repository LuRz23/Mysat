// Firmware : fait tourner l'interface de lib/cupola_ui sur l'écran, la couronne et l'anneau.
// Le réseau tourne en tâche de fond (net.cpp) ; cette boucle ne fait que l'interface.
#include <Adafruit_NeoPixel.h>
#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include <Wire.h>
#include <lvgl.h>

#include <ctime>

#include <esp_task_wdt.h>
#include <sys/time.h>

#include "ambient.h"
#include "board.h"
#include "cupola_tick.h"
#include "gesture.h"
#include "mode_manager.h"
#include "net.h"
#include "rtc_codec.h"
#include "settings.h"
#include "ui.h"

using namespace cupola;

static ui::Host host;
static ModeManager modes;

uint32_t cupola_tick_ms(void) { return millis(); }

// Un firmware reçu par le réseau n'est confirmé qu'après avoir fait ses preuves (voir net.cpp) :
// on demande au démarrage Arduino de ne pas le valider d'office.
extern "C" bool verifyRollbackLater() { return true; }

// Initialisation identique à l'exemple PlatformIO de Makerfabs (fw_test_v2, GFX 1.3.8).
static Arduino_DataBus* bus = new Arduino_SWSPI(
    GFX_NOT_DEFINED /* DC */, 1 /* CS */, 46 /* SCK */, 0 /* MOSI */, GFX_NOT_DEFINED /* MISO */);

static Arduino_ESP32RGBPanel* rgbpanel = new Arduino_ESP32RGBPanel(
    2 /* DE */, 42 /* VSYNC */, 3 /* HSYNC */, 45 /* PCLK */,
    4 /* R0 */, 41 /* R1 */, 5 /* R2 */, 40 /* R3 */, 6 /* R4 */,
    39 /* G0 */, 7 /* G1 */, 47 /* G2 */, 8 /* G3 */, 48 /* G4 */, 9 /* G5 */,
    11 /* B0 */, 15 /* B1 */, 12 /* B2 */, 16 /* B3 */, 21 /* B4 */,
    1 /* hsync_polarity */, 10 /* hsync_front_porch */, 8 /* hsync_pulse_width */, 50 /* hsync_back_porch */,
    1 /* vsync_polarity */, 10 /* vsync_front_porch */, 8 /* vsync_pulse_width */, 20 /* vsync_back_porch */,
    // L'écran relit sans cesse son image en PSRAM. À 12 MHz (défaut), la moindre surcharge de cette
    // mémoire (décodage d'image, écriture en flash) le prive de données : une image décalée ou
    // brouillée, corrigée à l'image suivante. 10 MHz (environ 35 images/s) laisse plus de marge.
    0 /* pclk_active_neg */, 10000000L /* prefer_speed */);

static Arduino_RGB_Display* gfx = new Arduino_RGB_Display(
    SCREEN_SIZE, SCREEN_SIZE, rgbpanel, 0 /* rotation */, true /* auto_flush */,
    bus, GFX_NOT_DEFINED /* RST */, st7701_type5_init_operations, sizeof(st7701_type5_init_operations));

static Adafruit_NeoPixel ring(24, PIN_RING, NEO_GRB + NEO_KHZ800);

// Dans le boîtier, la carte est montée tête en bas : l'image est
// tournée d'un demi-tour par LVGL avant d'être envoyée à l'écran, et le toucher retourné de même.
// La couronne n'est pas concernée : vue de face, elle tourne toujours dans le même sens.
static const bool kScreenUpsideDown = true;

static void lvglFlush(lv_disp_drv_t* drv, const lv_area_t* area, lv_color_t* pixels) {
  gfx->draw16bitRGBBitmap(area->x1, area->y1, reinterpret_cast<uint16_t*>(pixels), area->x2 - area->x1 + 1,
                          area->y2 - area->y1 + 1);
  lv_disp_flush_ready(drv);
}

static void lvglBegin() {
  lv_init();
  // Tampon de dessin en PSRAM, pas en RAM interne : celle-ci est seule utilisable par le chiffrement
  // des connexions (mbedTLS), et 30 Ko de moins y faisaient échouer les téléchargements (code -1).
  const size_t pixels = SCREEN_SIZE * SCREEN_SIZE / 4;
  static lv_disp_draw_buf_t drawBuf;
  lv_color_t* buffer = static_cast<lv_color_t*>(ps_malloc(pixels * sizeof(lv_color_t)));
  lv_disp_draw_buf_init(&drawBuf, buffer, nullptr, pixels);
  static lv_disp_drv_t drv;
  lv_disp_drv_init(&drv);
  drv.hor_res = SCREEN_SIZE;
  drv.ver_res = SCREEN_SIZE;
  drv.flush_cb = lvglFlush;
  drv.draw_buf = &drawBuf;
  if (kScreenUpsideDown) {
    drv.sw_rotate = 1;
    drv.rotated = LV_DISP_ROT_180;
  }
  lv_disp_drv_register(&drv);
}

// Recopie sur les LED ce que le mode actif a préparé.
static void pushRing() {
  static ui::RingFrame shown;
  if (!memcmp(&shown, &host.ring, sizeof shown)) return;
  shown = host.ring;
  for (int i = 0; i < 24; i++) ring.setPixelColor(i, ring.Color(shown.rgb[i][0], shown.rgb[i][1], shown.rgb[i][2]));
  ring.show();
}

// Couronne : un cran = un front descendant sur CLK, le sens est donné par DT.
static int readEncoderDelta() {
  static int lastClk = HIGH;
  int delta = 0;
  const int clk = digitalRead(PIN_ENC_CLK);
  if (clk != lastClk && clk == LOW) delta = (digitalRead(PIN_ENC_DT) == HIGH) ? 1 : -1;
  lastClk = clk;
  return delta;
}

// Renvoie 1 pour un appui court, 2 pour un appui long (au relâchement), 0 sinon.
static int readButton(uint32_t now) {
  static bool down = false;
  static uint32_t downAt = 0;
  const bool pressed = digitalRead(PIN_BUTTON) == LOW;
  if (pressed && !down) {
    down = true;
    downAt = now;
  } else if (!pressed && down) {
    down = false;
    const uint32_t held = now - downAt;
    if (held > 800) return 2;
    if (held > 30) return 1;
  }
  return 0;
}

#ifndef CUPOLA_VERSION
#define CUPOLA_VERSION "0.0.0"
#endif

static uint32_t g_lastActivityMs = 0;
static bool g_screenDimmed = false;     // écran en veille (nuit ou « Mettre en veille »)
static uint32_t g_wakeGraceUntilMs = 0;  // gestes ignorés juste après le réveil
static bool g_forcedSleep = false;  // « Mettre en veille » du menu, jusqu'à la prochaine action

// ------------------------------------------------------------ bus I2C : tactile, horloge, lumière
// Tout l'I2C se fait depuis la boucle d'interface, jamais depuis la tâche réseau.

static bool i2cRead(uint8_t address, uint8_t reg, uint8_t* data, size_t length) {
  Wire.beginTransmission(address);
  Wire.write(reg);
  if (Wire.endTransmission(true) != 0) return false;
  if (Wire.requestFrom(address, length) != length) return false;
  for (size_t i = 0; i < length; i++) data[i] = Wire.read();
  return true;
}

// Tactile CST826 (adresse 0x15), lecture reprise de l'exemple Makerfabs.
static bool readTouch(int* x, int* y) {
  uint8_t raw[7];
  if (!i2cRead(0x15, 0x02, raw, sizeof raw) || (raw[1] >> 6) != 2) return false;
  *x = raw[2] + (raw[1] & 0x0F) * 256;
  *y = raw[4] + (raw[3] & 0x0F) * 256;
  if (kScreenUpsideDown) {
    *x = SCREEN_SIZE - 1 - *x;
    *y = SCREEN_SIZE - 1 - *y;
  }
  return true;
}

// Horloge DS3231 (adresse 0x68), optionnelle : sans elle, l'heure vient seulement du réseau.
static const uint8_t kRtcAddress = 0x68;

static void rtcRestoreTime() {
  uint8_t registers[7];
  int64_t unixSeconds;
  if (!i2cRead(kRtcAddress, 0x00, registers, sizeof registers) || !rtcDecode(registers, &unixSeconds)) return;
  const timeval tv = {static_cast<time_t>(unixSeconds), 0};
  settimeofday(&tv, nullptr);
  Serial.println("Heure reprise de l'horloge RTC");
}

// Recale l'horloge RTC sur l'heure du réseau, une fois par jour.
static void rtcSaveTime(uint32_t now) {
  static uint32_t lastSaveMs = 0;
  static bool saved = false;
  if (!host.net.online || !ui::timeIsValid(host.nowUnix)) return;
  if (saved && now - lastSaveMs < 24UL * 3600 * 1000) return;
  uint8_t registers[7];
  rtcEncode(host.nowUnix, registers);
  Wire.beginTransmission(kRtcAddress);
  Wire.write(0x00);
  Wire.write(registers, sizeof registers);
  Wire.endTransmission(true);  // sans effet si la puce est absente
  saved = true;
  lastSaveMs = now;
}

// Capteur de lumière VEML7700 (adresse 0x10, Adafruit 4162 sur le connecteur J1), optionnel :
// sans lui, les luminosités restent celles des réglages et la veille suit seulement l'heure.
static const uint8_t kVemlAddress = 0x10;
static bool g_vemlPresent = false;
static VemlGain g_vemlGain = VemlGain::Quarter;
static AmbientLight g_ambient;

static bool vemlWrite(uint8_t reg, uint16_t value) {
  Wire.beginTransmission(kVemlAddress);
  Wire.write(reg);
  Wire.write(value & 0xFF);  // poids faible d'abord
  Wire.write(value >> 8);
  return Wire.endTransmission(true) == 0;
}

// Le VEML7700 veut un redémarrage (sans arrêt) entre l'écriture du registre et la lecture.
static bool vemlRead(uint8_t reg, uint16_t* value) {
  Wire.beginTransmission(kVemlAddress);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(kVemlAddress, static_cast<size_t>(2)) != 2) return false;
  const uint8_t low = Wire.read();
  *value = static_cast<uint16_t>(low | (Wire.read() << 8));
  return true;
}

static bool vemlBegin() {
  g_vemlGain = VemlGain::Quarter;
  g_vemlPresent = vemlWrite(0x03, 0) && vemlWrite(0x00, vemlConfigWord(g_vemlGain));  // pas d'économie d'énergie
  return g_vemlPresent;
}

// Une mesure par seconde (intégration de 100 ms). Capteur absent : nouvel essai toutes les 30 s,
// pour qu'un capteur branché ou rebranché soit pris en compte sans redémarrer.
static void vemlPoll(uint32_t now) {
  static uint32_t lastMs = 0;
  static bool skipNext = true;  // la première mesure après un réglage est encore en cours
  static int failures = 0;
  if (!g_vemlPresent) {
    if (lastMs && now - lastMs < 30000) return;
    lastMs = now ? now : 1;
    if (vemlBegin()) {
      Serial.println("Capteur de lumiere VEML7700 detecte");
      skipNext = true;
      failures = 0;
    }
    return;
  }
  if (now - lastMs < 1000) return;
  lastMs = now;
  uint16_t raw;
  if (!vemlRead(0x04, &raw)) {
    if (++failures >= 5) {  // débranché : on revient aux réglages fixes
      g_vemlPresent = false;
      g_ambient = AmbientLight();
      net::setAmbientLux(-1);
      Serial.println("Capteur de lumiere perdu");
    }
    return;
  }
  failures = 0;
  if (skipNext) {
    skipNext = false;
    return;
  }
  g_ambient.update(vemlLux(raw, g_vemlGain));
  net::setAmbientLux(static_cast<float>(g_ambient.lux()));
  const VemlGain next = vemlNextGain(raw, g_vemlGain);
  if (next != g_vemlGain && vemlWrite(0x00, vemlConfigWord(next))) {
    g_vemlGain = next;
    skipNext = true;
  }
}

// Change une luminosité affichée, sans suivre les petites variations de la lumière ambiante.
static bool settle(int target, int* shown, bool following) {
  if (target == *shown) return false;
  if (following && *shown > 0 && target > 0 && abs(target - *shown) < 3) return false;
  *shown = target;
  return true;
}

// Luminosités : réglages de jour (ramenés à l'éclairage de la pièce si le capteur est là), veille la
// nuit, réveil d'une minute quand on touche à la couronne ou à l'écran.
static void applyBrightness(uint32_t now) {
  static int shownScreen = -1, shownRing = -1;
  time_t t = static_cast<time_t>(host.nowUnix);
  struct tm local;
  localtime_r(&t, &local);
  const bool following = host.config.autoLight && g_ambient.valid();
  const bool nightHours = ui::timeIsValid(host.nowUnix) &&
                          isNightHour(local.tm_hour, host.config.nightStartHour, host.config.nightEndHour);
  // Avec le capteur, la nuit ne commence vraiment qu'une fois la lumière de la pièce éteinte.
  const bool night = nightHours && (!following || g_ambient.dark());
  const bool awake = g_lastActivityMs && now - g_lastActivityMs < 60000;
  const bool dimmed = (g_forcedSleep || (night && !awake)) && !host.net.portalActive && !host.net.updating;
  g_screenDimmed = dimmed && !host.nightlight;
  const double level = following ? g_ambient.level() : 1;
  const int dayScreen = scaleBrightness(host.config.screenBrightness, 12, level);
  const int dayRing = scaleBrightness(host.config.ringMaxBrightness, 4, level);
  // La veilleuse passe avant la veille nuit : anneau allumé, écran au minimum.
  const int screen = host.nightlight ? 6 : dimmed ? host.config.nightScreenBrightness : dayScreen;
  const int ringLevel = host.nightlight ? host.config.ringMaxBrightness : dimmed ? 0 : dayRing;
  if (settle(screen, &shownScreen, following)) ledcWrite(0, shownScreen);
  if (settle(ringLevel, &shownRing, following)) {
    ring.setBrightness(shownRing);
    for (int i = 0; i < 24; i++) ring.setPixelColor(i, ring.Color(host.ring.rgb[i][0], host.ring.rgb[i][1], host.ring.rgb[i][2]));
    ring.show();
  }
}

void setup() {
  Serial.begin(115200);
  net::loadConfig(&host.config);
  host.version = CUPOLA_VERSION;
  host.allocLarge = [](size_t size) -> void* {
    void* p = ps_malloc(size);
    if (!p) {  // la place est prise par le cache des images : on lui en reprend
      net::releaseCache(size);
      p = ps_malloc(size);
    }
    return p;
  };
  setenv("TZ", host.config.timezone, 1);
  tzset();
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  rtcRestoreTime();
  Serial.println(vemlBegin() ? "Capteur de lumiere VEML7700 present" : "Pas de capteur de lumiere");

  pinMode(PIN_ENC_CLK, INPUT_PULLUP);
  pinMode(PIN_ENC_DT, INPUT_PULLUP);
  pinMode(PIN_BUTTON, INPUT_PULLUP);

  gfx->begin();
  ledcSetup(0, 5000, 8);
  ledcAttachPin(PIN_BACKLIGHT, 0);

  ring.begin();
  ring.clear();
  ring.show();

  lvglBegin();
  ui::begin(&host, &modes);
  modes.setInactivityMs(host.config.inactivityS * 1000);
  modes.begin(millis());
  net::begin(host.config);

  // Chien de garde : si la boucle d'interface se fige plus de 30 s, la carte redémarre.
  esp_task_wdt_init(30, true);
  esp_task_wdt_add(nullptr);
  Serial.println("Cupola demarre");
}

void loop() {
  esp_task_wdt_reset();
  const uint32_t now = millis();
  host.nowUnix = time(nullptr);
  if (net::apply(&host)) {
    modes.setInactivityMs(host.config.inactivityS * 1000);
    modes.refresh();
  }

  const int delta = readEncoderDelta();
  const int button = readButton(now);
  bool active = delta || button;
  // Écran en veille : le premier geste ne fait que le rallumer, sans changer de mode ni agir.
  if (g_screenDimmed && active) g_wakeGraceUntilMs = now + 800;
  const bool acting = static_cast<int32_t>(now - g_wakeGraceUntilMs) >= 0;
  if (acting) {
    if (delta) modes.rotate(delta, now);
    if (button == 1) modes.click(now);
    // Appui long : sortir de la prise en main du mode, sinon ouvrir ou fermer le menu rapide.
    if (button == 2 && !modes.back(now)) ui::toggleMenu();
  }

  // Tactile : appui bref = action du mode, balayage horizontal = mode suivant ou précédent.
  static GestureDetector gestures;
  static uint32_t lastTouchReadMs = 0;
  if (now - lastTouchReadMs >= 15) {
    lastTouchReadMs = now;
    int x = 0, y = 0;
    const bool touched = readTouch(&x, &y);
    if (g_screenDimmed && touched) g_wakeGraceUntilMs = now + 800;
    Gesture gesture = gestures.update(touched, x, y, now);
    if (static_cast<int32_t>(now - g_wakeGraceUntilMs) < 0) gesture = Gesture::None;
    if (gesture == Gesture::Tap) modes.touch(gestures.tapX(), gestures.tapY(), now);
    // Un glissement va d'abord au mode (déplacer l'image) ; s'il n'en veut pas, un balayage change de mode.
    if (gesture == Gesture::SwipeLeft || gesture == Gesture::SwipeRight || gesture == Gesture::Drag) {
      if (!modes.drag(gestures.dx(), gestures.dy(), now)) {
        if (gesture == Gesture::SwipeLeft) modes.rotate(1, now);
        if (gesture == Gesture::SwipeRight) modes.rotate(-1, now);
      }
    }
    active = active || touched;
  }
  if (active) {
    g_lastActivityMs = now ? now : 1;
    g_forcedSleep = false;
  }

  // Demandes du menu rapide.
  ui::Requests& requests = host.requests;
  if (requests.saveConfig) net::updateConfig(host.config);
  if (requests.wifiPortal) net::requestPortal();
  if (requests.sleepNow) {
    g_forcedSleep = true;
    g_lastActivityMs = 0;
  }
  requests = ui::Requests();
  static uint32_t sentViewVersion = 0;
  if (host.view.version != sentViewVersion) {
    sentViewVersion = host.view.version;
    net::setView(host.view);
  }
  net::setUnderWanted(host.underWanted);
  static uint32_t sentPhotoVersion = 0;
  if (host.photoRequestVersion != sentPhotoVersion) {
    sentPhotoVersion = host.photoRequestVersion;
    net::requestPhoto(host.photoRequest);
  }
  static uint32_t sentFeedVersion = 0;
  if (host.feedRequest.version != sentFeedVersion) {
    sentFeedVersion = host.feedRequest.version;
    net::setFeed(host.feedRequest);
  }
  rtcSaveTime(now);
  vemlPoll(now);

  ui::supervise(&modes);
  modes.tick(now);
  lv_timer_handler();
  pushRing();
  applyBrightness(now);
  delay(2);
}
