#include "crew.h"

#include <cstring>
#include <string>

#include "json_lite.h"

namespace cupola {

namespace {
// Recopie du texte UTF-8 en ne gardant que ce que la police contient (U+0020 à U+00FF).
void copyLatin(const char* in, char* out, size_t size) {
  size_t n = 0;
  const unsigned char* p = reinterpret_cast<const unsigned char*>(in);
  while (*p && n + 3 < size) {
    if (*p < 0x80) {
      out[n++] = static_cast<char>(*p++);
    } else if ((*p == 0xC2 || *p == 0xC3) && (p[1] & 0xC0) == 0x80) {
      out[n++] = static_cast<char>(*p++);
      out[n++] = static_cast<char>(*p++);
    } else {
      out[n++] = '?';
      p++;
      while ((*p & 0xC0) == 0x80) p++;  // saute la fin du caractère
    }
  }
  out[n] = '\0';
}
}  // namespace

bool parseCrew(const char* text, const char* craft, Crew* out) {
  const char* people = json::find(text, "people");
  if (!people || *people != '[') return false;
  Crew crew;
  for (const char* p = people + 1; *p && *p != ']';) {
    const char* open = strchr(p, '{');
    const char* end = strchr(p, ']');
    if (!open || (end && end < open)) break;
    const char* close = strchr(open, '}');
    if (!close) return false;
    const std::string object(open, close + 1);
    char itsCraft[24], name[96];
    if (json::readString(object.c_str(), "craft", itsCraft, sizeof itsCraft) &&
        json::readString(object.c_str(), "name", name, sizeof name) && !strcmp(itsCraft, craft) &&
        crew.count < Crew::kMax) {
      copyLatin(name, crew.names[crew.count++], Crew::kNameLength);
    }
    p = close + 1;
  }
  *out = crew;
  return true;
}

void makeAccessCode(unsigned (*random)(), char out[9]) {
  static const char alphabet[] = "abcdefghjkmnpqrstuvwxyz23456789";
  for (int i = 0; i < 8; i++) out[i] = alphabet[random() % (sizeof alphabet - 1)];
  out[8] = '\0';
}

}  // namespace cupola
