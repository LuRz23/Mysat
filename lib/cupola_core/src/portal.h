// Réseau de réglage du Wi-Fi (écran « Bonjour ! ») : son nom, son mot de passe, et le QR code
// qui les porte. Jusqu'à la version 0.1.0, ce réseau n'avait pas de mot de passe.
#pragma once
#include <string>

namespace cupola {

// Le nom et le mot de passe sont neufs à chaque ouverture du réseau et ne se lisent que sur l'écran.
// Le nom change avec le mot de passe : un téléphone déjà venu essaierait sinon l'ancien.
struct PortalAccess {
  char name[12] = "";      // « Cupola-3F2A »
  char password[15] = "";  // « kp7w-3nxa-9tqm », tirets compris
};

PortalAccess makePortalAccess(unsigned (*random)());

// Texte du QR code « rejoindre un réseau Wi-Fi », que l'appareil photo des téléphones comprend.
// Vide si le mot de passe est trop court pour protéger le réseau (moins de 8 caractères).
std::string wifiQrText(const char* name, const char* password);

}  // namespace cupola
