// Grandes villes du monde, pour le mode « Sous l'ISS » : lesquelles montrer sur l'image,
// et laquelle la station va survoler. La table est générée par tools/make_city_data.py.
#pragma once
#include <cstdint>

#include "orbit.h"
#include "under.h"

namespace cupola {

struct City {
  int16_t lat100, lon100;    // centièmes de degré
  uint16_t populationK;      // milliers d'habitants (agglomération)
  const char* name;          // nom français, en UTF-8
};

extern const int kCityCount;
extern const City kCities[];  // triées de la plus peuplée à la moins peuplée

constexpr double kCityRangeKm = 250.0;  // en deçà, la station « survole » la ville

struct CityInView {
  const City* city;
  int x, y;
};

// Les plus grandes villes visibles dans la vue, au plus `maxCount`. Elles sont choisies dans la
// zone libre de l'écran rond (ni sous les bandeaux, ni au bord) et assez espacées pour être nommées.
int citiesInView(const UnderView& view, int sizePx, int maxCount, CityInView* out);

struct CityAhead {
  const City* city = nullptr;
  int seconds = 0;  // délai avant le survol ; 0 = survol en cours
};

// Prochaine grande ville survolée dans les dix minutes. Renvoie false s'il n'y en a pas.
bool nextCityOnTrack(const Satellite& iss, int64_t nowUnix, CityAhead* out);

}  // namespace cupola
