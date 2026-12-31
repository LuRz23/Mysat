// Interface LVGL de l'objet. Ne dépend pas du matériel : le même code tourne
// sur la carte et dans le simulateur PC.
#pragma once
#include <cstdint>
#include <cstdlib>

#include "config.h"
#include "crew.h"
#include "feeds.h"
#include "mode_manager.h"
#include "orbit.h"
#include "passes.h"
#include "photo.h"
#include "under.h"
#include "wms.h"

namespace cupola {
namespace ui {

constexpr int kScreenSize = 480;
constexpr int kZoomCount = 3;  // disque complet, Europe, France

struct RingFrame {
  uint8_t rgb[24][3];
};

// Image de la Terre déjà décodée en RGB565, 480x480.
struct EarthImage {
  const uint16_t* pixels = nullptr;
  int64_t timeUnix = 0;  // heure de prise de vue
  double centerLatDeg = 0, centerLonDeg = 0;  // centre de la vue (vues zoomées)
  int stepsBack = 0;     // nombre de pas de 10 min dans le passé par rapport à la dernière image
};

// Ce que la vue Terre demande à la plateforme : quel zoom elle affiche, où centrer les vues
// zoomées, et de combien remonter dans le temps. `version` change à chaque nouvelle demande.
struct ViewRequest {
  int zoom = 0;
  double centerLatDeg = 0, centerLonDeg = 0;
  int stepsBack = 0;
  uint32_t version = 0;
};
constexpr int kMaxStepsBack = 18;  // trois heures

// Image de la Terre sous l'ISS, déjà décodée en RGB565, 480x480, et la vue qu'elle montre.
struct UnderImage {
  const uint16_t* pixels = nullptr;
  UnderView view;
};

// Photo d'astronaute déjà décodée et recadrée en RGB565, 480x480.
struct PhotoImage {
  const uint16_t* pixels = nullptr;
  PhotoRef ref;
};

// Onglets en direct (canaux MTG, Soleil, Terres) : la vue que l'interface veut afficher.
// feed = -1 quand aucun de ces onglets n'est à l'écran : la plateforme ne télécharge alors rien.
struct FeedRequest {
  int feed = -1;
  int view = 0;
  uint32_t version = 0;
};

// Dernière image livrée pour ces onglets. En changeant de vue, la plateforme livre d'abord la copie
// qu'elle a gardée de cette vue (updating = true), puis la nouvelle dès qu'elle arrive.
struct FeedImage {
  const uint16_t* pixels = nullptr;  // RGB565, 480x480
  int feed = -1, view = -1;          // la vue à laquelle l'image (ou l'échec) correspond
  bool failed = false;               // le téléchargement de cette vue a échoué
  bool updating = false;             // image déjà connue, la nouvelle est en cours de téléchargement
  int64_t timeUnix = 0;              // heure de l'image, 0 si inconnue
  uint8_t bearings[24] = {};         // éclairs : activité par direction vue de la maison (0 à 255)
};

// Suivi de l'ISS : le satellite et son prochain passage, calculés par la plateforme
// (en tâche de fond sur la carte, car la recherche de passage est coûteuse).
struct IssState {
  const Satellite* satellite = nullptr;
  bool hasPass = false;
  Pass pass;
};

// État du réseau, tenu à jour par la plateforme.
struct NetStatus {
  bool portalActive = false;  // l'objet attend qu'on lui donne un Wi-Fi (son réseau de réglage est ouvert)
  char apName[24] = "";       // nom de ce réseau de réglage
  char apPassword[16] = "";   // et son mot de passe, neuf à chaque ouverture
  bool online = false;
  bool updating = false;      // une mise à jour du firmware est en cours d'installation
  char ssid[33] = "";
  char ip[16] = "";
  char accessCode[12] = "";   // mot de passe de la page locale, affiché dans le menu
};

// Demandes de l'interface à la plateforme, qui les remet à false une fois traitées.
struct Requests {
  bool saveConfig = false;  // les réglages ont changé depuis le menu : à enregistrer
  bool sleepNow = false;    // éteindre écran et anneau jusqu'à la prochaine action
  bool wifiPortal = false;  // rouvrir le portail de configuration Wi-Fi
};

// Avant la première synchronisation (NTP ou RTC), l'horloge est en 1970.
inline bool timeIsValid(int64_t unixSeconds) { return unixSeconds > 1700000000; }

// Ce que la plateforme (carte ou simulateur) fournit à l'interface.
struct Host {
  Config config;
  int64_t nowUnix = 0;
  RingFrame ring{};              // rempli par le mode actif, à pousser vers les LED
  EarthImage images[kZoomCount];
  uint32_t imageVersion = 0;     // à incrémenter quand une image change
  ViewRequest view;              // rempli par l'interface
  UnderImage under;              // change aussi imageVersion
  bool underWanted = false;      // le mode « Sous l'ISS » est à l'écran : images à tenir à jour (rempli par l'interface)
  const PhotoRef* photos = nullptr;  // index des photos d'astronautes, vide s'il n'a jamais été reçu
  int photoCount = 0;
  PhotoRef photoRequest;         // photo à télécharger (remplie par l'interface)
  uint32_t photoRequestVersion = 0;  // change à chaque nouvelle demande
  PhotoImage photo;              // dernière photo reçue ; change aussi imageVersion
  FeedRequest feedRequest;       // rempli par l'interface
  FeedImage feedImage;
  uint32_t feedVersion = 0;      // à incrémenter quand feedImage change
  Crew crew;                     // équipage de l'ISS, vide si inconnu
  bool nightlight = false;       // la veilleuse est allumée (rempli par l'interface)
  IssState iss;
  NetStatus net;
  Requests requests;
  const char* version = "";
  // Allocation des gros tampons (la carte du ciel prend 460 Ko) : la carte fournit la PSRAM.
  void* (*allocLarge)(size_t) = malloc;
};

const char* zoomName(int zoom);
// URL de l'image à télécharger pour un niveau de zoom.
// Les vues zoomées sont centrées sur (centerLatDeg, centerLonDeg).
std::string zoomUrl(const Config& config, int zoom, const std::string& time, double centerLatDeg, double centerLonDeg);

// Crée les modes et les enregistre dans le gestionnaire. LVGL doit être initialisé.
void begin(Host* host, ModeManager* modes);

// Ouvre ou ferme le menu rapide (appui long sur la couronne).
void toggleMenu();

// À appeler régulièrement : donne la main à l'écran de configuration Wi-Fi quand il le faut,
// ou au mode ISS avant un passage visible, puis la rend.
void supervise(ModeManager* modes);

}  // namespace ui
}  // namespace cupola
