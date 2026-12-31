#include "portal.h"

#include <cstdio>
#include <cstring>

#include "crew.h"

namespace cupola {

PortalAccess makePortalAccess(unsigned (*random)()) {
  PortalAccess access;
  snprintf(access.name, sizeof access.name, "Cupola-%04X", random() & 0xFFFFu);
  // Douze caractères et non huit : celui qui enregistrerait la connexion du téléphone pourrait
  // essayer tous les mots de passe de huit caractères en quelques jours, et y lire celui de la box.
  char a[9], b[9];
  makeAccessCode(random, a);
  makeAccessCode(random, b);
  snprintf(access.password, sizeof access.password, "%.4s-%.4s-%.4s", a, a + 4, b);
  return access;
}

std::string wifiQrText(const char* name, const char* password) {
  if (strlen(password) < 8) return "";
  return std::string("WIFI:T:WPA;S:") + name + ";P:" + password + ";;";
}

}  // namespace cupola
