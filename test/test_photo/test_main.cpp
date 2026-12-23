#include <unity.h>

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "photo.h"

using namespace cupola;

void setUp() {}
void tearDown() {}

static uint16_t rgb(int r, int g, int b) { return static_cast<uint16_t>((r << 11) | (g << 5) | b); }

void test_uniform_image_stays_uniform() {
  std::vector<uint16_t> src(640 * 427, rgb(12, 34, 7)), dst(480 * 480, 0);
  cropScaleRgb565(src.data(), 640, 427, dst.data(), 480);
  for (uint16_t px : dst) TEST_ASSERT_EQUAL_HEX16(rgb(12, 34, 7), px);
}

// Paysage : les bandes de gauche et de droite sont coupées, le carré central remplit l'écran.
void test_landscape_is_cropped_to_the_centre_square() {
  const int w = 640, h = 427, left = (w - h) / 2;
  std::vector<uint16_t> src(w * h), dst(480 * 480);
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++)
      src[y * w + x] = x < left || x >= left + h ? rgb(31, 0, 0) : (x < w / 2 ? rgb(0, 63, 0) : rgb(0, 0, 31));
  cropScaleRgb565(src.data(), w, h, dst.data(), 480);
  for (int y = 0; y < 480; y += 37) {
    TEST_ASSERT_EQUAL_HEX16(rgb(0, 63, 0), dst[y * 480 + 0]);    // pas de rouge : les marges ont disparu
    TEST_ASSERT_EQUAL_HEX16(rgb(0, 63, 0), dst[y * 480 + 200]);
    TEST_ASSERT_EQUAL_HEX16(rgb(0, 0, 31), dst[y * 480 + 280]);  // la limite verte/bleue reste au milieu
    TEST_ASSERT_EQUAL_HEX16(rgb(0, 0, 31), dst[y * 480 + 479]);
  }
}

// Portrait : ce sont le haut et le bas qui sont coupés.
void test_portrait_is_cropped_to_the_centre_square() {
  const int w = 427, h = 640, top = (h - w) / 2;
  std::vector<uint16_t> src(w * h), dst(480 * 480);
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) src[y * w + x] = y < top || y >= top + w ? rgb(31, 0, 0) : (y < h / 2 ? rgb(0, 63, 0) : rgb(0, 0, 31));
  cropScaleRgb565(src.data(), w, h, dst.data(), 480);
  for (int x = 0; x < 480; x += 37) {
    TEST_ASSERT_EQUAL_HEX16(rgb(0, 63, 0), dst[0 * 480 + x]);
    TEST_ASSERT_EQUAL_HEX16(rgb(0, 0, 31), dst[479 * 480 + x]);
  }
}

void test_scaling_blends_neighbours_smoothly() {
  // Dégradé horizontal : après agrandissement, il reste croissant et sans saut.
  const int side = 100;
  std::vector<uint16_t> src(side * side), dst(480 * 480);
  for (int y = 0; y < side; y++)
    for (int x = 0; x < side; x++) src[y * side + x] = rgb(0, x * 63 / (side - 1), 0);
  cropScaleRgb565(src.data(), side, side, dst.data(), 480);
  int previous = 0;
  for (int x = 0; x < 480; x++) {
    const int green = (dst[240 * 480 + x] >> 5) & 63;
    TEST_ASSERT_TRUE(green >= previous && green - previous <= 1);
    previous = green;
  }
  TEST_ASSERT_EQUAL(0, (dst[240 * 480] >> 5) & 63);
  TEST_ASSERT_EQUAL(63, (dst[240 * 480 + 479] >> 5) & 63);
}

void test_same_size_square_is_copied() {
  std::vector<uint16_t> src(480 * 480), dst(480 * 480);
  for (size_t i = 0; i < src.size(); i++) src[i] = static_cast<uint16_t>(i * 2654435761u >> 16);
  cropScaleRgb565(src.data(), 480, 480, dst.data(), 480);
  TEST_ASSERT_EQUAL_HEX16_ARRAY(src.data(), dst.data(), 480 * 480);
}

void test_index_is_parsed_and_bad_lines_are_skipped() {
  const char* text =
      "ISS074-E-587704;9.9;-52.2;20260516;\n"
      "ISS073-E-12;48.5;2.1;20250813;Paris, France\r\n"
      "\n"
      "pas une photo\n"
      "ISS074-E-1;95;0;20260101;\n"                 // latitude impossible
      "ISS074-E-2;10;0;2026;\n"                     // date impossible
      "../../etc;10;0;20260101;\n"                  // identifiant dangereux pour une adresse
      "ISS072-E-507806;-33.4;151.0;20250101;Un nom de lieu vraiment beaucoup trop long pour tenir dans le champ";
  PhotoRef photos[8];
  TEST_ASSERT_EQUAL(3, parsePhotoIndex(text, photos, 8));
  TEST_ASSERT_EQUAL_STRING("ISS074-E-587704", photos[0].id);
  TEST_ASSERT_FLOAT_WITHIN(0.001, 9.9, photos[0].latDeg);
  TEST_ASSERT_FLOAT_WITHIN(0.001, -52.2, photos[0].lonDeg);
  TEST_ASSERT_EQUAL_UINT32(20260516, photos[0].date);
  TEST_ASSERT_EQUAL_STRING("", photos[0].place);
  TEST_ASSERT_EQUAL_STRING("Paris, France", photos[1].place);
  TEST_ASSERT_EQUAL_STRING("ISS072-E-507806", photos[2].id);
  TEST_ASSERT_EQUAL(39, strlen(photos[2].place));  // tronqué, pas rejeté

  TEST_ASSERT_EQUAL(2, parsePhotoIndex(text, photos, 2));  // s'arrête à la capacité
  TEST_ASSERT_EQUAL(0, parsePhotoIndex("", photos, 8));
}

void test_nearest_photo_respects_range_and_date_line() {
  PhotoRef photos[3];
  TEST_ASSERT_EQUAL(3, parsePhotoIndex("A-E-1;10;-52;20260101;\nA-E-2;12;-50;20260101;\nA-E-3;0;179.5;20260101;", photos, 3));
  TEST_ASSERT_EQUAL_STRING("A-E-1", nearestPhoto(photos, 3, 10.5, -52.4)->id);
  TEST_ASSERT_EQUAL_STRING("A-E-2", nearestPhoto(photos, 3, 12.5, -49.0)->id);
  TEST_ASSERT_NULL(nearestPhoto(photos, 3, 40, -52));                              // 3 300 km : trop loin
  TEST_ASSERT_EQUAL_STRING("A-E-3", nearestPhoto(photos, 3, 0, -179.5)->id);       // 110 km par-delà la ligne de date
  TEST_ASSERT_NULL(nearestPhoto(photos, 3, 10.5, -52.4, 10));                      // portée réduite
  TEST_ASSERT_NULL(nearestPhoto(photos, 0, 10, -52));
}

void test_photo_address_and_date() {
  PhotoRef photo;
  strcpy(photo.id, "ISS074-E-587704");
  TEST_ASSERT_EQUAL_STRING("https://eol.jsc.nasa.gov/DatabaseImages/ESC/small/ISS074/ISS074-E-587704.JPG",
                           photoUrl(photo).c_str());
  TEST_ASSERT_EQUAL_STRING("16 mai 2026", photoDateFr(20260516).c_str());
  TEST_ASSERT_EQUAL_STRING("1 août 2025", photoDateFr(20250801).c_str());
  TEST_ASSERT_EQUAL_STRING("", photoDateFr(20261301).c_str());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_uniform_image_stays_uniform);
  RUN_TEST(test_landscape_is_cropped_to_the_centre_square);
  RUN_TEST(test_portrait_is_cropped_to_the_centre_square);
  RUN_TEST(test_scaling_blends_neighbours_smoothly);
  RUN_TEST(test_same_size_square_is_copied);
  RUN_TEST(test_index_is_parsed_and_bad_lines_are_skipped);
  RUN_TEST(test_nearest_photo_respects_range_and_date_line);
  RUN_TEST(test_photo_address_and_date);
  return UNITY_END();
}
