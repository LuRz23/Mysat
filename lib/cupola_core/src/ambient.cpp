#include "ambient.h"

#include <cmath>

namespace cupola {

namespace {
// Lux par unité à 100 ms (fiche d'application Vishay « Designing the VEML7700 into an application »).
double luxPerCount(VemlGain gain) {
  switch (gain) {
    case VemlGain::X2: return 0.0288;
    case VemlGain::X1: return 0.0576;
    case VemlGain::Quarter: return 0.2304;
    case VemlGain::Eighth: return 0.4608;
  }
  return 0.2304;
}
}  // namespace

uint16_t vemlConfigWord(VemlGain gain) {
  // Bits 12:11 = gain (00 x1, 01 x2, 10 x1/8, 11 x1/4) ; bits 9:6 = 0000 (100 ms) ; bit 0 = 0 (allumé).
  static const uint16_t bits[] = {0x01, 0x00, 0x03, 0x02};
  return static_cast<uint16_t>(bits[static_cast<int>(gain)] << 11);
}

double vemlLux(uint16_t raw, VemlGain gain) {
  const double x = raw * luxPerCount(gain);
  if (x < 1000) return x;
  // Au-delà de 1000 lx le capteur sous-estime : polynôme de correction de Vishay.
  return ((6.0135e-13 * x - 9.3924e-9) * x + 8.1488e-5) * x * x + 1.0023 * x;
}

VemlGain vemlNextGain(uint16_t raw, VemlGain gain) {
  const int g = static_cast<int>(gain);
  if (raw > 50000 && gain != VemlGain::Eighth) return static_cast<VemlGain>(g + 1);
  // Seuil bas choisi pour qu'après un pas plus sensible la lecture reste sous le seuil haut.
  if (raw < 1000 && gain != VemlGain::X2) return static_cast<VemlGain>(g - 1);
  return gain;
}

void AmbientLight::update(double lux) {
  if (!(lux >= 0)) return;  // lecture aberrante (NaN, négative) : ignorée
  const double l = std::log10(lux + 1);
  // Lissage d'environ 3 s ; on suit tout de suite une extinction franche de la lumière.
  if (!valid_ || l < logLux_ - 1) logLux_ = l;
  else logLux_ += (l - logLux_) * 0.3;
  valid_ = true;
  const double smoothed = this->lux();
  if (dark_ && smoothed > kLightAboveLux) dark_ = false;
  else if (!dark_ && smoothed < kDarkBelowLux) dark_ = true;
}

double AmbientLight::lux() const { return std::pow(10, logLux_) - 1; }

double AmbientLight::level() const {
  if (!valid_) return 1;
  const double v = logLux_ / std::log10(kFullLux + 1);
  return v < 0 ? 0 : v > 1 ? 1 : v;
}

int scaleBrightness(int max, int floor, double level) {
  if (max <= floor) return max;
  if (level < 0) level = 0;
  if (level > 1) level = 1;
  return floor + static_cast<int>(std::lround((max - floor) * level));
}

}  // namespace cupola
