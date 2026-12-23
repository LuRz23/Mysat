// Lecture minimale de JSON « à plat » : retrouve une valeur par sa clé.
// Suffit pour les réponses Celestrak, le manifeste de mise à jour et les réglages.
#pragma once
#include <cstddef>

namespace cupola {
namespace json {

// Pointeur sur le début de la valeur associée à `"key":`, ou nullptr.
const char* find(const char* text, const char* key);
bool readNumber(const char* text, const char* key, double* out);
bool readBool(const char* text, const char* key, bool* out);
// Chaîne sans séquences d'échappement (suffisant pour des URL, noms et dates).
bool readString(const char* text, const char* key, char* out, size_t size);

}  // namespace json
}  // namespace cupola
