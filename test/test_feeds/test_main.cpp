#include <unity.h>

#include <cstring>
#include <string>
#include <vector>

#include "feeds.h"

using namespace cupola;

void setUp() {}
void tearDown() {}

static const Config kConfig;
// 2026-12-10 22:34:37 UTC
static const int64_t kNow = 1796942077;

void test_every_view_is_complete() {
  for (int f = 0; f < kFeedCount; f++) {
    const Feed& fd = feed(f);
    TEST_ASSERT_TRUE(fd.count >= 4 && fd.count <= 24);
    for (int v = 0; v < fd.count; v++) {
      const FeedView& view = fd.views[v];
      TEST_ASSERT_TRUE(strlen(view.label) > 0 && strlen(view.credit) > 0);
      TEST_ASSERT_TRUE(view.fit.dstSize <= 480 && view.fit.srcSize > 0);
      if (view.source != FeedSource::SharedDisk) {
        const std::string url = feedUrl(kConfig, view, feedImageTime(view, kNow));
        TEST_ASSERT_EQUAL_STRING_LEN("https://", url.c_str(), 8);
      }
    }
  }
}

void test_wms_channel_urls() {
  const FeedView& infrared = feed(kFeedChannels).views[1];
  const int64_t t = feedImageTime(infrared, kNow);
  TEST_ASSERT_EQUAL_INT64(1796940000, t);  // 22:00, trois pas de 10 min avant 22:30
  const std::string url = feedUrl(kConfig, infrared, t);
  TEST_ASSERT_NOT_NULL(strstr(url.c_str(), "layers=mtg_fd:ir105_hrfi"));
  TEST_ASSERT_NOT_NULL(strstr(url.c_str(), "format=image/png"));
  TEST_ASSERT_NOT_NULL(strstr(url.c_str(), "time=2026-12-10T22:00:00Z"));
  TEST_ASSERT_EQUAL_STRING("", feedOverlayUrl(kConfig, infrared, t).c_str());

  // Les canaux de jour sont publiés plus tard : on remonte de 80 min.
  const FeedView& trueColour = feed(kFeedChannels).views[0];
  TEST_ASSERT_TRUE(trueColour.dayOnly);
  TEST_ASSERT_EQUAL_INT64(1796937000, feedImageTime(trueColour, kNow));  // 21:10
  TEST_ASSERT_FALSE(infrared.dayOnly);

  const FeedView& lightning = feed(kFeedChannels).views[4];
  TEST_ASSERT_NOT_NULL(strstr(feedUrl(kConfig, lightning, t).c_str(), "layers=mtg_fd:rgb_geocolour"));
  const std::string overlay = feedOverlayUrl(kConfig, lightning, t);
  TEST_ASSERT_NOT_NULL(strstr(overlay.c_str(), "layers=mtg_fd:li_afa"));
  TEST_ASSERT_NOT_NULL(strstr(overlay.c_str(), "transparent=true"));

  const FeedView& africa = feed(kFeedChannels).views[5];
  TEST_ASSERT_NOT_NULL(strstr(feedOverlayUrl(kConfig, africa, t).c_str(), "bbox=-38.0000,-33.0000,42.0000,47.0000"));
}

void test_himawari_url_follows_the_clock() {
  const FeedView& himawari = feed(kFeedEarths).views[2];
  const int64_t t = feedImageTime(himawari, kNow);  // 22:34 - 20 min -> image de 22:10
  TEST_ASSERT_NOT_NULL(strstr(feedUrl(kConfig, himawari, t).c_str(), "fd__trm_2210.jpg"));
  TEST_ASSERT_EQUAL_STRING("", feedUrl(kConfig, himawari, 0).c_str());  // sans heure, pas d'adresse
  const int64_t midnight = feedImageTime(himawari, 1796947500);  // 00:05 le 11 -> image de 23:40
  TEST_ASSERT_NOT_NULL(strstr(feedUrl(kConfig, himawari, midnight).c_str(), "fd__trm_2340.jpg"));
}

void test_epic_latest_image() {
  const char* json =
      "[{\"identifier\":\"20261208003633\",\"caption\":\"x\",\"image\":\"epic_1b_20261208003633\",\"date\":\"2026-12-08 00:31:45\"},"
      "{\"identifier\":\"20261208112447\",\"caption\":\"x\",\"image\":\"epic_1b_20261208112447\",\"version\":\"03\","
      "\"centroid_coordinates\":{\"lat\":-25.7,\"lon\":4.5},\"date\":\"2026-12-08 11:19:59\"}]";
  std::string url;
  int64_t t = 0;
  TEST_ASSERT_TRUE(epicLatest(json, &url, &t));
  TEST_ASSERT_EQUAL_STRING("https://epic.gsfc.nasa.gov/archive/natural/2026/12/08/jpg/epic_1b_20261208112447.jpg", url.c_str());
  TEST_ASSERT_EQUAL_INT64(1796728799, t);
  TEST_ASSERT_FALSE(epicLatest("[]", &url, &t));
  TEST_ASSERT_FALSE(epicLatest("[{\"identifier\":\"1\",\"image\":\"../x\",\"date\":\"2026-12-08 11:19:59\"}]", &url, &t));
}

void test_http_date() {
  int64_t t = 0;
  TEST_ASSERT_TRUE(parseHttpDate("Thu, 10 Dec 2026 22:23:06 GMT", &t));
  TEST_ASSERT_EQUAL_INT64(1796941386, t);
  TEST_ASSERT_TRUE(parseHttpDate("Thu, 01 Jan 1970 00:00:00 GMT", &t));
  TEST_ASSERT_EQUAL_INT64(0, t);
  TEST_ASSERT_TRUE(parseHttpDate("Sat, 29 Feb 2028 12:00:00 GMT", &t));
  TEST_ASSERT_EQUAL_INT64(1835438400, t);
  TEST_ASSERT_FALSE(parseHttpDate("hier", &t));
  TEST_ASSERT_FALSE(parseHttpDate("Thu, 10 Xyz 2026 22:23:06 GMT", &t));
}

void test_bearing() {
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 0.0, bearingDeg(43, 7, 60, 7));
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 180.0, bearingDeg(43, 7, 0, 7));
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 90.0, bearingDeg(0, 0, 0, 30));
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 270.0, bearingDeg(0, 0, 0, -30));
  // Cannes -> Tunis : sud-sud-est.
  TEST_ASSERT_DOUBLE_WITHIN(3.0, 160.0, bearingDeg(43.5528, 7.0174, 36.8, 10.18));
}

// Référence : l'image entière passée d'un coup au plus proche voisin.
static std::vector<uint16_t> fitWhole(const std::vector<uint16_t>& src, int srcW, const Fit& fit) {
  std::vector<uint16_t> out(480 * 480, 0);
  const int offset = (480 - fit.dstSize) / 2;
  for (int dy = 0; dy < fit.dstSize; dy++)
    for (int dx = 0; dx < fit.dstSize; dx++) {
      const int sx = fit.srcX + (2 * dx + 1) * fit.srcSize / (2 * fit.dstSize);
      const int sy = fit.srcY + (2 * dy + 1) * fit.srcSize / (2 * fit.dstSize);
      out[(dy + offset) * 480 + dx + offset] = src[sy * srcW + sx];
    }
  return out;
}

static void checkBlocks(int srcW, const Fit& fit, int blockW, int blockH) {
  std::vector<uint16_t> src(srcW * srcW);
  for (int i = 0; i < srcW * srcW; i++) src[i] = static_cast<uint16_t>(i * 7919u + (i / srcW) * 31u);
  std::vector<uint16_t> screen(480 * 480, 0xdead);
  FitWriter::clear(screen.data(), 480);
  FitWriter writer(fit, screen.data(), 480);
  // Les blocs arrivent comme d'un décodeur JPEG : par bandes, avec leur propre tampon.
  for (int y = 0; y < srcW; y += blockH)
    for (int x = 0; x < srcW; x += blockW) {
      const int w = x + blockW > srcW ? srcW - x : blockW, h = y + blockH > srcW ? srcW - y : blockH;
      std::vector<uint16_t> blockPixels(blockW * h);
      for (int r = 0; r < h; r++)
        for (int c = 0; c < w; c++) blockPixels[r * blockW + c] = src[(y + r) * srcW + x + c];
      writer.block(blockPixels.data(), x, y, w, h, blockW);
    }
  const std::vector<uint16_t> expected = fitWhole(src, srcW, fit);
  TEST_ASSERT_EQUAL_HEX16_ARRAY(expected.data(), screen.data(), 480 * 480);
}

void test_fit_writer_matches_whole_image() {
  checkBlocks(512, Fit{16, 16, 480, 480}, 128, 16);            // SDO : recadrage sans échelle
  checkBlocks(512, Fit{0, 0, 512, 456}, 64, 16);               // réduction légère
  checkBlocks(678, Fit{0, 0, 678, 456}, 96, 16);               // GOES
  checkBlocks(601, Fit{49, 28, 548, 456}, 601, 1);             // ligne par ligne
  checkBlocks(540, Fit{30, 30, 480, 456, true}, 16, 8);        // EPIC à demi-échelle
  checkBlocks(480, Fit{}, 480, 1);                             // identité
}

void test_fit_writer_mask_and_banner() {
  std::vector<uint16_t> screen(480 * 480, 0xffff);
  Fit fit{0, 0, 480, 480, false, 227, 452};
  FitWriter writer(fit, screen.data(), 480);
  writer.finish();
  TEST_ASSERT_EQUAL_HEX16(0xffff, screen[240 * 480 + 240]);
  TEST_ASSERT_EQUAL_HEX16(0xffff, screen[240 * 480 + 240 + 226]);
  TEST_ASSERT_EQUAL_HEX16(0, screen[240 * 480 + 240 + 228]);
  TEST_ASSERT_EQUAL_HEX16(0, screen[0]);
  TEST_ASSERT_EQUAL_HEX16(0xffff, screen[451 * 480 + 240]);
  TEST_ASSERT_EQUAL_HEX16(0, screen[452 * 480 + 240]);
}

void test_lightning_bins() {
  const Observer home{43.5528, 7.0174, 25};
  const BBox box = feedBBox(kConfig, feed(kFeedChannels).views[4]);
  LightningBins bins(home, box, 480);
  uint8_t out[24];
  TEST_ASSERT_EQUAL_UINT32(0, bins.result(out));
  TEST_ASSERT_EQUAL_UINT8(0, out[12]);
  // La maison est au centre de la vue Europe : un éclair plein sud tombe dans le secteur 12.
  bins.add(240, 400, 200);
  bins.add(240, 420, 200);
  bins.add(400, 240, 100);  // et un autre vers l'est
  TEST_ASSERT_EQUAL_UINT32(500, bins.result(out));
  TEST_ASSERT_EQUAL_UINT8(255, out[12]);
  TEST_ASSERT_TRUE(out[6] > 0 || out[5] > 0);  // l'est : secteur 6, ou 5 par la courbure du grand cercle
  TEST_ASSERT_EQUAL_UINT8(0, out[0]);
  TEST_ASSERT_EQUAL_UINT8(0, out[18]);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_every_view_is_complete);
  RUN_TEST(test_wms_channel_urls);
  RUN_TEST(test_himawari_url_follows_the_clock);
  RUN_TEST(test_epic_latest_image);
  RUN_TEST(test_http_date);
  RUN_TEST(test_bearing);
  RUN_TEST(test_fit_writer_matches_whole_image);
  RUN_TEST(test_fit_writer_mask_and_banner);
  RUN_TEST(test_lightning_bins);
  return UNITY_END();
}
