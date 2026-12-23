// Mise à jour à distance : lecture du manifeste et décision.
// Manifeste attendu :
//   {"version":"0.2.0","url":"https://.../firmware.bin","sha256":"<64 hex>","signature":"<hex>"}
// La signature (ECDSA P-256, format DER en hexadécimal) porte sur le texte renvoyé par
// otaSignedMessage : elle lie la version à l'empreinte, ce qui empêche de faire passer un
// ancien firmware pour une version plus récente.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

namespace cupola {

struct OtaManifest {
  char version[16] = "";
  char url[200] = "";
  char sha256[65] = "";
  char signature[160] = "";
};

bool parseOtaManifest(const char* json, OtaManifest* out);

// Texte exact couvert par la signature : "cupola-ota:<version>:<sha256 en minuscules>".
std::string otaSignedMessage(const OtaManifest& manifest);

// Convertit de l'hexadécimal en octets. Renvoie le nombre d'octets, ou -1 si le texte est invalide
// ou trop long pour `capacity`.
int hexToBytes(const char* hex, uint8_t* out, size_t capacity);

// Compare deux versions « a.b.c » : négatif, nul ou positif comme strcmp.
int compareVersions(const char* a, const char* b);

// On ne met à jour que vers une version strictement plus récente (jamais de retour arrière
// par le réseau, ce qui évite aussi de boucler sur la même version).
inline bool shouldUpdate(const char* current, const OtaManifest& manifest) {
  return compareVersions(manifest.version, current) > 0;
}

}  // namespace cupola
