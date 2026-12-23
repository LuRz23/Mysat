#include "json_lite.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace cupola {
namespace json {

const char* find(const char* text, const char* key) {
  char pattern[48];
  snprintf(pattern, sizeof pattern, "\"%s\"", key);
  const char* p = text;
  while ((p = strstr(p, pattern)) != nullptr) {
    p += strlen(pattern);
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    if (*p != ':') continue;  // c'était une valeur, pas une clé
    p++;
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    return p;
  }
  return nullptr;
}

bool readNumber(const char* text, const char* key, double* out) {
  const char* p = find(text, key);
  if (!p) return false;
  if (*p == '"') p++;  // certaines sources mettent les nombres entre guillemets
  char* end = nullptr;
  const double v = strtod(p, &end);
  if (end == p) return false;
  *out = v;
  return true;
}

bool readBool(const char* text, const char* key, bool* out) {
  const char* p = find(text, key);
  if (!p) return false;
  if (!strncmp(p, "true", 4)) *out = true;
  else if (!strncmp(p, "false", 5)) *out = false;
  else return false;
  return true;
}

bool readString(const char* text, const char* key, char* out, size_t size) {
  const char* p = find(text, key);
  if (!p || *p != '"') return false;
  p++;
  size_t n = 0;
  while (*p && *p != '"') {
    if (n + 1 >= size) return false;  // trop long : on refuse plutôt que de tronquer
    out[n++] = *p++;
  }
  if (*p != '"') return false;
  out[n] = '\0';
  return true;
}

}  // namespace json
}  // namespace cupola
