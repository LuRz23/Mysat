#include "ota.h"

#include <cctype>
#include <cstdio>
#include <cstring>

#include "json_lite.h"

namespace cupola {

bool parseOtaManifest(const char* text, OtaManifest* out) {
  OtaManifest m;
  if (!json::readString(text, "version", m.version, sizeof m.version)) return false;
  if (!json::readString(text, "url", m.url, sizeof m.url)) return false;
  if (!json::readString(text, "sha256", m.sha256, sizeof m.sha256)) return false;
  if (!json::readString(text, "signature", m.signature, sizeof m.signature)) return false;
  uint8_t der[80];
  if (hexToBytes(m.signature, der, sizeof der) < 8) return false;
  if (strncmp(m.url, "https://", 8) != 0) return false;
  if (strlen(m.sha256) != 64) return false;
  for (const char* p = m.sha256; *p; p++)
    if (!isxdigit(static_cast<unsigned char>(*p))) return false;
  int a, b, c;
  if (sscanf(m.version, "%d.%d.%d", &a, &b, &c) != 3) return false;
  *out = m;
  return true;
}

std::string otaSignedMessage(const OtaManifest& m) {
  std::string message = std::string("cupola-ota:") + m.version + ":";
  for (const char* p = m.sha256; *p; p++) message += static_cast<char>(tolower(static_cast<unsigned char>(*p)));
  return message;
}

int hexToBytes(const char* hex, uint8_t* out, size_t capacity) {
  const size_t length = strlen(hex);
  if (length % 2 != 0 || length / 2 > capacity) return -1;
  for (size_t i = 0; i < length / 2; i++) {
    unsigned value;
    if (!isxdigit(static_cast<unsigned char>(hex[2 * i])) || !isxdigit(static_cast<unsigned char>(hex[2 * i + 1]))) return -1;
    sscanf(hex + 2 * i, "%2x", &value);
    out[i] = static_cast<uint8_t>(value);
  }
  return static_cast<int>(length / 2);
}

int compareVersions(const char* a, const char* b) {
  int va[3] = {0, 0, 0}, vb[3] = {0, 0, 0};
  sscanf(a, "%d.%d.%d", &va[0], &va[1], &va[2]);
  sscanf(b, "%d.%d.%d", &vb[0], &vb[1], &vb[2]);
  for (int i = 0; i < 3; i++)
    if (va[i] != vb[i]) return va[i] < vb[i] ? -1 : 1;
  return 0;
}

}  // namespace cupola
