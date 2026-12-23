// Capteur de lumière ambiante VEML7700 (Adafruit 4162, I2C 0x10) : calculs sans matériel.
// La lecture I2C elle-même est dans src/main.cpp ; ici, la conversion en lux, le choix du
// gain, le lissage et le passage lux -> luminosités, testés sur PC (test/test_ambient).
#pragma once
#include <cstdint>

namespace cupola {

// Gains disponibles, du plus sensible au moins sensible (temps d'intégration fixe : 100 ms).
enum class VemlGain : uint8_t { X2, X1, Quarter, Eighth };

// Valeur à écrire dans le registre de configuration 0x00 (capteur allumé, 100 ms, sans alerte).
uint16_t vemlConfigWord(VemlGain gain);

// Lux correspondant à une lecture brute du registre 0x04, correction de non-linéarité comprise.
double vemlLux(uint16_t raw, VemlGain gain);

// Gain à utiliser pour la lecture suivante : plus sensible dans le noir, moins en plein jour.
VemlGain vemlNextGain(uint16_t raw, VemlGain gain);

// Lissage et décision : une mesure par seconde environ.
class AmbientLight {
 public:
  void update(double lux);
  bool valid() const { return valid_; }
  double lux() const;                  // valeur lissée
  bool dark() const { return dark_; }  // pièce dans le noir (avec hystérésis)
  // 0 dans le noir complet, 1 dans une pièce bien éclairée ; échelle logarithmique, comme l'œil.
  double level() const;

  static constexpr double kDarkBelowLux = 3;   // on considère la lumière éteinte en dessous
  static constexpr double kLightAboveLux = 10;  // et rallumée au-dessus
  static constexpr double kFullLux = 400;       // à partir de là, luminosités maximales

 private:
  bool valid_ = false;
  bool dark_ = false;
  double logLux_ = 0;  // log10(lux + 1), lissé
};

// Ramène un réglage maximal à l'éclairage : `level` 0 donne `floor`, 1 donne `max`.
int scaleBrightness(int max, int floor, double level);

}  // namespace cupola
