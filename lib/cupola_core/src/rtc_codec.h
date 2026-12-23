// Conversion entre l'heure Unix (UTC) et les 7 registres d'heure d'une DS3231 (format BCD).
#pragma once
#include <cstdint>

namespace cupola {

// Registres 0x00 à 0x06 : secondes, minutes, heures (24 h), jour de semaine, jour, mois, année-2000.
void rtcEncode(int64_t unixSeconds, uint8_t registers[7]);

// Renvoie false si les registres ne forment pas une date plausible (horloge jamais réglée, pile vide).
bool rtcDecode(const uint8_t registers[7], int64_t* unixSeconds);

}  // namespace cupola
