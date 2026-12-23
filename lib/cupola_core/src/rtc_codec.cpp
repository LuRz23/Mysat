#include "rtc_codec.h"

namespace cupola {

namespace {
uint8_t toBcd(int v) { return static_cast<uint8_t>((v / 10) << 4 | (v % 10)); }
int fromBcd(uint8_t v) { return (v >> 4) * 10 + (v & 0x0F); }

// Jours depuis le 1er janvier 1970 pour une date civile, et l'inverse.
int64_t daysFromCivil(int y, int m, int d) {
  y -= m <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = static_cast<unsigned>(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097LL + static_cast<int64_t>(doe) - 719468;
}
void civilFromDays(int64_t z, int* y, int* m, int* d) {
  z += 719468;
  const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
  const unsigned doe = static_cast<unsigned>(z - era * 146097);
  const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const unsigned mp = (5 * doy + 2) / 153;
  *d = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
  *m = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
  *y = static_cast<int>(yoe + era * 400 + (*m <= 2));
}
}  // namespace

void rtcEncode(int64_t t, uint8_t r[7]) {
  const int64_t days = t / 86400;
  const int secs = static_cast<int>(t % 86400);
  int y, m, d;
  civilFromDays(days, &y, &m, &d);
  r[0] = toBcd(secs % 60);
  r[1] = toBcd(secs / 60 % 60);
  r[2] = toBcd(secs / 3600);                       // bit 6 à 0 = mode 24 h
  r[3] = static_cast<uint8_t>((days + 4) % 7 + 1);  // 1 = dimanche (le 1er janvier 1970 était un jeudi)
  r[4] = toBcd(d);
  r[5] = toBcd(m);
  r[6] = toBcd(y - 2000);
}

bool rtcDecode(const uint8_t r[7], int64_t* out) {
  for (int i = 0; i < 7; i++)
    if (i != 3 && ((r[i] & 0x0F) > 9)) return false;
  const int sec = fromBcd(r[0] & 0x7F), min = fromBcd(r[1] & 0x7F);
  if (r[2] & 0x40) return false;  // mode 12 h : pas le nôtre, on ne fait pas confiance
  const int hour = fromBcd(r[2] & 0x3F);
  const int day = fromBcd(r[4] & 0x3F), month = fromBcd(r[5] & 0x1F), year = 2000 + fromBcd(r[6]);
  if (sec > 59 || min > 59 || hour > 23 || day < 1 || day > 31 || month < 1 || month > 12) return false;
  if (year < 2026) return false;  // une DS3231 neuve ou sans pile démarre en 2000
  *out = daysFromCivil(year, month, day) * 86400 + hour * 3600 + min * 60 + sec;
  return true;
}

}  // namespace cupola
