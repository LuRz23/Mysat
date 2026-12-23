// Réseau en tâche de fond (cœur 0) : Wi-Fi, heure, images, éléments orbitaux,
// page locale, mises à jour. L'interface (cœur 1) n'est jamais bloquée :
// elle récupère les résultats avec apply().
#pragma once
#include "ui.h"

namespace net {

// Monte la flash et charge les réglages enregistrés. À appeler avant de créer l'interface.
void loadConfig(cupola::Config* config);

// Lance la tâche de fond, avec les réglages de départ.
void begin(const cupola::Config& config);

// À appeler depuis la boucle d'interface : recopie dans `host` ce qui vient d'arriver.
// Renvoie true si les réglages ont changé (l'écran en cours est alors à reconstruire).
bool apply(cupola::ui::Host* host);

// Réglages modifiés depuis l'objet lui-même (menu rapide) : à reprendre et à enregistrer.
void updateConfig(const cupola::Config& config);

// La vue Terre a changé de zoom, de centre ou d'heure : à télécharger sans attendre.
void setView(const cupola::ui::ViewRequest& view);

// Le mode « Sous l'ISS » est à l'écran (ou ne l'est plus) : ses images sont à tenir à jour.
void setUnderWanted(bool wanted);

// L'interface veut voir cette photo d'astronaute : à télécharger sans attendre.
void requestPhoto(const cupola::PhotoRef& photo);

// Un onglet en direct a changé de vue, ou n'est plus à l'écran : à servir sans attendre.
void setFeed(const cupola::ui::FeedRequest& feed);

// Rouvre le portail de configuration Wi-Fi (menu rapide).
void requestPortal();

// Lumière mesurée par le capteur VEML7700, affichée sur la page locale (négative = pas de capteur).
void setAmbientLux(float lux);

// Rend au système de la PSRAM prise par le cache des images, jusqu'à ce qu'un bloc de `bytes`
// octets d'un seul tenant soit libre. Pour une grosse allocation qui vient d'échouer.
void releaseCache(size_t bytes);

}  // namespace net
