#include <unity.h>

#include "ambient.h"

using namespace cupola;

void setUp() {}
void tearDown() {}

void test_config_word() {
  TEST_ASSERT_EQUAL_HEX16(0x0800, vemlConfigWord(VemlGain::X2));
  TEST_ASSERT_EQUAL_HEX16(0x0000, vemlConfigWord(VemlGain::X1));
  TEST_ASSERT_EQUAL_HEX16(0x1800, vemlConfigWord(VemlGain::Quarter));
  TEST_ASSERT_EQUAL_HEX16(0x1000, vemlConfigWord(VemlGain::Eighth));
}

void test_lux_conversion() {
  TEST_ASSERT_DOUBLE_WITHIN(1e-9, 0, vemlLux(0, VemlGain::X1));
  TEST_ASSERT_DOUBLE_WITHIN(1e-6, 100 * 0.2304, vemlLux(100, VemlGain::Quarter));
  TEST_ASSERT_DOUBLE_WITHIN(1e-6, 1000 * 0.0288, vemlLux(1000, VemlGain::X2));
  // Au-delà de 1000 lx, la correction relève la valeur.
  const double raw = 4000 * 0.4608;  // 1843 lx avant correction
  TEST_ASSERT_TRUE(vemlLux(4000, VemlGain::Eighth) > raw);
  TEST_ASSERT_TRUE(vemlLux(4000, VemlGain::Eighth) < raw * 1.2);
}

void test_gain_steps() {
  TEST_ASSERT_EQUAL(VemlGain::Eighth, vemlNextGain(60000, VemlGain::Quarter));
  TEST_ASSERT_EQUAL(VemlGain::Eighth, vemlNextGain(65535, VemlGain::Eighth));  // déjà au minimum
  TEST_ASSERT_EQUAL(VemlGain::X1, vemlNextGain(500, VemlGain::Quarter));
  TEST_ASSERT_EQUAL(VemlGain::X2, vemlNextGain(10, VemlGain::X2));  // déjà au maximum
  TEST_ASSERT_EQUAL(VemlGain::Quarter, vemlNextGain(20000, VemlGain::Quarter));
  // Un pas vers plus sensible ne doit pas faire repartir dans l'autre sens à la mesure suivante.
  for (int g = 1; g < 4; g++) {
    const VemlGain gain = static_cast<VemlGain>(g);
    const VemlGain finer = vemlNextGain(999, gain);
    const double lux = vemlLux(999, gain);
    const uint16_t rawAfter = static_cast<uint16_t>(lux / vemlLux(1, finer));
    TEST_ASSERT_EQUAL(finer, vemlNextGain(rawAfter, finer));
  }
}

void test_dark_hysteresis() {
  AmbientLight a;
  TEST_ASSERT_FALSE(a.valid());
  TEST_ASSERT_EQUAL_DOUBLE(1, a.level());  // sans mesure : luminosités pleines
  a.update(150);
  TEST_ASSERT_TRUE(a.valid());
  TEST_ASSERT_FALSE(a.dark());
  a.update(0.5);  // on éteint la lumière : suivi immédiat
  TEST_ASSERT_TRUE(a.dark());
  for (int i = 0; i < 20; i++) a.update(6);  // petite lampe lointaine : entre les deux seuils
  TEST_ASSERT_TRUE(a.dark());
  for (int i = 0; i < 20; i++) a.update(80);
  TEST_ASSERT_FALSE(a.dark());
  for (int i = 0; i < 20; i++) a.update(6);
  TEST_ASSERT_FALSE(a.dark());
}

void test_smoothing_and_level() {
  AmbientLight a;
  a.update(100);
  a.update(400);  // une hausse est lissée
  TEST_ASSERT_TRUE(a.lux() > 100 && a.lux() < 400);
  for (int i = 0; i < 40; i++) a.update(400);
  TEST_ASSERT_DOUBLE_WITHIN(1, 400, a.lux());
  TEST_ASSERT_DOUBLE_WITHIN(1e-3, 1, a.level());
  a.update(-1);  // ignorée
  TEST_ASSERT_DOUBLE_WITHIN(1, 400, a.lux());
  AmbientLight b;
  b.update(0);
  TEST_ASSERT_EQUAL_DOUBLE(0, b.level());
  AmbientLight c;
  c.update(20);  // salon tamisé : à peu près la moitié
  TEST_ASSERT_TRUE(c.level() > 0.4 && c.level() < 0.6);
}

void test_scale_brightness() {
  TEST_ASSERT_EQUAL(200, scaleBrightness(200, 12, 1));
  TEST_ASSERT_EQUAL(12, scaleBrightness(200, 12, 0));
  TEST_ASSERT_EQUAL(106, scaleBrightness(200, 12, 0.5));
  TEST_ASSERT_EQUAL(8, scaleBrightness(8, 12, 0.3));  // réglage déjà sous le plancher : inchangé
  TEST_ASSERT_EQUAL(200, scaleBrightness(200, 12, 3));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_config_word);
  RUN_TEST(test_lux_conversion);
  RUN_TEST(test_gain_steps);
  RUN_TEST(test_dark_hysteresis);
  RUN_TEST(test_smoothing_and_level);
  RUN_TEST(test_scale_brightness);
  return UNITY_END();
}
