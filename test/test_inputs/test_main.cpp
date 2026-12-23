#include <unity.h>

#include "gesture.h"
#include "rtc_codec.h"

using namespace cupola;

void setUp() {}
void tearDown() {}

// Joue un contact de (x0,y0) à (x1,y1) sur `durationMs`, puis lève le doigt.
static Gesture play(GestureDetector& g, int x0, int y0, int x1, int y1, uint32_t durationMs, uint32_t startMs = 1000) {
  for (uint32_t t = 0; t <= durationMs; t += 10) {
    const int x = x0 + (x1 - x0) * static_cast<int>(t) / static_cast<int>(durationMs ? durationMs : 1);
    const int y = y0 + (y1 - y0) * static_cast<int>(t) / static_cast<int>(durationMs ? durationMs : 1);
    TEST_ASSERT_EQUAL(static_cast<int>(Gesture::None), static_cast<int>(g.update(true, x, y, startMs + t)));
  }
  Gesture result = Gesture::None;
  for (uint32_t t = 10; t <= 100 && result == Gesture::None; t += 10) result = g.update(false, 0, 0, startMs + durationMs + t);
  return result;
}

void test_tap() {
  GestureDetector g;
  TEST_ASSERT_EQUAL(static_cast<int>(Gesture::Tap), static_cast<int>(play(g, 200, 300, 206, 297, 120)));
  TEST_ASSERT_EQUAL(200, g.tapX());
  TEST_ASSERT_EQUAL(300, g.tapY());
}

void test_swipes() {
  GestureDetector g;
  TEST_ASSERT_EQUAL(static_cast<int>(Gesture::SwipeLeft), static_cast<int>(play(g, 350, 240, 120, 250, 250)));
  TEST_ASSERT_EQUAL(static_cast<int>(Gesture::SwipeRight), static_cast<int>(play(g, 120, 240, 350, 230, 250, 5000)));
}

void test_drag_and_ignored_gestures() {
  GestureDetector g;
  // Glissement vertical : ni appui ni balayage, mais un déplacement exploitable.
  TEST_ASSERT_EQUAL(static_cast<int>(Gesture::Drag), static_cast<int>(play(g, 240, 100, 250, 380, 250)));
  TEST_ASSERT_EQUAL(10, g.dx());
  TEST_ASSERT_EQUAL(280, g.dy());
  // Glissement horizontal trop court pour un balayage : déplacement lui aussi.
  TEST_ASSERT_EQUAL(static_cast<int>(Gesture::Drag), static_cast<int>(play(g, 240, 240, 290, 240, 200, 5000)));
  TEST_ASSERT_EQUAL(50, g.dx());
  // Appui trop long sans bouger, ou tout petit mouvement entre appui et glissement : rien.
  TEST_ASSERT_EQUAL(static_cast<int>(Gesture::None), static_cast<int>(play(g, 240, 240, 240, 240, 1500, 9000)));
  TEST_ASSERT_EQUAL(static_cast<int>(Gesture::None), static_cast<int>(play(g, 240, 240, 240, 268, 200, 13000)));
  // Sans contact préalable, lever le doigt ne produit rien.
  TEST_ASSERT_EQUAL(static_cast<int>(Gesture::None), static_cast<int>(g.update(false, 0, 0, 20000)));
}

void test_one_gesture_per_touch_despite_gaps() {
  GestureDetector g;
  // Le contrôleur saute parfois une lecture pendant le contact : cela ne doit pas couper le geste.
  g.update(true, 200, 200, 100);
  TEST_ASSERT_EQUAL(static_cast<int>(Gesture::None), static_cast<int>(g.update(false, 0, 0, 120)));
  g.update(true, 202, 201, 140);
  TEST_ASSERT_EQUAL(static_cast<int>(Gesture::None), static_cast<int>(g.update(false, 0, 0, 160)));
  TEST_ASSERT_EQUAL(static_cast<int>(Gesture::Tap), static_cast<int>(g.update(false, 0, 0, 210)));
  TEST_ASSERT_EQUAL(static_cast<int>(Gesture::None), static_cast<int>(g.update(false, 0, 0, 300)));
}

void test_rtc_round_trip() {
  // 2026-12-25 08:30:15 UTC, un vendredi.
  const int64_t t = 1798187415;
  uint8_t r[7];
  rtcEncode(t, r);
  const uint8_t expected[7] = {0x15, 0x30, 0x08, 6, 0x25, 0x12, 0x26};
  TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, r, 7);
  int64_t back = 0;
  TEST_ASSERT_TRUE(rtcDecode(r, &back));
  TEST_ASSERT_EQUAL_INT64(t, back);

  // Année bissextile et fin de journée : 2028-02-29 23:59:59 UTC.
  rtcEncode(1835481599, r);
  TEST_ASSERT_TRUE(rtcDecode(r, &back));
  TEST_ASSERT_EQUAL_INT64(1835481599, back);
  TEST_ASSERT_EQUAL_HEX8(0x29, r[4]);
  TEST_ASSERT_EQUAL_HEX8(0x02, r[5]);
}

void test_rtc_rejects_unset_or_garbage() {
  int64_t t;
  const uint8_t factory[7] = {0x00, 0x00, 0x00, 1, 0x01, 0x01, 0x00};  // 01/01/2000 : jamais réglée
  TEST_ASSERT_FALSE(rtcDecode(factory, &t));
  const uint8_t absent[7] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};  // pas de puce sur le bus
  TEST_ASSERT_FALSE(rtcDecode(absent, &t));
  const uint8_t badMonth[7] = {0x00, 0x00, 0x00, 1, 0x01, 0x13, 0x26};
  TEST_ASSERT_FALSE(rtcDecode(badMonth, &t));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_tap);
  RUN_TEST(test_swipes);
  RUN_TEST(test_drag_and_ignored_gestures);
  RUN_TEST(test_one_gesture_per_touch_despite_gaps);
  RUN_TEST(test_rtc_round_trip);
  RUN_TEST(test_rtc_rejects_unset_or_garbage);
  return UNITY_END();
}
