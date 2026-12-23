// Onglets d'images scientifiques en direct : les autres canaux de MTG et ses éclairs,
// le Soleil (SDO, SOHO) et la Terre vue par les autres satellites (GOES, Himawari, DSCOVR).
// Ce fichier décrit les vues et construit leurs adresses ; il ne dépend pas du matériel.
#pragma once
#include <cstdint>
#include <string>

#include "config.h"
#include "wms.h"

namespace cupola {

// Passage d'une image source carrée à l'écran : on garde le carré (srcX, srcY, srcSize) de la
// source et on le ramène à dstSize pixels, centré dans l'écran. Le reste de l'écran est noir.
struct Fit {
  int16_t srcX = 0, srcY = 0, srcSize = 480;
  int16_t dstSize = 480;
  bool halfScale = false;   // image JPEG décodée à l'échelle 1/2 (srcX, srcY, srcSize sont à cette échelle)
  int16_t maskRadius = 0;   // > 0 : tout ce qui est plus loin du centre de l'écran passe en noir
  int16_t blackFromY = 480; // lignes de l'écran à noircir à partir de celle-ci (bandeau de la source)
};

enum class FeedSource {
  WmsBox,        // couche EUMETView sur l'Europe, centrée sur la maison
  WmsLightning,  // idem, assombrie, avec les éclairs du Lightning Imager par-dessus
  SharedDisk,    // le disque complet déjà téléchargé pour la vue Terre
  Url,           // adresse fixe, toujours la dernière image
  UrlByTime,     // adresse où « HHMM » est remplacé par l'heure UTC de l'image (pas de 10 min)
  Epic,          // DSCOVR/EPIC : une liste JSON donne le nom de la dernière image
};

struct FeedView {
  const char* label;   // nom affiché en haut de l'écran
  const char* credit;  // source affichée en bas
  FeedSource source;
  const char* ref;     // nom de couche ou adresse
  bool png;            // couche à demander en PNG (JPEG progressif sinon, illisible sur la carte)
  bool wide;           // WMS : vue large Europe-Afrique au lieu de la vue Europe
  Fit fit;
  uint8_t r, g, b;     // couleur de la vue sur l'anneau
  float lonDeg;        // « Terres » : longitude du satellite ; kLonSun = du côté du Soleil
  uint8_t lagSteps = 0;  // WMS : retard de publication en pas de 10 min (0 = 3 pas, le cas courant)
  bool dayOnly = false;  // canal fait de lumière visible : noir quand il fait nuit sur la zone
};
constexpr float kLonSun = 1000.0f;

struct Feed {
  const char* name;  // nom du mode
  const FeedView* views;
  int count;
  uint32_t refreshS;
};

constexpr int kFeedCount = 3;
constexpr int kFeedChannels = 0, kFeedSun = 1, kFeedEarths = 2;
const Feed& feed(int index);

// Emprise des vues WMS d'un onglet.
BBox feedBBox(const Config& config, const FeedView& view);

// Heure de l'image à demander pour les sources datées (WMS, UrlByTime), 0 si l'heure est inconnue.
int64_t feedImageTime(const FeedView& view, int64_t nowUnix);

// Adresse de l'image. Pour WmsLightning, c'est le fond ; les éclairs viennent de feedOverlayUrl.
// Pour Epic, c'est la liste JSON : l'adresse de l'image vient ensuite de epicLatest.
std::string feedUrl(const Config& config, const FeedView& view, int64_t imageTime);
std::string feedOverlayUrl(const Config& config, const FeedView& view, int64_t imageTime);

// Lit la liste EPIC et donne l'adresse et l'heure de la dernière image.
bool epicLatest(const char* json, std::string* url, int64_t* timeUnix);

// Date d'un en-tête HTTP (« Thu, 10 Dec 2026 22:23:06 GMT ») en secondes Unix.
bool parseHttpDate(const char* text, int64_t* unixSeconds);

// Cap (0 = nord, 90 = est) du grand cercle allant d'un point à un autre.
double bearingDeg(double fromLatDeg, double fromLonDeg, double toLatDeg, double toLonDeg);

// Écrit dans l'écran (RGB565, screenSize x screenSize) les blocs de pixels que livre un décodeur,
// en appliquant un Fit au plus proche voisin. Les blocs peuvent arriver dans n'importe quel ordre.
class FitWriter {
 public:
  FitWriter(const Fit& fit, uint16_t* screen, int screenSize);
  // Bloc de la source : coin (x, y), taille (w, h), `stride` pixels par ligne dans `pixels`.
  void block(const uint16_t* pixels, int x, int y, int w, int h, int stride);
  // À appeler une fois l'image décodée : applique le masque rond et le bandeau noir.
  void finish();
  static void clear(uint16_t* screen, int screenSize);

 private:
  // Colonne (ou ligne) de la source, comptée depuis le bord du carré gardé, pour le pixel d.
  int sourceOf(int d) const { return (2 * d + 1) * fit_.srcSize / (2 * fit_.dstSize); }
  Fit fit_;
  uint16_t* screen_;
  int size_, offset_;
};

// Répartit les éclairs d'une image par direction vue de la maison, sur 24 secteurs de 15°.
class LightningBins {
 public:
  LightningBins(const Observer& home, const BBox& box, int sizePx) : home_(home), box_(box), size_(sizePx) {}
  void add(int x, int y, int weight);
  // Part de chaque secteur, de 0 à 255 (255 = le secteur le plus actif). Renvoie le poids total.
  uint32_t result(uint8_t out[24]) const;

 private:
  Observer home_;
  BBox box_;
  int size_;
  uint32_t bins_[24] = {};
};

}  // namespace cupola
