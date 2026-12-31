#include "net.h"

#include <Arduino.h>
#include <ArduinoOTA.h>
#include <ESPmDNS.h>
#include <HTTPClient.h>
#include <JPEGDEC.h>
#include <LittleFS.h>
#include <PNGdec.h>
#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <WiFiManager.h>
#include <esp_ota_ops.h>
#include <esp_wifi.h>
#include <mbedtls/sha256.h>

#include <algorithm>
#include <atomic>
#include <ctime>
#include <vector>

#include "crew.h"
#include "event_log.h"
#include "feed_decode.h"
#include "feeds.h"
#include "ota.h"
#include "ota_pubkey.h"
#include "ota_verify.h"
#include "passes.h"
#include "settings.h"
#include "photo.h"
#include "portal.h"
#include "under.h"
#include "web_page.h"
#include "wms.h"

#ifndef CUPOLA_VERSION
#define CUPOLA_VERSION "0.0.0"
#endif
#ifndef CUPOLA_OTA_MANIFEST_URL
#define CUPOLA_OTA_MANIFEST_URL ""
#endif

using namespace cupola;

namespace net {

namespace {

const int kSize = ui::kScreenSize;
const size_t kPixels = kSize * kSize;
const size_t kDownloadMax = 700 * 1024;  // le disque en PNG pèse environ 400 Ko
const char* kIssFile = "/iss.json";
const char* kConfigFile = "/config.json";
const char* kCrewFile = "/crew.json";
const char* kAccessFile = "/access.txt";
const char* kCrewUrl = "http://api.open-notify.org/astros.json";
const char* kPageUser = "cupola";
const char* kHostname = "cupola";
const uint32_t kOtaCheckMs = 6UL * 3600 * 1000;
#ifndef CUPOLA_PHOTO_INDEX_URL
#define CUPOLA_PHOTO_INDEX_URL ""
#endif
const char* kPhotoIndexFile = "/photos.txt";
const int kPhotoCapacity = 1500;   // l'index en compte environ 800
const int kPhotoMaxSide = 800;     // les photos arrivent en 640×427 environ

const uint32_t kVerifyDeadlineMs = 10UL * 60 * 1000;

// Réglages vus par la tâche réseau. L'interface a sa propre copie, mise à jour par apply().
Config g_config;
SemaphoreHandle_t g_lock;
EventLog g_log;
WebServer g_server(80);
bool g_pendingVerify = false;   // firmware fraîchement mis à jour, pas encore confirmé
volatile bool g_otaRequested = false;
int64_t g_lastImageTime = 0;
char g_accessCode[12] = "";     // mot de passe de la page locale et de la mise à jour par le Wi-Fi local

// Résultats prêts, en attente d'être repris par l'interface.
struct Pending {
  bool statusDirty = false;
  ui::NetStatus status;
  bool configDirty = false;
  Config config;
  bool imageReady[ui::kZoomCount] = {};
  ui::EarthImage image[ui::kZoomCount];
  bool underReady = false;
  ui::UnderImage under;
  bool photosDirty = false;
  const PhotoRef* photos = nullptr;
  int photoCount = 0;
  bool photoReady = false;
  ui::PhotoImage photo;
  bool crewDirty = false;
  Crew crew;
  bool feedReady = false;
  ui::FeedImage feed;
  bool issDirty = false;
  const Satellite* satellite = nullptr;
  bool hasPass = false;
  Pass pass;
} g_pending;

// Demandes venues de l'interface, reprises par la tâche réseau.
struct Inbox {
  bool configDirty = false;
  Config config;
  bool portal = false;
  bool viewDirty = false;
  ui::ViewRequest view;
  bool photoDirty = false;
  PhotoRef photo;
  bool feedDirty = false;
  ui::FeedRequest feed;
} g_inbox;

// Vue demandée par l'interface, et ce qui a été téléchargé en dernier pour chaque zoom.
ui::ViewRequest g_view;
bool g_viewPending = false;
uint32_t g_viewChangedMs = 0;
struct Fetched {
  bool valid = false;
  double centerLat = 0, centerLon = 0;
  int stepsBack = 0;
  uint32_t atMs = 0;
} g_fetched[ui::kZoomCount];

// Tampons d'image (480×480, 460 Ko chacun) : chaque vue (trois zooms, sous l'ISS, onglet en direct)
// garde celui qu'elle affiche ; on décode dans un tampon libre, puis la vue rend celui qu'elle quitte.
// Une vue de plus qu'il n'y a de vues : il en reste toujours un de libre. Deux par vue, comme avant,
// coûtaient 1,8 Mo de plus, que le cache des images (plus bas) utilise mieux.
const int kImageBuffers = ui::kZoomCount + 3;
std::vector<uint16_t*> g_freeBuffers;
uint16_t* g_zoomShown[ui::kZoomCount] = {};

uint16_t* takeBuffer() {
  if (g_freeBuffers.empty()) return nullptr;
  // Le plus anciennement rendu : l'interface a eu le temps de passer à l'image suivante.
  uint16_t* buffer = g_freeBuffers.front();
  g_freeBuffers.erase(g_freeBuffers.begin());
  return buffer;
}

void giveBuffer(uint16_t* buffer) {
  if (buffer) g_freeBuffers.push_back(buffer);
}

// La vue montre désormais `fresh` : son ancien tampon redevient libre.
void showBuffer(uint16_t** shown, uint16_t* fresh) {
  giveBuffer(*shown);
  *shown = fresh;
}

uint8_t* g_download = nullptr;

// Vue « Sous l'ISS » : téléchargée seulement tant que le mode est à l'écran.
volatile bool g_underWanted = false;
uint16_t* g_underShown = nullptr;

// Photos d'astronautes : deux exemplaires de l'index (on remplit celui que l'interface ne lit pas),
// et un seul tampon d'image, réécrit seulement quand l'interface demande une autre photo.
PhotoRef* g_photoIndex[2];
int g_photoIndexShown = -1;
uint16_t* g_photoBuffer = nullptr;
PhotoRef g_photoWanted, g_photoShown;
bool g_photoPending = false;
uint16_t* g_native = nullptr;
int g_nativeW = 0, g_nativeH = 0;

// Onglets en direct : la vue demandée, et un seul tampon affiché pour toutes les vues.
ui::FeedRequest g_feed;
bool g_feedPending = false;
uint32_t g_feedChangedMs = 0, g_feedNextMs = 0;
uint16_t* g_feedShown = nullptr;
struct FeedHave {
  bool valid = false;
  int feed = -1, view = -1;
  uint32_t atMs = 0;
} g_feedHave;
ui::FeedImage g_feedLast;  // dernière image livrée à l'interface (pixels nul s'il n'y en a pas)
int64_t g_httpDate = 0;  // en-tête Last-Modified de la dernière réponse, 0 s'il manque

Satellite g_sats[2];
int g_satShown = -1;
Pass g_pass;
bool g_hasPass = false;
uint32_t g_issFetchedMs = 0;
bool g_issFetched = false;

WiFiManager g_wifiManager;
JPEGDEC g_jpeg;
PNG* g_png = nullptr;
uint16_t* g_target = nullptr;

void logLine(const char* what, const char* detail = "") {
  char line[EventLog::kLineLength];
  snprintf(line, sizeof line, "%s %s", what, detail);
  Serial.printf("[net] %s\n", line);
  g_log.add(time(nullptr), line);
}

// ------------------------------------------------------------------ téléchargement

// Télécharge une URL en mémoire. Renvoie la taille, ou 0 en cas d'échec.
size_t httpGet(const String& url, uint8_t* buffer, size_t capacity, uint32_t timeoutS) {
  WiFiClientSecure secure;
  secure.setInsecure();  // TODO : vérifier les certificats (liste d'autorités embarquée)
  secure.setTimeout(timeoutS);
  WiFiClient plain;
  HTTPClient http;
  http.setTimeout(timeoutS > 60 ? 60000 : timeoutS * 1000);  // limite de la bibliothèque : 65 s par lecture
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  // HTTP/1.0 sans keep-alive : le serveur envoie la réponse d'un bloc (jamais « par morceaux »,
  // que la lecture ci-dessous ne sait pas décoder) puis ferme, ce qui en marque la fin.
  http.useHTTP10(true);
  http.setReuse(false);
  const bool https = url.startsWith("https://");
  // Nom du serveur, pour dire dans le journal qui n'a pas répondu.
  char host[40] = "";
  const int hostStart = url.indexOf("://") + 3;
  int hostEnd = url.indexOf('/', hostStart);
  if (hostEnd < 0) hostEnd = url.length();
  url.substring(hostStart, hostEnd).toCharArray(host, sizeof host);
  static const char* wanted[] = {"Last-Modified"};
  g_httpDate = 0;
  int code = 0;
  // Une connexion qui n'aboutit pas (code négatif : serveur lent à répondre, coupure pendant la mise
  // en place du chiffrement) est souvent passagère : on réessaie une fois, une seconde plus tard.
  for (int attempt = 0; attempt < 2; attempt++) {
    if (attempt) {
      http.end();
      secure.stop();
      vTaskDelay(pdMS_TO_TICKS(1000));
    }
    if (!(https ? http.begin(secure, url) : http.begin(plain, url))) {
      logLine("adresse refusée par le client HTTP :", host);
      return 0;
    }
    http.collectHeaders(wanted, 1);
    code = http.GET();
    if (code >= 0) break;
  }
  if (code != HTTP_CODE_OK) {
    // La RAM interne libre est notée : c'est la seule que le chiffrement des connexions utilise.
    char detail[80];
    if (code < 0)
      snprintf(detail, sizeof detail, "%s (code %d, 2 essais, RAM %u Ko)", host, code,
               unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024));
    else
      snprintf(detail, sizeof detail, "%s (code %d)", host, code);
    logLine(code < 0 ? "connexion impossible :" : "requête refusée :", detail);
    http.end();
    return 0;
  }
  if (!parseHttpDate(http.header("Last-Modified").c_str(), &g_httpDate)) g_httpDate = 0;
  const int announced = http.getSize();  // -1 si la taille n'est pas annoncée
  int remaining = announced;
  WiFiClient* stream = http.getStreamPtr();
  size_t total = 0;
  const uint32_t started = millis();
  const uint32_t deadline = started + timeoutS * 1000;
  const char* failure = nullptr;
  while (http.connected() && (remaining > 0 || remaining == -1) && total < capacity) {
    if (static_cast<int32_t>(millis() - deadline) > 0) {
      failure = "délai dépassé";
      break;
    }
    const size_t available = stream->available();
    if (!available) {
      vTaskDelay(pdMS_TO_TICKS(5));
      continue;
    }
    const size_t want = min(available, capacity - total);
    const size_t got = stream->readBytes(buffer + total, want);
    total += got;
    if (remaining > 0) remaining -= got;
  }
  http.end();
  if (!failure && total >= capacity) failure = "réponse trop grosse";
  if (!failure && remaining > 0) failure = "connexion coupée";
  if (!failure && !total) failure = "réponse vide";
  if (failure) {
    // Taille annoncée, reçue et durée : de quoi distinguer un serveur lent d'une réponse mal lue.
    char detail[96];
    snprintf(detail, sizeof detail, "%s (annoncé %d o, reçu %u o, %lu s)", host, announced, unsigned(total),
             (millis() - started) / 1000UL);
    char what[32];
    snprintf(what, sizeof what, "%s :", failure);
    logLine(what, detail);
    return 0;
  }
  return total;
}

// ------------------------------------------------------------------ décodage des images

int jpegDraw(JPEGDRAW* d) {
  for (int row = 0; row < d->iHeight; row++) {
    const int y = d->y + row;
    if (y >= kSize || d->x >= kSize) break;
    const int width = min(d->iWidth, kSize - d->x);
    memcpy(g_target + y * kSize + d->x, d->pPixels + row * d->iWidth, width * 2);
  }
  return 1;
}

int pngDraw(PNGDRAW* d) {
  if (d->y >= kSize || d->iWidth > kSize) return 0;
  uint16_t* line = g_target + d->y * kSize;
  g_png->getLineAsRGB565(d, line, PNG_RGB565_LITTLE_ENDIAN, 0xffffffff);
  // Le serveur met du blanc hors du disque terrestre : on le passe en noir.
  const int half = kSize / 2, radius = half - 4;
  const int dy = d->y - half;
  for (int x = 0; x < kSize; x++) {
    const int dx = x - half;
    if (dx * dx + dy * dy > radius * radius) line[x] = 0;
  }
  return 1;
}

bool decodeInto(uint16_t* target, const uint8_t* data, size_t size) {
  g_target = target;
  if (size > 8 && data[0] == 0x89 && data[1] == 'P') {
    if (g_png->openRAM(const_cast<uint8_t*>(data), size, pngDraw) != PNG_SUCCESS) return false;
    const bool ok = g_png->getWidth() == kSize && g_png->getHeight() == kSize && g_png->decode(nullptr, 0) == PNG_SUCCESS;
    g_png->close();
    return ok;
  }
  if (!g_jpeg.openRAM(const_cast<uint8_t*>(data), size, jpegDraw)) return false;
  g_jpeg.setPixelType(RGB565_LITTLE_ENDIAN);
  const bool ok = g_jpeg.getWidth() == kSize && g_jpeg.getHeight() == kSize && g_jpeg.decode(0, 0, 0);
  g_jpeg.close();
  return ok;
}

// ------------------------------------------------------------------ photos d'astronautes

bool loadPhotoIndex(const char* text) {
  const int back = g_photoIndexShown == 0 ? 1 : 0;
  const int count = parsePhotoIndex(text, g_photoIndex[back], kPhotoCapacity);
  if (count <= 0) return false;
  g_photoIndexShown = back;
  xSemaphoreTake(g_lock, portMAX_DELAY);
  g_pending.photos = g_photoIndex[back];
  g_pending.photoCount = count;
  g_pending.photosDirty = true;
  xSemaphoreGive(g_lock);
  return true;
}

void loadPhotoIndexFromFlash() {
  File file = LittleFS.open(kPhotoIndexFile, "r");
  if (!file) return;
  const size_t size = file.read(g_download, kDownloadMax);
  file.close();
  g_download[size] = 0;
  loadPhotoIndex(reinterpret_cast<const char*>(g_download));
}

bool fetchPhotoIndex() {
  const char* url = CUPOLA_PHOTO_INDEX_URL;
  if (!url[0]) return true;
  const size_t size = httpGet(url, g_download, kDownloadMax, 30);
  if (!size) return false;
  g_download[size] = 0;
  if (!loadPhotoIndex(reinterpret_cast<const char*>(g_download))) {
    logLine("index des photos illisible");
    return false;
  }
  File file = LittleFS.open(kPhotoIndexFile, "w");
  if (file) {
    file.write(g_download, size);
    file.close();
  }
  logLine("index des photos reçu");
  return true;
}

int nativeDraw(JPEGDRAW* d) {
  for (int row = 0; row < d->iHeight; row++) {
    const int y = d->y + row;
    if (y >= g_nativeH || d->x >= g_nativeW) break;
    const int width = min(d->iWidth, g_nativeW - d->x);
    memcpy(g_native + y * g_nativeW + d->x, d->pPixels + row * d->iWidth, width * 2);
  }
  return 1;
}

// Télécharge la photo demandée, la décode à sa taille puis la recadre au format de l'écran.
bool fetchPhoto(const PhotoRef& ref) {
  if (!strcmp(ref.id, g_photoShown.id)) return true;  // déjà dans le tampon
  const std::string url = photoUrl(ref);
  const size_t size = httpGet(url.c_str(), g_download, kDownloadMax, 30);
  if (!size || !g_jpeg.openRAM(g_download, size, nativeDraw)) {
    logLine("photo indisponible :", ref.id);
    return false;
  }
  g_jpeg.setPixelType(RGB565_LITTLE_ENDIAN);
  g_nativeW = g_jpeg.getWidth();
  g_nativeH = g_jpeg.getHeight();
  bool ok = g_nativeW > 0 && g_nativeH > 0 && g_nativeW <= kPhotoMaxSide && g_nativeH <= kPhotoMaxSide;
  const size_t nativeBytes = static_cast<size_t>(g_nativeW) * g_nativeH * 2;
  g_native = ok ? static_cast<uint16_t*>(ps_malloc(nativeBytes)) : nullptr;
  if (ok && !g_native) {  // la place est prise par le cache des images : on lui en reprend
    releaseCache(nativeBytes);
    g_native = static_cast<uint16_t*>(ps_malloc(nativeBytes));
  }
  ok = g_native && g_jpeg.decode(0, 0, 0);
  g_jpeg.close();
  if (ok) {
    g_photoShown.id[0] = 0;  // le tampon change : l'ancienne photo n'y est plus
    cropScaleRgb565(g_native, g_nativeW, g_nativeH, g_photoBuffer, kSize);
    g_photoShown = ref;
  } else {
    logLine("photo illisible :", ref.id);
  }
  free(g_native);
  g_native = nullptr;
  return ok;
}

void servePhoto() {
  if (!g_photoPending) return;
  g_photoPending = false;
  if (!fetchPhoto(g_photoWanted)) return;
  xSemaphoreTake(g_lock, portMAX_DELAY);
  g_pending.photo.pixels = g_photoBuffer;
  g_pending.photo.ref = g_photoWanted;
  g_pending.photoReady = true;
  xSemaphoreGive(g_lock);
}

// ------------------------------------------------------------------ cache des images en mémoire
// Fichiers d'image tels qu'ils sont arrivés (PNG, JPEG), gardés en PSRAM : images du disque passé
// et dernière image de chaque vue des onglets en direct. Rien n'y est écrit sur la flash.
// Une image du disque passé n'est oubliée que lorsqu'elle sort des trois heures, ou quand une autre
// allocation (photo, carte du ciel) a besoin de la place ; une copie d'onglet peut céder sa place
// à toute nouvelle entrée.
struct CacheEntry {
  char key[24];
  int64_t time;
  bool disk;
  uint8_t* data;
  size_t size;
};
std::vector<CacheEntry> g_cache;  // de la plus ancienne à la plus récente
SemaphoreHandle_t g_cacheLock = nullptr;
const size_t kCacheKeepFree = 512 * 1024;  // marge pour le Wi-Fi, les connexions sécurisées, etc.

int cacheFind(const char* key) {
  for (size_t i = 0; i < g_cache.size(); i++)
    if (!strcmp(g_cache[i].key, key)) return static_cast<int>(i);
  return -1;
}

void cacheErase(int index) {
  free(g_cache[index].data);
  g_cache.erase(g_cache.begin() + index);
}

size_t psramFree() { return heap_caps_get_free_size(MALLOC_CAP_SPIRAM); }

bool cacheHas(const char* key) {
  xSemaphoreTake(g_cacheLock, portMAX_DELAY);
  const bool found = cacheFind(key) >= 0;
  xSemaphoreGive(g_cacheLock);
  return found;
}

void cacheDrop(const char* key) {
  xSemaphoreTake(g_cacheLock, portMAX_DELAY);
  const int index = cacheFind(key);
  if (index >= 0) cacheErase(index);
  xSemaphoreGive(g_cacheLock);
}

void cacheDropDiskOutside(int64_t oldest, int64_t newest) {
  xSemaphoreTake(g_cacheLock, portMAX_DELAY);
  for (int i = static_cast<int>(g_cache.size()) - 1; i >= 0; i--)
    if (g_cache[i].disk && (g_cache[i].time < oldest || g_cache[i].time > newest)) cacheErase(i);
  xSemaphoreGive(g_cacheLock);
}

bool cachePut(const char* key, int64_t time, bool disk, const uint8_t* data, size_t size) {
  xSemaphoreTake(g_cacheLock, portMAX_DELAY);
  int index = cacheFind(key);
  if (index >= 0) cacheErase(index);
  // Faute de place, les copies d'onglets les plus anciennes s'effacent.
  for (size_t i = 0; i < g_cache.size() && psramFree() < size + kCacheKeepFree;) {
    if (g_cache[i].disk) i++;
    else cacheErase(static_cast<int>(i));
  }
  uint8_t* copy = psramFree() >= size + kCacheKeepFree ? static_cast<uint8_t*>(ps_malloc(size)) : nullptr;
  if (copy) {
    memcpy(copy, data, size);
    CacheEntry entry = {};
    strncpy(entry.key, key, sizeof entry.key - 1);
    entry.time = time;
    entry.disk = disk;
    entry.data = copy;
    entry.size = size;
    g_cache.push_back(entry);
  }
  xSemaphoreGive(g_cacheLock);
  return copy != nullptr;
}

size_t cacheGet(const char* key, int64_t* time, uint8_t* out, size_t capacity) {
  xSemaphoreTake(g_cacheLock, portMAX_DELAY);
  const int index = cacheFind(key);
  size_t size = 0;
  if (index >= 0 && g_cache[index].size <= capacity) {
    size = g_cache[index].size;
    memcpy(out, g_cache[index].data, size);
    *time = g_cache[index].time;
  }
  xSemaphoreGive(g_cacheLock);
  return size;
}

// Les anciennes versions gardaient ces images sur la flash : on efface ce qu'il en reste.
void removeOldCacheFiles() {
  std::vector<String> old;
  File root = LittleFS.open("/");
  if (!root) return;
  for (File file = root.openNextFile(); file; file = root.openNextFile()) {
    const char* name = file.name();
    if (name[0] == '/') name++;
    if (!strncmp(name, "disk_", 5) || !strncmp(name, "feed_", 5)) old.push_back(String("/") + name);
  }
  root.close();
  for (const String& path : old) LittleFS.remove(path);
}

// ------------------------------------------------------------------ disque du passé
// Les images du passé ne changent plus : chaque pas de dix minutes des trois dernières heures est
// gardé dans le cache en mémoire, en PNG à 256 couleurs (environ 130 Ko au lieu de 380), et préchargé
// en tâche de fond. Remonter le temps sur le disque lit alors la mémoire au lieu d'attendre le serveur.
// Pas sur la flash : chaque écriture y bloque la PSRAM, et l'écran, qui y relit son image en continu,
// se brouillait pendant une seconde.
uint32_t g_nextDiskPrefetchMs = 0;

void diskFrameKey(char* out, size_t n, int64_t imageTime) {
  snprintf(out, n, "disk_%lld", static_cast<long long>(imageTime));
}

bool diskFrameKnown(int64_t imageTime) {
  char key[32];
  diskFrameKey(key, sizeof key, imageTime);
  return cacheHas(key);
}

std::string diskFrameUrl(int64_t imageTime) {
  return wmsUrlDisk(g_config.imageLayer, g_config.imageSatLonDeg, kSize, wmsTime(imageTime), "png8");
}

// Oublie les images sorties des trois heures qu'on peut remonter.
void evictDiskFrames(int64_t newest) {
  cacheDropDiskOutside(newest - ui::kMaxStepsBack * 600, newest);
}

size_t diskFrameRead(int64_t imageTime) {
  char key[32];
  diskFrameKey(key, sizeof key, imageTime);
  int64_t unused = 0;
  return cacheGet(key, &unused, g_download, kDownloadMax);
}

bool diskFrameWrite(int64_t imageTime, size_t size) {
  if (size < 8 || g_download[0] != 0x89 || g_download[1] != 'P') return false;  // pas un PNG : message du serveur
  char key[32];
  diskFrameKey(key, sizeof key, imageTime);
  return cachePut(key, imageTime, true, g_download, size);
}

// Précharge une image du passé du disque : la plus proche du pas affiché parmi celles qui manquent,
// en remontant d'abord. Une seule par tour de boucle : la vue demandée par l'interface passe avant.
void prefetchDiskFrame() {
  if (static_cast<int32_t>(millis() - g_nextDiskPrefetchMs) < 0) return;
  const int64_t now = time(nullptr);
  if (!ui::timeIsValid(now)) return;
  const int64_t newest = (now / 600 - 3) * 600;  // le pas 0, l'image en direct
  evictDiskFrames(newest);
  const int current = g_view.zoom == 0 ? g_view.stepsBack : 0;
  for (int distance = 0; distance <= ui::kMaxStepsBack; distance++) {
    for (int sign = 1; sign >= -1; sign -= 2) {
      const int step = current + sign * distance;
      if (step < 1 || step > ui::kMaxStepsBack || (distance == 0 && sign < 0)) continue;
      const int64_t imageTime = newest - step * 600;
      if (diskFrameKnown(imageTime)) continue;
      const size_t size = httpGet(diskFrameUrl(imageTime).c_str(), g_download, kDownloadMax, g_config.imageTimeoutS);
      // Échec (image pas encore publiée, mémoire pleine) : on attend avant de réessayer.
      g_nextDiskPrefetchMs = millis() + (size && diskFrameWrite(imageTime, size) ? 0 : 5UL * 60 * 1000);
      return;
    }
  }
  g_nextDiskPrefetchMs = millis() + 30 * 1000;  // tout est là : on revérifie dans 30 s
}

// Télécharge et décode une vue. L'image précédente reste à l'écran en cas d'échec.
bool fetchImage(int zoom, int stepsBack, double centerLat, double centerLon) {
  const int64_t now = time(nullptr);
  // Les images sont publiées avec une vingtaine de minutes de retard.
  const int64_t imageTime = ui::timeIsValid(now) ? (now / 600 - 3 - stepsBack) * 600 : 0;
  if (stepsBack > 0 && !imageTime) return false;  // sans heure, pas de voyage dans le temps
  // Disque du passé : la copie gardée en mémoire, sinon le serveur, en PNG léger, gardé ensuite.
  const bool pastDisk = zoom == 0 && stepsBack > 0;
  size_t size = pastDisk ? diskFrameRead(imageTime) : 0;
  if (!size && pastDisk) {
    size = httpGet(diskFrameUrl(imageTime).c_str(), g_download, kDownloadMax, g_config.imageTimeoutS);
    if (size) diskFrameWrite(imageTime, size);
  } else if (!size) {
    const std::string stamp = imageTime ? wmsTime(imageTime) : std::string();
    const std::string url = ui::zoomUrl(g_config, zoom, stamp, centerLat, centerLon);
    size = httpGet(url.c_str(), g_download, kDownloadMax, g_config.imageTimeoutS);
  }
  uint16_t* target = takeBuffer();
  if (!size || !target || !decodeInto(target, g_download, size)) {
    giveBuffer(target);
    if (pastDisk) {  // copie illisible : on l'oublie, elle sera retéléchargée
      char key[32];
      diskFrameKey(key, sizeof key, imageTime);
      cacheDrop(key);
    }
    logLine("image indisponible :", ui::zoomName(zoom));
    return false;
  }
  showBuffer(&g_zoomShown[zoom], target);
  g_fetched[zoom] = {true, centerLat, centerLon, stepsBack, millis()};
  xSemaphoreTake(g_lock, portMAX_DELAY);
  ui::EarthImage& image = g_pending.image[zoom];
  image.pixels = target;
  image.timeUnix = imageTime;
  image.centerLatDeg = centerLat;
  image.centerLonDeg = centerLon;
  image.stepsBack = stepsBack;
  g_pending.imageReady[zoom] = true;
  xSemaphoreGive(g_lock);
  if (stepsBack == 0) g_lastImageTime = imageTime ? imageTime : time(nullptr);
  return true;
}

// Rafraîchissement périodique des trois vues, en direct, autour du centre courant.
bool fetchImages() {
  bool allOk = true;
  for (int zoom = 0; zoom < ui::kZoomCount; zoom++) {
    // Inutile de reprendre une vue que l'interface vient de faire télécharger.
    const Fetched& have = g_fetched[zoom];
    const bool sameCenter = zoom == 0 || (have.centerLat == g_view.centerLatDeg && have.centerLon == g_view.centerLonDeg);
    if (have.valid && sameCenter && have.stepsBack == 0 && millis() - have.atMs < 60000) continue;
    allOk = fetchImage(zoom, 0, g_view.centerLatDeg, g_view.centerLonDeg) && allOk;
  }
  if (allOk) logLine("images à jour");
  return allOk;
}

// L'interface a changé de zoom, de centre ou d'heure : on télécharge la vue affichée,
// après un court silence pour ne pas suivre chaque cran de la couronne.
void serveView() {
  if (!g_viewPending || millis() - g_viewChangedMs < 400) return;
  g_viewPending = false;
  const int zoom = g_view.zoom;
  const Fetched& have = g_fetched[zoom];
  const bool sameCenter = zoom == 0 || (have.centerLat == g_view.centerLatDeg && have.centerLon == g_view.centerLonDeg);
  const bool fresh = millis() - have.atMs < g_config.imageRefreshS * 1000;
  if (have.valid && sameCenter && have.stepsBack == g_view.stepsBack && fresh) return;  // déjà la bonne image
  fetchImage(zoom, g_view.stepsBack, g_view.centerLatDeg, g_view.centerLonDeg);
}

// ------------------------------------------------------------------ vue sous l'ISS

bool fetchUnder() {
  const int64_t now = time(nullptr);
  UnderView view;
  if (g_satShown < 0 || !ui::timeIsValid(now) || !planUnderView(g_sats[g_satShown], now, &view)) return false;
  const std::string url = underUrl(view, kSize);
  const size_t size = httpGet(url.c_str(), g_download, kDownloadMax, 20);
  uint16_t* target = takeBuffer();
  if (!size || !target || !decodeInto(target, g_download, size)) {
    giveBuffer(target);
    // Le détail dit où chercher : réponse absente, message du serveur au lieu d'une image, ou image illisible.
    char detail[40];
    if (!size) snprintf(detail, sizeof detail, "(pas de réponse)");
    else if (g_download[0] == '<') snprintf(detail, sizeof detail, "(message du serveur, %u o)", unsigned(size));
    else snprintf(detail, sizeof detail, "(illisible, %u o)", unsigned(size));
    logLine("image sous l'ISS indisponible", detail);
    return false;
  }
  showBuffer(&g_underShown, target);
  xSemaphoreTake(g_lock, portMAX_DELAY);
  g_pending.under.pixels = target;
  g_pending.under.view = view;
  g_pending.underReady = true;
  xSemaphoreGive(g_lock);
  return true;
}

// ------------------------------------------------------------------ onglets en direct

void publishFeed(const ui::FeedImage& image) {
  xSemaphoreTake(g_lock, portMAX_DELAY);
  g_pending.feed = image;
  g_pending.feedReady = true;
  xSemaphoreGive(g_lock);
}

// Copie en mémoire de la dernière image reçue pour chaque vue (le fichier tel qu'il est arrivé) :
// en revenant sur une vue, on la montre aussitôt, en attendant la nouvelle. Les éclairs ont une
// seconde copie, le calque des éclairs. Le cache peut les oublier faute de place (voir plus bas).
const size_t kFeedCacheMax = 400 * 1024;  // une image plus lourde n'est pas gardée

void feedCacheKey(char* out, size_t n, int feedIndex, int viewIndex, const char* suffix) {
  snprintf(out, n, "feed_%d_%d%s", feedIndex, viewIndex, suffix);
}

// Décode la copie gardée d'une vue dans un tampon libre. Renvoie false s'il n'y en a pas.
bool loadFeedCache(const FeedView& view, ui::FeedImage* image) {
  char key[32];
  feedCacheKey(key, sizeof key, image->feed, image->view, "");
  int64_t imageTime = 0;
  size_t size = cacheGet(key, &imageTime, g_download, kDownloadMax);
  if (!size) return false;
  uint16_t* target = takeBuffer();
  bool ok = target && feed_decode::decode(&g_jpeg, g_png, g_download, size, view.fit, target);
  if (ok && view.source == FeedSource::WmsLightning) {
    feed_decode::darken(target);
    feedCacheKey(key, sizeof key, image->feed, image->view, "_o");
    int64_t overlayTime = 0;
    size = cacheGet(key, &overlayTime, g_download, kDownloadMax);
    LightningBins bins(g_config.home, feedBBox(g_config, view), kSize);
    ok = size && feed_decode::overlayLightning(g_png, g_download, size, target, &bins);
    if (ok) bins.result(image->bearings);
  }
  if (!ok) {
    giveBuffer(target);
    return false;
  }
  showBuffer(&g_feedShown, target);
  image->pixels = target;
  image->timeUnix = imageTime;
  image->updating = true;
  return true;
}

// Télécharge et décode une vue d'un onglet en direct dans un tampon libre.
bool fetchFeedImage(const FeedView& view, ui::FeedImage* image) {
  const int64_t now = time(nullptr);
  int64_t imageTime = feedImageTime(view, now);
  std::string url = feedUrl(g_config, view, imageTime);
  if (view.source == FeedSource::Epic) {
    // DSCOVR : une liste donne d'abord le nom et l'heure de la dernière image.
    const size_t listSize = httpGet(url.c_str(), g_download, kDownloadMax, 30);
    if (!listSize) return false;
    g_download[listSize] = 0;
    if (!epicLatest(reinterpret_cast<const char*>(g_download), &url, &imageTime)) return false;
  }
  if (url.empty()) return false;  // adresse datée, et l'heure n'est pas encore connue
  size_t size = httpGet(url.c_str(), g_download, kDownloadMax, g_config.imageTimeoutS);
  const bool wms = view.source == FeedSource::WmsBox || view.source == FeedSource::WmsLightning;
  if (!size && wms && imageTime) {
    // Le serveur refuse une heure qu'il n'a pas encore : on retente une demi-heure plus tôt.
    imageTime -= 1800;
    url = feedUrl(g_config, view, imageTime);
    size = httpGet(url.c_str(), g_download, kDownloadMax, g_config.imageTimeoutS);
  }
  if (!size) return false;
  // Himawari réutilise les mêmes noms de fichier chaque jour : une réponse de la veille est refusée.
  if (view.source == FeedSource::UrlByTime && g_httpDate && now - g_httpDate > 6 * 3600) return false;
  if (!imageTime) imageTime = g_httpDate;
  uint16_t* target = takeBuffer();
  if (!target || !feed_decode::decode(&g_jpeg, g_png, g_download, size, view.fit, target)) {
    giveBuffer(target);
    return false;
  }
  // La copie n'est gardée qu'une fois l'image complète (calque compris).
  char key[32];
  feedCacheKey(key, sizeof key, image->feed, image->view, "");
  const bool keep = size <= kFeedCacheMax && cachePut(key, imageTime, false, g_download, size);
  if (view.source == FeedSource::WmsLightning) {
    feed_decode::darken(target);
    size = httpGet(feedOverlayUrl(g_config, view, imageTime).c_str(), g_download, kDownloadMax, g_config.imageTimeoutS);
    LightningBins bins(g_config.home, feedBBox(g_config, view), kSize);
    if (!size || !feed_decode::overlayLightning(g_png, g_download, size, target, &bins)) {
      if (keep) cacheDrop(key);
      giveBuffer(target);
      return false;
    }
    bins.result(image->bearings);
    char overlay[36];
    feedCacheKey(overlay, sizeof overlay, image->feed, image->view, "_o");
    if (keep && (size > kFeedCacheMax || !cachePut(overlay, imageTime, false, g_download, size)))
      cacheDrop(key);  // sans calque à jour, la copie de cette vue ne servirait plus
  }
  showBuffer(&g_feedShown, target);
  image->pixels = target;
  image->timeUnix = imageTime;
  return true;
}

// Sert la vue que l'interface affiche : tout de suite après un changement (passé un court
// silence, pour ne pas suivre chaque appui), puis au rythme de l'onglet.
void serveFeed() {
  if (g_feed.feed < 0 || g_feed.feed >= kFeedCount) return;
  const Feed& f = feed(g_feed.feed);
  if (g_feed.view < 0 || g_feed.view >= f.count) return;
  const FeedView& view = f.views[g_feed.view];
  if (view.source == FeedSource::SharedDisk) return;  // l'interface réutilise le disque de la vue Terre
  const bool same = g_feedHave.valid && g_feedHave.feed == g_feed.feed && g_feedHave.view == g_feed.view;
  if (g_feedPending) {
    if (millis() - g_feedChangedMs < 400) return;
    g_feedPending = false;
    if (same && millis() - g_feedHave.atMs < f.refreshS * 1000) return;  // déjà la bonne image
  } else if (static_cast<int32_t>(millis() - g_feedNextMs) < 0) {
    return;
  }
  // En attendant la nouvelle image, on montre celle qu'on connaît déjà, marquée « mise à jour » :
  // celle qui est à l'écran si c'est la même vue, sinon la copie gardée en mémoire.
  bool shown = false;
  if (g_feedLast.pixels && g_feedLast.feed == g_feed.feed && g_feedLast.view == g_feed.view) {
    ui::FeedImage old = g_feedLast;
    old.updating = true;
    publishFeed(old);
    shown = true;
  } else {
    ui::FeedImage cached;
    cached.feed = g_feed.feed;
    cached.view = g_feed.view;
    if (loadFeedCache(view, &cached)) {
      publishFeed(cached);
      g_feedLast = cached;
      g_feedHave = {true, g_feed.feed, g_feed.view, millis() - f.refreshS * 1000};  // copie à renouveler
      shown = true;
    }
  }
  ui::FeedImage image;
  image.feed = g_feed.feed;
  image.view = g_feed.view;
  const bool ok = fetchFeedImage(view, &image);
  g_feedNextMs = millis() + (ok ? f.refreshS : 60) * 1000;  // réessai rapide après un échec
  if (ok) {
    g_feedHave = {true, g_feed.feed, g_feed.view, millis()};
    g_feedLast = image;
    publishFeed(image);
  } else {
    logLine("image indisponible :", view.label);
    if (shown) {  // on garde l'image connue, sans la mention « mise à jour »
      ui::FeedImage old = g_feedLast;
      old.updating = false;
      g_feedLast = old;
      publishFeed(old);
    } else if (!same) {  // rien à montrer pour cette vue : l'interface l'annonce
      g_feedHave.valid = false;  // l'image de l'autre vue n'est plus à l'écran
      image.failed = true;
      publishFeed(image);
    }
  }
}

// ------------------------------------------------------------------ équipage de l'ISS

bool loadCrew(const char* json) {
  Crew crew;
  if (!parseCrew(json, "ISS", &crew)) return false;
  xSemaphoreTake(g_lock, portMAX_DELAY);
  g_pending.crew = crew;
  g_pending.crewDirty = true;
  xSemaphoreGive(g_lock);
  return true;
}

bool fetchCrew() {
  const size_t size = httpGet(kCrewUrl, g_download, 4096, 20);
  if (!size) return false;
  g_download[size] = '\0';
  if (!loadCrew(reinterpret_cast<const char*>(g_download))) return false;
  File file = LittleFS.open(kCrewFile, "w");
  if (file) {
    file.write(g_download, size);
    file.close();
  }
  logLine("équipage de l'ISS à jour");
  return true;
}

// ------------------------------------------------------------------ ISS

void publishIss() {
  xSemaphoreTake(g_lock, portMAX_DELAY);
  g_pending.satellite = g_satShown >= 0 ? &g_sats[g_satShown] : nullptr;
  g_pending.hasPass = g_hasPass;
  g_pending.pass = g_pass;
  g_pending.issDirty = true;
  xSemaphoreGive(g_lock);
}

bool loadElements(const char* json) {
  OrbitalElements elements;
  if (!parseOmmJson(json, &elements) || elements.noradId != g_config.issNorad) return false;
  const int back = g_satShown == 0 ? 1 : 0;
  if (!g_sats[back].init(elements)) return false;
  g_satShown = back;
  g_hasPass = false;  // à recalculer avec les nouveaux éléments
  publishIss();
  return true;
}

void loadElementsFromFlash() {
  File file = LittleFS.open(kIssFile, "r");
  if (!file) return;
  const String json = file.readString();
  file.close();
  if (loadElements(json.c_str())) logLine("éléments ISS repris de la flash");
}

bool fetchElements() {
  char url[96];
  snprintf(url, sizeof url, "https://celestrak.org/NORAD/elements/gp.php?CATNR=%u&FORMAT=json",
           static_cast<unsigned>(g_config.issNorad));
  const size_t size = httpGet(url, g_download, 4096, 30);
  if (!size) return false;
  g_download[size] = '\0';
  if (!loadElements(reinterpret_cast<const char*>(g_download))) return false;
  File file = LittleFS.open(kIssFile, "w");
  if (file) {
    file.write(g_download, size);
    file.close();
  }
  logLine("éléments ISS à jour");
  return true;
}

void updatePass() {
  const int64_t now = time(nullptr);
  if (g_satShown < 0 || !ui::timeIsValid(now)) return;
  if (g_hasPass && now <= g_pass.setUnix) return;
  PassOptions options;
  options.visibleOnly = g_config.issVisibleOnly;
  if (options.visibleOnly) options.searchSeconds = 14 * 86400;
  g_hasPass = findNextPass(g_sats[g_satShown], g_config.home, now, options, &g_pass);
  publishIss();
  logLine(g_hasPass ? "prochain passage calculé" : "aucun passage trouvé");
}

// ------------------------------------------------------------------ tâche de fond

bool g_updating = false;
PortalAccess g_portal;  // nom et mot de passe du réseau de réglage, tirés à chaque ouverture
std::atomic<int> g_disconnectReason{0};  // raison de la dernière déconnexion de la box

void publishStatus() {
  static bool lastPortal = false, lastOnline = false, lastUpdating = false, first = true;
  const bool portal = g_wifiManager.getConfigPortalActive();
  const bool online = WiFi.status() == WL_CONNECTED;
  if (!first && portal == lastPortal && online == lastOnline && g_updating == lastUpdating) return;
  first = false;
  lastPortal = portal;
  lastOnline = online;
  lastUpdating = g_updating;
  xSemaphoreTake(g_lock, portMAX_DELAY);
  g_pending.status.portalActive = portal;
  g_pending.status.online = online;
  g_pending.status.updating = g_updating;
  strlcpy(g_pending.status.ssid, online ? WiFi.SSID().c_str() : "", sizeof g_pending.status.ssid);
  strlcpy(g_pending.status.accessCode, g_accessCode, sizeof g_pending.status.accessCode);
  strlcpy(g_pending.status.ip, online ? WiFi.localIP().toString().c_str() : "", sizeof g_pending.status.ip);
  strlcpy(g_pending.status.apName, g_portal.name, sizeof g_pending.status.apName);
  strlcpy(g_pending.status.apPassword, g_portal.password, sizeof g_pending.status.apPassword);
  g_pending.statusDirty = true;
  xSemaphoreGive(g_lock);
}

// ------------------------------------------------------------------ mise à jour à distance

// Un firmware reçu par le réseau démarre « à l'essai ». On ne le confirme qu'une fois la preuve
// faite qu'il sait encore se mettre à jour ; sinon le chargeur de démarrage revient à l'ancien.
void confirmFirmware(const char* why) {
  if (!g_pendingVerify) return;
  esp_ota_mark_app_valid_cancel_rollback();
  g_pendingVerify = false;
  logLine("firmware confirmé :", why);
}

void rollbackIfStuck() {
  if (!g_pendingVerify || millis() < kVerifyDeadlineMs) return;
  logLine("firmware non confirmé, retour à la version précédente");
  delay(200);
  esp_ota_mark_app_invalid_rollback_and_reboot();
}

bool installFirmware(const OtaManifest& manifest) {
  WiFiClientSecure client;
  client.setInsecure();  // sans risque ici : l'empreinte attendue vient d'un manifeste signé
  client.setTimeout(60);
  HTTPClient http;
  http.setTimeout(60000);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  if (!http.begin(client, manifest.url) || http.GET() != HTTP_CODE_OK) {
    http.end();
    return false;
  }
  const int size = http.getSize();
  if (size <= 0 || !Update.begin(size)) {
    http.end();
    return false;
  }
  mbedtls_sha256_context sha;
  mbedtls_sha256_init(&sha);
  mbedtls_sha256_starts_ret(&sha, 0);
  WiFiClient* stream = http.getStreamPtr();
  static uint8_t chunk[4096];
  int remaining = size;
  uint32_t lastData = millis();
  bool ok = true;
  while (remaining > 0 && ok) {
    const size_t available = stream->available();
    if (!available) {
      if (!http.connected() || millis() - lastData > 60000) ok = false;
      vTaskDelay(pdMS_TO_TICKS(5));
      continue;
    }
    const size_t got = stream->readBytes(chunk, min(available, min(sizeof chunk, static_cast<size_t>(remaining))));
    mbedtls_sha256_update_ret(&sha, chunk, got);
    ok = Update.write(chunk, got) == got;
    remaining -= got;
    lastData = millis();
  }
  http.end();
  uint8_t digest[32];
  mbedtls_sha256_finish_ret(&sha, digest);
  mbedtls_sha256_free(&sha);
  char hex[65];
  for (int i = 0; i < 32; i++) snprintf(hex + 2 * i, 3, "%02x", digest[i]);
  if (!ok || strcasecmp(hex, manifest.sha256) != 0) {
    Update.abort();
    logLine("mise à jour rejetée :", ok ? "empreinte incorrecte" : "téléchargement interrompu");
    return false;
  }
  return Update.end(true);
}

void checkForUpdate() {
  const char* url = CUPOLA_OTA_MANIFEST_URL;
  if (!url[0]) {
    confirmFirmware("pas d'adresse de mise à jour");
    return;
  }
  const size_t size = httpGet(url, g_download, 2048, 30);
  if (!size) {
    logLine("manifeste de mise à jour injoignable");
    return;
  }
  g_download[size] = '\0';
  OtaManifest manifest;
  if (!parseOtaManifest(reinterpret_cast<const char*>(g_download), &manifest)) {
    logLine("manifeste de mise à jour illisible");
    return;
  }
  confirmFirmware("manifeste joint");
  if (!shouldUpdate(CUPOLA_VERSION, manifest)) return;
  // La signature couvre la version et l'empreinte du firmware : sans elle, on n'installe rien.
  uint8_t signature[80];
  const int signatureLength = hexToBytes(manifest.signature, signature, sizeof signature);
  if (signatureLength <= 0 ||
      !otaSignatureValid(kOtaPublicKeyPem, otaSignedMessage(manifest).c_str(), signature, signatureLength)) {
    logLine("mise à jour refusée :", kOtaPublicKeyPem[0] ? "signature invalide" : "aucune clé publique dans ce firmware");
    return;
  }
  logLine("mise à jour vers", manifest.version);
  g_updating = true;
  publishStatus();
  vTaskDelay(pdMS_TO_TICKS(500));  // laisse l'écran « Mise à jour » s'afficher
  if (installFirmware(manifest)) {
    logLine("mise à jour installée, redémarrage");
    delay(500);
    ESP.restart();
  }
  g_updating = false;
  publishStatus();
}

// ------------------------------------------------------------------ page locale

void saveConfig() {
  File file = LittleFS.open(kConfigFile, "w");
  if (!file) return;
  file.print(settingsToJson(g_config).c_str());
  file.close();
}

// Les requêtes qui modifient l'objet doivent être en JSON : un site web tiers ne peut pas
// en envoyer vers le réseau local sans autorisation préalable, que la page n'accorde jamais.
// Elles demandent aussi le mot de passe affiché sur l'objet (menu rapide, page Réseau).
bool jsonPost() {
  if (!g_server.header("Content-Type").startsWith("application/json")) {
    g_server.send(415, "text/plain", "JSON attendu");
    return false;
  }
  if (!g_server.authenticate(kPageUser, g_accessCode)) {
    g_server.requestAuthentication(DIGEST_AUTH, "Cupola");
    return false;
  }
  return true;
}

std::atomic<float> g_ambientLux{-1};

void handleStatus() {
  char buf[680];
  snprintf(buf, sizeof buf,
           "{\"version\":\"%s\",\"pendingVerify\":%s,\"uptimeS\":%lu,\"time\":%lld,\"ssid\":\"%s\",\"rssi\":%d,"
           "\"ip\":\"%s\",\"heap\":%u,\"psram\":%u,\"imageTime\":%lld,\"issRise\":%lld,\"issVisible\":%s,\"lux\":%.1f,\"otaUrl\":\"%s\"}",
           CUPOLA_VERSION, g_pendingVerify ? "true" : "false", millis() / 1000UL, static_cast<long long>(time(nullptr)),
           WiFi.SSID().c_str(), WiFi.RSSI(), WiFi.localIP().toString().c_str(), ESP.getFreeHeap(), ESP.getFreePsram(),
           static_cast<long long>(g_lastImageTime), static_cast<long long>(g_hasPass ? g_pass.riseUnix : 0),
           g_hasPass && g_pass.visible ? "true" : "false", static_cast<double>(g_ambientLux.load()),
           CUPOLA_OTA_MANIFEST_URL);
  g_server.send(200, "application/json", buf);
}

void handleConfigPost() {
  if (!jsonPost()) return;
  Config updated = g_config;
  if (!settingsFromJson(g_server.arg("plain").c_str(), &updated)) {
    g_server.send(400, "text/plain", "valeur hors limites");
    return;
  }
  const bool moved = updated.home.latDeg != g_config.home.latDeg || updated.home.lonDeg != g_config.home.lonDeg ||
                     updated.issVisibleOnly != g_config.issVisibleOnly;
  g_config = updated;
  saveConfig();
  if (moved) g_hasPass = false;  // le prochain passage dépend du lieu
  xSemaphoreTake(g_lock, portMAX_DELAY);
  g_pending.config = g_config;
  g_pending.configDirty = true;
  xSemaphoreGive(g_lock);
  logLine("réglages modifiés");
  g_server.send(200, "application/json", "{}");
}

void startServer() {
  static const char* headers[] = {"Content-Type"};
  g_server.collectHeaders(headers, 1);
  g_server.on("/", HTTP_GET, [] { g_server.send_P(200, "text/html", kWebPage); });
  g_server.on("/api/status", HTTP_GET, handleStatus);
  g_server.on("/api/config", HTTP_GET, [] { g_server.send(200, "application/json", settingsToJson(g_config).c_str()); });
  g_server.on("/api/config", HTTP_POST, handleConfigPost);
  g_server.on("/api/log", HTTP_GET, [] { g_server.send(200, "text/plain; charset=utf-8", g_log.dump().c_str()); });
  g_server.on("/api/update", HTTP_POST, [] {
    if (!jsonPost()) return;
    g_otaRequested = true;
    g_server.send(200, "application/json", "{}");
  });
  g_server.on("/api/restart", HTTP_POST, [] {
    if (!jsonPost()) return;
    g_server.send(200, "application/json", "{}");
    delay(300);
    ESP.restart();
  });
  g_server.on("/api/wifi-reset", HTTP_POST, [] {
    if (!jsonPost()) return;
    g_server.send(200, "application/json", "{}");
    delay(300);
    g_wifiManager.resetSettings();
    ESP.restart();
  });
  g_server.begin();
}

// ------------------------------------------------------------------ réseau de réglage du Wi-Fi

// WiFiManager sait aussi recevoir un programme par sa page de réglage, et l'installe sans demander de
// signature. On prend ses deux adresses avant lui (le serveur garde la première inscrite) et on les
// refuse : le fichier reçu est jeté.
void refuseUnsignedFirmware() {
  for (const char* path : {R_update, R_updatedone})
    g_wifiManager.server->on(path, [] {
      g_wifiManager.server->send(403, "text/plain; charset=utf-8", "Cupola n'installe que ses mises à jour signées.");
    });
}

// Protection que la radio applique vraiment, pas celle qu'on lui a demandée.
bool portalIsProtected() {
  wifi_config_t config;
  return esp_wifi_get_config(WIFI_IF_AP, &config) == ESP_OK && config.ap.authmode != WIFI_AUTH_OPEN;
}

// Ouvre le réseau de réglage, avec un nom et un mot de passe neufs. Au démarrage (tryKnownWifi), il ne
// s'ouvre que si le Wi-Fi connu ne répond pas. À appeler radio allumée : le tirage de la puce n'est
// vraiment aléatoire qu'à cette condition.
void openPortal(bool tryKnownWifi) {
  g_portal = makePortalAccess([]() -> unsigned { return esp_random(); });
  if (tryKnownWifi) g_wifiManager.autoConnect(g_portal.name, g_portal.password);
  else g_wifiManager.startConfigPortal(g_portal.name, g_portal.password);
  if (g_wifiManager.getConfigPortalActive() && !portalIsProtected()) {
    g_wifiManager.stopConfigPortal();
    logLine("réseau de réglage refermé : il n'était pas protégé par le mot de passe");
  }
}

// Reprend ce que l'interface a demandé depuis le menu rapide.
void handleInbox(bool* serverRunning) {
  xSemaphoreTake(g_lock, portMAX_DELAY);
  const bool configDirty = g_inbox.configDirty, portal = g_inbox.portal, viewDirty = g_inbox.viewDirty;
  const bool feedDirty = g_inbox.feedDirty;
  const Config config = g_inbox.config;
  const ui::ViewRequest view = g_inbox.view;
  if (g_inbox.photoDirty) {
    g_photoWanted = g_inbox.photo;
    g_photoPending = true;
  }
  const ui::FeedRequest feedRequest = g_inbox.feed;
  g_inbox.configDirty = g_inbox.portal = g_inbox.viewDirty = g_inbox.photoDirty = g_inbox.feedDirty = false;
  xSemaphoreGive(g_lock);
  if (feedDirty) {
    g_feed = feedRequest;
    g_feedPending = true;
    g_feedChangedMs = millis();
  }
  if (viewDirty) {
    g_view = view;
    g_viewPending = true;
    g_viewChangedMs = millis();
  }
  if (configDirty) {
    g_config = config;
    saveConfig();
    logLine("réglages modifiés depuis le menu");
  }
  if (portal && !g_wifiManager.getConfigPortalActive()) {
    // Le portail utilise le même port que la page locale : on lui laisse la place.
    if (*serverRunning) g_server.stop();
    *serverRunning = false;
    openPortal(false);
    logLine("portail Wi-Fi rouvert depuis le menu");
  }
}

constexpr wifi_power_t kTxPower = WIFI_POWER_8_5dBm;

// Réseaux captés au démarrage, gardés pour être réaffichés pendant le portail : au démarrage, le
// moniteur série n'est en général pas encore ouvert.
String g_radioScan;

// Liste dans le moniteur série les réseaux que la carte capte, avec leur force : dit si la radio
// reçoit bien (un réseau proche doit être vers -40 à -60 dBm).

void logRadioScan() {
  const int count = WiFi.scanNetworks();
  char line[96];
  snprintf(line, sizeof line, "[radio] %d réseaux captés au démarrage\n", count);
  g_radioScan = line;
  for (int i = 0; i < count && i < 6; i++) {
    snprintf(line, sizeof line, "[radio]   %-32s %4d dBm  canal %d\n", WiFi.SSID(i).c_str(),
             static_cast<int>(WiFi.RSSI(i)), static_cast<int>(WiFi.channel(i)));
    g_radioScan += line;
  }
  WiFi.scanDelete();
  Serial.print(g_radioScan);
}

void task(void*) {
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(kHostname);
  WiFi.setAutoReconnect(true);
  // Trace dans le moniteur série ce qui se passe sur le point d'accès du portail : sans ces lignes,
  // un appareil qui s'y connecte sans recevoir d'adresse ne laisse aucune trace.
  WiFi.onEvent([](WiFiEvent_t event, WiFiEventInfo_t info) {
    // Raison d'un échec de connexion à la box : 15 ou 204 = mot de passe refusé, 201 = réseau introuvable.
    if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
      g_disconnectReason.store(info.wifi_sta_disconnected.reason);
      Serial.printf("[wifi] déconnecté de la box, raison %d\n", static_cast<int>(info.wifi_sta_disconnected.reason));
    }
    // Puissance d'émission réduite, réappliquée à chaque démarrage de la radio (elle revient sinon au
    // maximum). À pleine puissance, sur la carte, le réseau Cupola-XXXX restait invisible à 50 cm alors
    // que la carte le croyait actif. Réduire la puissance est le remède connu des antennes d'ESP32-S3
    // mal accordées ; à confirmer sur cette carte.
    if (event == ARDUINO_EVENT_WIFI_AP_START || event == ARDUINO_EVENT_WIFI_STA_START)
      WiFi.setTxPower(kTxPower);
    if (event == ARDUINO_EVENT_WIFI_AP_START) Serial.println("[portail] point d'accès démarré");
    if (event == ARDUINO_EVENT_WIFI_AP_STACONNECTED) Serial.println("[portail] un appareil se connecte");
    if (event == ARDUINO_EVENT_WIFI_AP_STAIPASSIGNED) Serial.println("[portail] adresse donnée à l'appareil");
    if (event == ARDUINO_EVENT_WIFI_AP_STADISCONNECTED) Serial.println("[portail] un appareil est parti");
  });
  WiFi.setTxPower(kTxPower);
  logRadioScan();
  g_wifiManager.setConfigPortalBlocking(false);
  g_wifiManager.setTitle("Cupola");
  g_wifiManager.setWiFiAPChannel(11);  // le canal 1 est souvent encombré par les box
  // Adresse du portail donnée explicitement : WiFiManager configure alors lui-même l'interface et
  // relance le serveur DHCP du point d'accès. Sans cela, sur la carte, les appareils se connectaient
  // au réseau Cupola-XXXX sans jamais recevoir d'adresse (169.254.x.x sous Windows).
  g_wifiManager.setAPStaticIPConfig(IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1), IPAddress(255, 255, 255, 0));
  g_wifiManager.setWebServerCallback(refuseUnsignedFirmware);
  std::vector<const char*> menu = {"wifi", "info", "exit"};  // sans le bouton « Update »
  g_wifiManager.setMenu(menu);
  g_wifiManager.setShowInfoUpdate(false);
  openPortal(true);  // se connecte au Wi-Fi connu, sinon ouvre le réseau de réglage

  bool servicesStarted = false, serverRunning = false;
  uint32_t nextImageMs = 0, nextIssTryMs = 0;
  uint32_t nextOtaMs = millis() + 60 * 1000;  // première recherche une minute après le démarrage
  uint32_t nextCrewMs = millis() + 30 * 1000;
  uint32_t nextUnderMs = 0;
  uint32_t nextPhotoIndexMs = millis() + 45 * 1000;

  uint32_t lastPortalTraceMs = 0;

  for (;;) {
    handleInbox(&serverRunning);
    g_wifiManager.process();
    const bool online = WiFi.status() == WL_CONNECTED;
    publishStatus();
    // Pertes et retours du Wi-Fi dans le journal, avec la raison donnée par la radio et la RAM interne.
    static bool wasOnline = false;
    if (servicesStarted && online != wasOnline) {
      char detail[64];
      if (online) snprintf(detail, sizeof detail, ": %s", WiFi.localIP().toString().c_str());
      else
        snprintf(detail, sizeof detail, "(raison %d, RAM interne %u Ko)", g_disconnectReason.load(),
                 unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024));
      logLine(online ? "de retour en ligne" : "Wi-Fi perdu", detail);
    }
    wasOnline = online;

    // Pendant le portail, un état toutes les 5 secondes : on le voit même en ouvrant le moniteur tard.
    if (g_wifiManager.getConfigPortalActive() && millis() - lastPortalTraceMs >= 5000) {
      lastPortalTraceMs = millis();
      static int traces = 0;
      if (traces++ % 6 == 0) Serial.print(g_radioScan);  // toutes les 30 secondes
      Serial.printf("[portail] %s (%s)  adresse %s  canal %d  appareils %d  mode %d  puissance %.1f dBm\n",
                    g_portal.name, portalIsProtected() ? "avec mot de passe" : "OUVERT À TOUS",
                    WiFi.softAPIP().toString().c_str(), static_cast<int>(WiFi.channel()), WiFi.softAPgetStationNum(),
                    static_cast<int>(WiFi.getMode()), WiFi.getTxPower() / 4.0);
    }

    if (online && !servicesStarted) {
      servicesStarted = true;
      configTzTime(g_config.timezone, "fr.pool.ntp.org", "pool.ntp.org");
      MDNS.begin(kHostname);
      MDNS.addService("http", "tcp", 80);
      ArduinoOTA.setHostname(kHostname);
      ArduinoOTA.setPassword(g_accessCode);
      ArduinoOTA.begin();
      startServer();
      serverRunning = true;
      logLine("en ligne :", WiFi.localIP().toString().c_str());
    }

    if (online) {
      ArduinoOTA.handle();
      if (servicesStarted && !serverRunning && !g_wifiManager.getConfigPortalActive()) {
        g_server.begin();  // le portail est refermé : la page locale reprend
        serverRunning = true;
      }
      if (serverRunning) g_server.handleClient();
      if (g_otaRequested || static_cast<int32_t>(millis() - nextOtaMs) >= 0) {
        g_otaRequested = false;
        checkForUpdate();
        nextOtaMs = millis() + (g_pendingVerify ? 60 * 1000 : kOtaCheckMs);  // on insiste tant que non confirmé
      }
      serveView();
      servePhoto();
      if (static_cast<int32_t>(millis() - nextPhotoIndexMs) >= 0)
        nextPhotoIndexMs = millis() + (fetchPhotoIndex() ? 24UL * 3600 : 30UL * 60) * 1000;
      const bool underWanted = g_underWanted;
      if (underWanted && static_cast<int32_t>(millis() - nextUnderMs) >= 0)
        nextUnderMs = millis() + (fetchUnder() ? kUnderRefreshS : 15) * 1000;  // réessai rapide après un échec
      serveFeed();
      const uint32_t nowMs = millis();
      // Pas de rafraîchissement périodique pendant qu'on regarde une image du passé, ni pendant
      // qu'on suit l'ISS ou un onglet en direct : le serveur des images MTG est lent (jusqu'à
      // 90 s par image, trois images) et retarderait la vue en cours.
      const bool feedWanted = g_feed.feed >= 0;
      if (!underWanted && !feedWanted && g_view.stepsBack == 0 && static_cast<int32_t>(nowMs - nextImageMs) >= 0) {
        const bool ok = fetchImages();
        nextImageMs = millis() + (ok ? g_config.imageRefreshS : 60) * 1000;  // réessai rapide après un échec
      }
      if (!underWanted && !feedWanted && !g_viewPending) prefetchDiskFrame();
      if (static_cast<int32_t>(millis() - nextCrewMs) >= 0)
        nextCrewMs = millis() + (fetchCrew() ? 24UL * 3600 : 30UL * 60) * 1000;
      const bool stale = !g_issFetched || millis() - g_issFetchedMs > 24UL * 3600 * 1000;
      if (stale && static_cast<int32_t>(millis() - nextIssTryMs) >= 0) {
        if (fetchElements()) {
          g_issFetched = true;
          g_issFetchedMs = millis();
        }
        nextIssTryMs = millis() + 10UL * 60 * 1000;
      }
    }
    rollbackIfStuck();
    updatePass();
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}

const char* resetReasonText() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "mise sous tension";
    case ESP_RST_SW: return "redémarrage demandé";
    case ESP_RST_PANIC: return "plantage";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT: return "chien de garde";
    case ESP_RST_BROWNOUT: return "chute de tension";
    default: return "autre cause";
  }
}

}  // namespace

void loadConfig(Config* config) {
  LittleFS.begin(true);
  removeOldCacheFiles();
  File file = LittleFS.open(kConfigFile, "r");
  if (!file) return;
  const String json = file.readString();
  file.close();
  settingsFromJson(json.c_str(), config);
}

void begin(const Config& config) {
  g_config = config;
  g_lock = xSemaphoreCreateMutex();
  g_cacheLock = xSemaphoreCreateMutex();
  for (int i = 0; i < kImageBuffers; i++) giveBuffer(static_cast<uint16_t*>(ps_malloc(kPixels * 2)));
  g_download = static_cast<uint8_t*>(ps_malloc(kDownloadMax + 1));
  for (int i = 0; i < 2; i++) g_photoIndex[i] = static_cast<PhotoRef*>(ps_malloc(sizeof(PhotoRef) * kPhotoCapacity));
  g_photoBuffer = static_cast<uint16_t*>(ps_malloc(kPixels * 2));
  g_png = new PNG();

  esp_ota_img_states_t state;
  g_pendingVerify = esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK &&
                    state == ESP_OTA_IMG_PENDING_VERIFY;
  logLine("démarrage, version " CUPOLA_VERSION " :", resetReasonText());
  if (g_pendingVerify) logLine("nouveau firmware à l'essai");

  // Mot de passe propre à cet objet, tiré au premier démarrage. Il n'est pas dans le firmware
  // (qui est public) mais dans la flash de la carte, et se lit sur l'écran.
  File access = LittleFS.open(kAccessFile, "r");
  if (access) {
    access.readBytes(g_accessCode, 8);
    access.close();
  }
  if (strlen(g_accessCode) != 8) {
    makeAccessCode([]() -> unsigned { return esp_random(); }, g_accessCode);
    access = LittleFS.open(kAccessFile, "w");
    if (access) {
      access.print(g_accessCode);
      access.close();
    }
  }
  g_view.centerLatDeg = g_config.home.latDeg;
  g_view.centerLonDeg = g_config.home.lonDeg;

  File crewFile = LittleFS.open(kCrewFile, "r");
  if (crewFile) {
    const String json = crewFile.readString();
    crewFile.close();
    loadCrew(json.c_str());
  }

  loadElementsFromFlash();
  loadPhotoIndexFromFlash();
#ifdef CUPOLA_NO_NET
  // Firmware de diagnostic (pio run -e matouch-sans-reseau) : ni Wi-Fi, ni téléchargement, ni écriture
  // en flash. Si l'écran reste propre ainsi, ses défauts viennent de l'activité réseau.
  logLine("diagnostic : réseau coupé");
#else
  xTaskCreatePinnedToCore(task, "net", 16384, nullptr, 1, nullptr, 0);
#endif
}

void updateConfig(const Config& config) {
  xSemaphoreTake(g_lock, portMAX_DELAY);
  g_inbox.config = config;
  g_inbox.configDirty = true;
  xSemaphoreGive(g_lock);
}

void setView(const ui::ViewRequest& view) {
  xSemaphoreTake(g_lock, portMAX_DELAY);
  g_inbox.view = view;
  g_inbox.viewDirty = true;
  xSemaphoreGive(g_lock);
}

void setUnderWanted(bool wanted) { g_underWanted = wanted; }

void requestPhoto(const PhotoRef& photo) {
  xSemaphoreTake(g_lock, portMAX_DELAY);
  g_inbox.photo = photo;
  g_inbox.photoDirty = true;
  xSemaphoreGive(g_lock);
}

void setFeed(const ui::FeedRequest& feed) {
  xSemaphoreTake(g_lock, portMAX_DELAY);
  g_inbox.feed = feed;
  g_inbox.feedDirty = true;
  xSemaphoreGive(g_lock);
}

void requestPortal() {
  xSemaphoreTake(g_lock, portMAX_DELAY);
  g_inbox.portal = true;
  xSemaphoreGive(g_lock);
}

void setAmbientLux(float lux) { g_ambientLux.store(lux); }

void releaseCache(size_t bytes) {
  if (!g_cacheLock) return;
  xSemaphoreTake(g_cacheLock, portMAX_DELAY);
  while (!g_cache.empty() && heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM) < bytes) cacheErase(0);
  xSemaphoreGive(g_cacheLock);
}

bool apply(ui::Host* host) {
  if (xSemaphoreTake(g_lock, 0) != pdTRUE) return false;  // occupé : on repassera au tour suivant
  bool configChanged = false;
  if (g_pending.configDirty) {
    host->config = g_pending.config;
    g_pending.configDirty = false;
    configChanged = true;
  }
  if (g_pending.statusDirty) {
    host->net = g_pending.status;
    g_pending.statusDirty = false;
  }
  for (int zoom = 0; zoom < ui::kZoomCount; zoom++) {
    if (!g_pending.imageReady[zoom]) continue;
    host->images[zoom] = g_pending.image[zoom];
    host->imageVersion++;
    g_pending.imageReady[zoom] = false;
  }
  if (g_pending.underReady) {
    host->under = g_pending.under;
    host->imageVersion++;
    g_pending.underReady = false;
  }
  if (g_pending.photosDirty) {
    host->photos = g_pending.photos;
    host->photoCount = g_pending.photoCount;
    g_pending.photosDirty = false;
  }
  if (g_pending.photoReady) {
    host->photo = g_pending.photo;
    host->imageVersion++;
    g_pending.photoReady = false;
  }
  if (g_pending.feedReady) {
    host->feedImage = g_pending.feed;
    host->feedVersion++;
    g_pending.feedReady = false;
  }
  if (g_pending.crewDirty) {
    host->crew = g_pending.crew;
    g_pending.crewDirty = false;
  }
  if (g_pending.issDirty) {
    host->iss.satellite = g_pending.satellite;
    host->iss.hasPass = g_pending.hasPass;
    host->iss.pass = g_pending.pass;
    g_pending.issDirty = false;
  }
  xSemaphoreGive(g_lock);
  return configChanged;
}

}  // namespace net
