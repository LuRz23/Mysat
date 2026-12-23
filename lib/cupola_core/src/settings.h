// Réglages modifiables depuis la page locale, enregistrés en JSON.
#pragma once
#include <string>

#include "config.h"

namespace cupola {

std::string settingsToJson(const Config& config);

// Applique les clés présentes dans `json` (les autres gardent leur valeur).
// Renvoie false, sans rien modifier, si une valeur est hors limites.
bool settingsFromJson(const char* json, Config* config);

// Vrai si `hour` (0-23, heure locale) tombe dans la plage de veille, qui peut enjamber minuit.
bool isNightHour(int hour, int startHour, int endHour);

}  // namespace cupola
