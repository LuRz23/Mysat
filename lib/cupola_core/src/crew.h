// Équipage en orbite, lu au format du service Open Notify :
//   {"people":[{"craft":"ISS","name":"Prénom Nom"}, ...],"number":N,"message":"success"}
#pragma once
#include <cstddef>

namespace cupola {

struct Crew {
  static constexpr int kMax = 14;
  static constexpr int kNameLength = 40;
  int count = 0;
  char names[kMax][kNameLength];
};

// Garde les personnes dont le vaisseau est `craft`. Renvoie false si le texte n'a pas le format attendu.
// Les caractères hors de l'alphabet latin courant (que la police ne sait pas dessiner) sont remplacés par « ? ».
bool parseCrew(const char* json, const char* craft, Crew* out);

// Code d'accès de 8 caractères faciles à recopier (ni 0/o, ni 1/l/i), tiré avec `random`.
void makeAccessCode(unsigned (*random)(), char out[9]);

}  // namespace cupola
