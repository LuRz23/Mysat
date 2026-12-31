// Simulateur sans fenêtre : fait tourner l'interface réelle et écrit des captures.
//   sim urls <unix> [dir]      affiche « fichier URL » pour chaque image à télécharger
//   sim epic <liste.json>      affiche l'adresse de la dernière image DSCOVR d'après la liste
//   sim render <unix> <dir>    lit <dir>/*.raw (RGB565) et écrit <dir>/<scène>.ppm + .ring
#include <lvgl.h>

#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <cstring>
#include <string>
#include <vector>

#include "cities.h"
#include "cupola_tick.h"
#include "feed_decode.h"
#include "feeds.h"
#include "mode_manager.h"
#include "orbit.h"
#include "passes.h"
#include "photo.h"
#include "ui.h"

using namespace cupola;

static uint32_t g_tickMs = 0;
uint32_t cupola_tick_ms(void) { return g_tickMs; }

static const int kSize = ui::kScreenSize;
static std::vector<lv_color_t> g_frame(kSize * kSize);
static std::vector<lv_color_t> g_drawBuf(kSize * kSize);

static void flush(lv_disp_drv_t* drv, const lv_area_t* area, lv_color_t* px) {
  for (int y = area->y1; y <= area->y2; y++)
    for (int x = area->x1; x <= area->x2; x++) g_frame[y * kSize + x] = *px++;
  lv_disp_flush_ready(drv);
}

static ui::Host g_host;
static ModeManager g_modes;

static void run(int ms) {
  for (int i = 0; i < ms / 5; i++) {
    g_tickMs += 5;
    g_modes.tick(g_tickMs);
    lv_timer_handler();
  }
}

static void capture(const std::string& dir, const char* scene) {
  ui::supervise(&g_modes);  // comme la boucle du firmware : consignes et prises de main
  run(200);
  const std::string base = dir + "/" + scene;
  FILE* f = fopen((base + ".ppm").c_str(), "wb");
  fprintf(f, "P6\n%d %d\n255\n", kSize, kSize);
  for (const lv_color_t& c : g_frame) {
    const uint32_t rgb = lv_color_to32(c);
    const uint8_t px[3] = {uint8_t(rgb >> 16), uint8_t(rgb >> 8), uint8_t(rgb)};
    fwrite(px, 1, 3, f);
  }
  fclose(f);
  f = fopen((base + ".ring").c_str(), "w");
  for (int i = 0; i < g_host.config.ring.ledCount; i++)
    fprintf(f, "%d %d %d\n", g_host.ring.rgb[i][0], g_host.ring.rgb[i][1], g_host.ring.rgb[i][2]);
  fclose(f);
  printf("%s : %s\n", scene, g_modes.current()->name());
}

static std::vector<uint16_t> g_pixels[ui::kZoomCount];
static std::vector<uint16_t> g_pastPixels;
static const int kPastSteps = 12;  // la scène « remonter le temps » montre l'Europe deux heures plus tôt

static bool loadRaw(const std::string& path, std::vector<uint16_t>* out) {
  FILE* f = fopen(path.c_str(), "rb");
  if (!f) return false;
  out->resize(kSize * kSize);
  const bool ok = fread(out->data(), 2, kSize * kSize, f) == size_t(kSize * kSize);
  fclose(f);
  return ok;
}

// ISS : éléments réels si <dir>/iss.json existe, sinon orbite de démonstration.
static bool issElements(const std::string& dir, int64_t now, OrbitalElements* elements) {
  if (FILE* f = fopen((dir + "/iss.json").c_str(), "rb")) {
    std::string json(8192, '\0');
    json.resize(fread(&json[0], 1, json.size(), f));
    fclose(f);
    if (parseOmmJson(json.c_str(), elements)) return true;
  }
  // Orbite de type ISS (éléments publics de 2008 recalés sur aujourd'hui) : géométrie
  // réaliste, mais les heures de passage ne sont PAS celles de la vraie station.
  elements->noradId = 25544;
  elements->epochUnix = static_cast<double>(now);
  elements->meanMotionRevPerDay = 15.72125391;
  elements->eccentricity = 0.0006703;
  elements->inclinationDeg = 51.6416;
  elements->raanDeg = 247.4627;
  elements->argPerigeeDeg = 130.5360;
  elements->meanAnomalyDeg = 325.0288;
  elements->bstar = -0.11606e-4;
  return false;
}

// Mode « Sous l'ISS » : deux instants à montrer dans les 24 heures, l'un de jour et l'autre de
// nuit, choisis au-dessus de régions habitées et à l'approche d'une grande ville.
// La plateforme demande l'image quarante secondes avant l'instant montré.
static const int kUnderFetchLeadS = 40;
static void underScenes(const Satellite& iss, int64_t now, int64_t* dayUnix, int64_t* nightUnix) {
  *dayUnix = *nightUnix = 0;
  for (int minute = 0; minute < 24 * 60 && !(*dayUnix && *nightUnix); minute++) {
    const int64_t at = now + minute * 60;
    UnderView view;
    if (!planUnderView(iss, at - kUnderFetchLeadS, &view)) return;
    int64_t* scene = view.night ? nightUnix : dayUnix;
    CityInView cities[5];
    CityAhead next;
    if (*scene || citiesInView(view, kSize, 5, cities) < 4) continue;
    if (nextCityOnTrack(iss, at, &next) && next.seconds > 30) *scene = at;
  }
}

// Index des photos d'astronautes : <dir>/photos.txt, copie de hosting/photos/index.txt.
static std::vector<PhotoRef> g_photos(3000);
static int loadPhotoIndex(const std::string& dir) {
  FILE* f = fopen((dir + "/photos.txt").c_str(), "rb");
  if (!f) return 0;
  std::string text(400000, '\0');
  text.resize(fread(&text[0], 1, text.size(), f));
  fclose(f);
  return parsePhotoIndex(text.c_str(), g_photos.data(), static_cast<int>(g_photos.size()));
}

// Premier instant, dans les trois jours, où la station passe de jour tout près d'une photo de l'index.
static int64_t photoScene(const Satellite& iss, int64_t now, int photoCount, PhotoRef* photo) {
  for (int64_t at = now; at < now + 3 * 86400; at += 20) {
    Vec3 p;
    UnderView view;
    if (!iss.positionEcef(static_cast<double>(at), &p) || !planUnderView(iss, at, &view) || view.night) continue;
    double lat, lon;
    subPoint(p, &lat, &lon);
    if (const PhotoRef* found = nearestPhoto(g_photos.data(), photoCount, lat, lon, 150)) {
      *photo = *found;
      return at;
    }
  }
  return 0;
}

static std::vector<uint8_t> readFile(const std::string& path) {
  std::vector<uint8_t> data;
  if (FILE* f = fopen(path.c_str(), "rb")) {
    fseek(f, 0, SEEK_END);
    data.resize(ftell(f));
    fseek(f, 0, SEEK_SET);
    if (fread(data.data(), 1, data.size(), f) != data.size()) data.clear();
    fclose(f);
  }
  return data;
}

// Onglets en direct : nom du fichier téléchargé pour une vue ("feed-1-2.bin", "feed-0-4-eclairs.bin").
static std::string feedFile(int f, int v, const char* suffix = "") {
  return "feed-" + std::to_string(f) + "-" + std::to_string(v) + suffix;
}

// Joue le rôle de la tâche réseau : décode le fichier de la vue demandée avec le code de la carte.
static std::vector<uint16_t> g_feedPixels(kSize * kSize);
static void serveFeed(const std::string& dir, int64_t now) {
  static JPEGDEC jpeg;
  static PNG png;
  static uint32_t served = 0;
  const ui::FeedRequest& request = g_host.feedRequest;
  if (request.version == served || request.feed < 0) return;
  served = request.version;
  const FeedView& view = feed(request.feed).views[request.view];
  if (view.source == FeedSource::SharedDisk) return;
  ui::FeedImage image;
  image.feed = request.feed;
  image.view = request.view;
  const std::string base = dir + "/" + feedFile(request.feed, request.view);
  const std::vector<uint8_t> data = readFile(base + ".bin");
  bool ok = !data.empty() && feed_decode::decode(&jpeg, &png, data.data(), data.size(), view.fit, g_feedPixels.data());
  if (ok && view.source == FeedSource::WmsLightning) {
    feed_decode::darken(g_feedPixels.data());
    const std::vector<uint8_t> overlay = readFile(base + "-eclairs.bin");
    LightningBins bins(g_host.config.home, feedBBox(g_host.config, view), kSize);
    ok = feed_decode::overlayLightning(&png, overlay.data(), overlay.size(), g_feedPixels.data(), &bins);
    printf("  eclairs : poids total %u\n", bins.result(image.bearings));
  }
  if (ok) {
    image.pixels = g_feedPixels.data();
    image.timeUnix = feedImageTime(view, now);
    // Sources sans heure dans l'adresse : le script a noté l'en-tête Last-Modified, ou l'heure EPIC.
    const std::vector<uint8_t> stamp = readFile(base + ".date");
    const std::string text(stamp.begin(), stamp.end());
    if (!image.timeUnix && !parseHttpDate(text.c_str(), &image.timeUnix)) image.timeUnix = atoll(text.c_str());
  } else {
    image.failed = true;
  }
  printf("  %s : %s\n", view.label, ok ? "decodee" : "ECHEC");
  g_host.feedImage = image;
  g_host.feedVersion++;
}

int main(int argc, char** argv) {
  if (argc == 3 && !strcmp(argv[1], "epic")) {
    const std::vector<uint8_t> json = readFile(argv[2]);
    std::string url;
    int64_t when = 0;
    if (!epicLatest(std::string(json.begin(), json.end()).c_str(), &url, &when)) return 1;
    printf("%s %lld\n", url.c_str(), static_cast<long long>(when));
    return 0;
  }
  if (argc < 3) {
    fprintf(stderr, "usage: sim urls <unix> | sim render <unix> <dir>\n");
    return 2;
  }
  setenv("TZ", g_host.config.timezone, 1);
  tzset();
  const int64_t now = atoll(argv[2]);
  // Les images sont publiées avec une vingtaine de minutes de retard : on vise 3 pas en arrière.
  const int64_t imageTime = (now / 600 - 3) * 600;

  const Observer home = g_host.config.home;
  if (!strcmp(argv[1], "urls")) {
    for (int z = 0; z < ui::kZoomCount; z++)
      printf("zoom%d.raw %s\n", z, ui::zoomUrl(g_host.config, z, wmsTime(imageTime), home.latDeg, home.lonDeg).c_str());
    printf("zoom1_past.raw %s\n",
           ui::zoomUrl(g_host.config, 1, wmsTime(imageTime, kPastSteps), home.latDeg, home.lonDeg).c_str());
    OrbitalElements elements;
    issElements(argc > 3 ? argv[3] : ".", now, &elements);
    Satellite iss;
    iss.init(elements);
    int64_t dayUnix, nightUnix;
    underScenes(iss, now, &dayUnix, &nightUnix);
    UnderView view;
    if (dayUnix && planUnderView(iss, dayUnix - kUnderFetchLeadS, &view))
      printf("under_day.raw %s\n", underUrl(view, kSize).c_str());
    if (nightUnix && planUnderView(iss, nightUnix - kUnderFetchLeadS, &view))
      printf("under_night.raw %s\n", underUrl(view, kSize).c_str());
    PhotoRef photo;
    const int64_t photoUnix = photoScene(iss, now, loadPhotoIndex(argc > 3 ? argv[3] : "."), &photo);
    if (photoUnix && planUnderView(iss, photoUnix - kUnderFetchLeadS, &view)) {
      printf("under_photo.raw %s\n", underUrl(view, kSize).c_str());
      printf("photo.native %s\n", photoUrl(photo).c_str());  // gardée à sa taille : le simulateur la recadre
    }
    // Onglets en direct : fichiers bruts, décodés ensuite par le simulateur comme sur la carte.
    for (int f = 0; f < kFeedCount; f++)
      for (int v = 0; v < feed(f).count; v++) {
        const FeedView& view = feed(f).views[v];
        if (view.source == FeedSource::SharedDisk) continue;
        const int64_t t = feedImageTime(view, now);
        printf("%s%s %s\n", feedFile(f, v).c_str(), view.source == FeedSource::Epic ? ".epic" : ".bin",
               feedUrl(g_host.config, view, t).c_str());
        if (view.source == FeedSource::WmsLightning)
          printf("%s %s\n", feedFile(f, v, "-eclairs.bin").c_str(), feedOverlayUrl(g_host.config, view, t).c_str());
      }
    return 0;
  }
  if (argc < 4) return 2;
  const std::string dir = argv[3];

  for (int z = 0; z < ui::kZoomCount; z++) {
    if (!loadRaw(dir + "/zoom" + std::to_string(z) + ".raw", &g_pixels[z])) continue;
    g_host.images[z].pixels = g_pixels[z].data();
    g_host.images[z].timeUnix = imageTime;
    g_host.images[z].centerLatDeg = home.latDeg;
    g_host.images[z].centerLonDeg = home.lonDeg;
  }
  const bool havePast = loadRaw(dir + "/zoom1_past.raw", &g_pastPixels);

  lv_init();
  static lv_disp_draw_buf_t drawBuf;
  lv_disp_draw_buf_init(&drawBuf, g_drawBuf.data(), nullptr, kSize * kSize);
  static lv_disp_drv_t drv;
  lv_disp_drv_init(&drv);
  drv.hor_res = kSize;
  drv.ver_res = kSize;
  drv.flush_cb = flush;
  drv.draw_buf = &drawBuf;
  lv_disp_drv_register(&drv);

  g_host.nowUnix = now;
  ui::begin(&g_host, &g_modes);
  g_modes.begin(g_tickMs);

  capture(dir, "1-vue-disque");
  g_modes.click(g_tickMs);  // prise en main : cadre ambre, consigne
  capture(dir, "1-vue-disque-prise-en-main");
  g_modes.click(g_tickMs);
  capture(dir, "2-vue-europe");
  g_modes.click(g_tickMs);
  capture(dir, "3-vue-france");

  // Remonter le temps : retour sur l'Europe (toujours en main), puis couronne en arrière.
  g_modes.click(g_tickMs);
  g_modes.click(g_tickMs);
  g_modes.rotate(-kPastSteps, g_tickMs);
  printf("demande de la vue : zoom %d, %d pas en arriere\n", g_host.view.zoom, g_host.view.stepsBack);
  if (havePast && g_host.view.stepsBack == kPastSteps) {  // la plateforme livre l'image demandée
    g_host.images[1].pixels = g_pastPixels.data();
    g_host.images[1].timeUnix = imageTime - kPastSteps * 600;
    g_host.images[1].stepsBack = kPastSteps;
    g_host.imageVersion++;
  }
  capture(dir, "e-remonter-le-temps");
  printf("appui long, sortie de la prise en main : %d\n", g_modes.back(g_tickMs));  // retour au direct
  g_host.images[1].pixels = g_pixels[1].data();
  g_host.images[1].timeUnix = imageTime;
  g_host.images[1].stepsBack = 0;
  g_host.imageVersion++;

  // Glisser le doigt déplace la vue ; en attendant la nouvelle image, l'ancienne est décalée.
  const bool panned = g_modes.drag(-120, 60, g_tickMs);
  printf("glissement utilise : %d, nouveau centre %.2f N %.2f E\n", panned, g_host.view.centerLatDeg, g_host.view.centerLonDeg);
  capture(dir, "f-vue-deplacee");
  g_host.view.centerLatDeg = home.latDeg;
  g_host.view.centerLonDeg = home.lonDeg;
  g_modes.click(g_tickMs);  // prise en main
  g_modes.click(g_tickMs);  // France
  g_modes.click(g_tickMs);  // disque
  g_modes.back(g_tickMs);
  printf("glissement sur le disque utilise : %d\n", g_modes.drag(-120, 60, g_tickMs));
  g_modes.rotate(1, g_tickMs);
  capture(dir, "4-mon-satellite");

  OrbitalElements elements;
  const bool real = issElements(dir, now, &elements);
  printf("ISS : %s\n", real ? "elements reels" : "orbite de demonstration");
  static Satellite iss;
  iss.init(elements);
  PassOptions options;
  g_host.iss.satellite = &iss;
  g_host.iss.hasPass = findNextPass(iss, g_host.config.home, now, options, &g_host.iss.pass);
  if (g_host.iss.hasPass && g_host.iss.pass.riseUnix <= now) {
    // Un passage est en cours : pour montrer l'écran d'attente, on se place juste après.
    g_host.nowUnix = g_host.iss.pass.setUnix + 900;
    g_host.iss.hasPass = findNextPass(iss, g_host.config.home, g_host.nowUnix, options, &g_host.iss.pass);
  }

  g_modes.rotate(1, g_tickMs);
  capture(dir, "6-iss-attente");

  // Équipage (noms fictifs pour la capture : le simulateur n'interroge pas le service).
  parseCrew("{\"people\":[{\"craft\":\"ISS\",\"name\":\"Prénom Nom 1\"},{\"craft\":\"ISS\",\"name\":\"Prénom Nom 2\"},"
            "{\"craft\":\"ISS\",\"name\":\"Prénom Nom 3\"},{\"craft\":\"ISS\",\"name\":\"Prénom Nom 4\"}]}",
            "ISS", &g_host.crew);
  g_modes.click(g_tickMs);
  capture(dir, "g-iss-equipage");
  g_modes.click(g_tickMs);

  // Sous l'ISS : de jour puis de nuit, avec l'image que la plateforme aurait téléchargée.
  {
    const int64_t before = g_host.nowUnix;
    int64_t dayUnix, nightUnix;
    underScenes(iss, now, &dayUnix, &nightUnix);
    static std::vector<uint16_t> underPixels[2];
    g_modes.rotate(1, g_tickMs);
    capture(dir, "i-sous-iss-hors-ligne");
    const struct { int64_t at; const char* file; const char* scene; } scenes[2] = {
        {dayUnix, "/under_day.raw", "j-sous-iss-jour"}, {nightUnix, "/under_night.raw", "k-sous-iss-nuit"}};
    for (int i = 0; i < 2; i++) {
      if (!scenes[i].at || !loadRaw(dir + scenes[i].file, &underPixels[i])) continue;
      g_host.nowUnix = scenes[i].at;
      planUnderView(iss, scenes[i].at - kUnderFetchLeadS, &g_host.under.view);
      g_host.under.pixels = underPixels[i].data();
      g_host.imageVersion++;
      capture(dir, scenes[i].scene);
      int seconds = 0;
      bool sunrise = false;
      const bool found = nextGroundSunEvent(iss, scenes[i].at, &seconds, &sunrise);
      printf("  %s : %lld, soleil : %s dans %d s\n", scenes[i].scene, (long long)scenes[i].at,
             !found ? "aucun evenement" : sunrise ? "lever" : "coucher", seconds);
    }
    // Photo d'astronaute : la carte l'annonce, un appui la demande, la plateforme la livre.
    const int photoCount = loadPhotoIndex(dir);
    PhotoRef near;
    const int64_t photoUnix = photoScene(iss, now, photoCount, &near);
    static std::vector<uint16_t> mapPixels, nativePixels, photoPixels(kSize * kSize);
    int photoW = 0, photoH = 0;
    if (FILE* f = fopen((dir + "/photo.size").c_str(), "r")) {
      if (fscanf(f, "%d %d", &photoW, &photoH) != 2) photoW = photoH = 0;
      fclose(f);
    }
    printf("sous l'ISS : %d photos dans l'index\n", photoCount);
    if (photoUnix && photoW > 0 && loadRaw(dir + "/under_photo.raw", &mapPixels)) {
      g_host.photos = g_photos.data();
      g_host.photoCount = photoCount;
      g_host.nowUnix = photoUnix;
      planUnderView(iss, photoUnix - kUnderFetchLeadS, &g_host.under.view);
      g_host.under.pixels = mapPixels.data();
      g_host.imageVersion++;
      capture(dir, "l-sous-iss-photo-proposee");
      g_modes.click(g_tickMs);
      printf("photo demandee : %s (version %u), attendue : %s\n", g_host.photoRequest.id,
             static_cast<unsigned>(g_host.photoRequestVersion), near.id);
      capture(dir, "m-photo-en-cours");
      nativePixels.resize(photoW * photoH);
      FILE* f = fopen((dir + "/photo.native").c_str(), "rb");
      const bool read = f && fread(nativePixels.data(), 2, nativePixels.size(), f) == nativePixels.size();
      if (f) fclose(f);
      if (read) {
        cropScaleRgb565(nativePixels.data(), photoW, photoH, photoPixels.data(), kSize);
        g_host.photo.pixels = photoPixels.data();
        g_host.photo.ref = g_host.photoRequest;
        g_host.imageVersion++;
        capture(dir, "n-photo-astronaute");
      }
      g_modes.click(g_tickMs);  // un second appui revient à la carte
      capture(dir, "o-retour-a-la-carte");
    }
    printf("sous l'ISS : images demandees pendant que le mode est a l'ecran : %d\n", g_host.underWanted);
    g_modes.rotate(-1, g_tickMs);
    printf("sous l'ISS : et apres l'avoir quitte : %d\n", g_host.underWanted);
    g_host.nowUnix = before;
  }

  // Prochain passage visible : on revient sur la vue Terre et on laisse l'ISS prendre la main.
  options.visibleOnly = true;
  options.searchSeconds = 30 * 86400;
  Pass seen;
  if (findNextPass(iss, g_host.config.home, now, options, &seen)) {
    g_modes.rotate(-2, g_tickMs);
    g_host.iss.pass = seen;
    g_host.nowUnix = seen.riseUnix - 200;
    ui::supervise(&g_modes);
    capture(dir, "7-iss-alerte");
    g_host.nowUnix = seen.peakUnix - 45;
    ui::supervise(&g_modes);
    capture(dir, "8-iss-passage");
    g_host.nowUnix = seen.setUnix + 5;
    ui::supervise(&g_modes);
    printf("apres le passage : %s\n", g_modes.current()->name());
  }

  // Mode « Mon satellite » pendant une éclipse d'équinoxe (23/09/2026 23:20 UTC).
  g_host.iss.hasPass = false;
  g_modes.rotate(1, g_tickMs);
  g_host.nowUnix = 1790205600;
  capture(dir, "5-mon-satellite-eclipse");

  // Premier démarrage : pas de Wi-Fi connu, l'écran de configuration prend la main.
  g_host.net.portalActive = true;
  strcpy(g_host.net.apName, "Cupola-3F2A");
  strcpy(g_host.net.apPassword, "kp7w-3nxa-9tqm");
  ui::supervise(&g_modes);
  capture(dir, "0-wifi");

  g_host.net.portalActive = false;
  g_host.net.updating = true;
  ui::supervise(&g_modes);
  capture(dir, "9-mise-a-jour");

  // Menu rapide (appui long), puis sa page réseau.
  g_host.net.updating = false;
  g_host.net.online = true;
  strcpy(g_host.net.ssid, "Maison");
  strcpy(g_host.net.ip, "192.168.1.42");
  strcpy(g_host.net.accessCode, "kp7w3nxa");
  g_host.version = "0.1.1";
  ui::toggleMenu();
  ui::supervise(&g_modes);
  g_modes.rotate(1, g_tickMs);
  capture(dir, "a-menu");
  g_modes.rotate(2, g_tickMs);
  g_modes.click(g_tickMs);
  capture(dir, "b-menu-reseau");
  g_modes.click(g_tickMs);
  g_modes.rotate(-1, g_tickMs);
  g_modes.click(g_tickMs);  // « Veilleuse »
  ui::supervise(&g_modes);
  capture(dir, "h-veilleuse");
  printf("veilleuse allumee : %d\n", g_host.nightlight);
  g_modes.click(g_tickMs);  // un appui l'éteint
  ui::supervise(&g_modes);
  printf("apres la veilleuse : %s, allumee : %d\n", g_modes.current()->name(), g_host.nightlight);

  // Carte du ciel, ce soir à 22 h (heure de Paris en hiver), puis sans les tracés.
  g_host.nowUnix = (now / 86400) * 86400 + 21 * 3600;
  g_modes.rotate(3, g_tickMs);
  capture(dir, "c-carte-du-ciel");
  g_modes.click(g_tickMs);
  capture(dir, "d-carte-du-ciel-sans-traces");

  // Onglets en direct : chaque vue, avec son image réelle décodée comme sur la carte.
  g_host.nowUnix = now;
  g_host.net.online = true;
  static const char* letters[kFeedCount] = {"m", "s", "t"};
  for (int f = 0; f < kFeedCount; f++) {
    g_modes.rotate(1, g_tickMs);
    g_modes.click(g_tickMs);  // prise en main : la couronne choisit la vue
    for (int v = 0; v < feed(f).count; v++) {
      if (v) g_modes.rotate(1, g_tickMs);
      serveFeed(dir, now);
      const std::string scene = std::string(letters[f]) + "-" + std::to_string(f + 1) + std::to_string(v + 1);
      if (v == 1) capture(dir, (scene + "-anneau-indicateur").c_str());  // l'arc qui montre la vue choisie
      run(2200);
      capture(dir, scene.c_str());
    }
    g_modes.back(g_tickMs);  // rend la couronne pour passer à l'onglet suivant
  }
  // Image déjà connue, la nouvelle en cours de téléchargement : la mention « Mise à jour ».
  g_host.feedImage.pixels = g_feedPixels.data();
  g_host.feedImage.failed = false;
  g_host.feedImage.updating = true;
  g_host.feedVersion++;
  run(200);
  capture(dir, "u-direct-mise-a-jour");
  // Sans réseau et sans image : l'onglet le dit.
  g_host.feedImage = ui::FeedImage();
  g_host.feedVersion++;
  g_host.net.online = false;
  capture(dir, "u-direct-hors-ligne");
  return 0;
}
