#include "feed_decode.h"

#include <cstring>

namespace feed_decode {

namespace {

// Les décodeurs rappellent des fonctions sans contexte fiable : l'état est ici. Un seul
// décodage à la fois (tâche réseau).
cupola::FitWriter* g_writer = nullptr;
PNG* g_png = nullptr;
uint16_t* g_screen = nullptr;
cupola::LightningBins* g_bins = nullptr;
uint16_t g_line[kScreen];

int jpegBlock(JPEGDRAW* d) {
  g_writer->block(d->pPixels, d->x, d->y, d->iWidth, d->iHeight, d->iWidth);
  return 1;
}

int pngLine(PNGDRAW* d) {
  if (d->iWidth > kScreen) return 0;
  g_png->getLineAsRGB565(d, g_line, PNG_RGB565_LITTLE_ENDIAN, 0xffffffff);
  g_writer->block(g_line, 0, d->y, d->iWidth, 1, d->iWidth);
  return 1;
}

// Éclaircit un pixel : chaque composante prend le maximum de l'ancienne et de la nouvelle.
void lighten(int x, int y, int r, int g, int b) {
  if (x < 0 || y < 0 || x >= kScreen || y >= kScreen) return;
  uint16_t& px = g_screen[y * kScreen + x];
  const int pr = (px >> 11) << 3, pg = ((px >> 5) & 63) << 2, pb = (px & 31) << 3;
  if (pr > r) r = pr;
  if (pg > g) g = pg;
  if (pb > b) b = pb;
  px = static_cast<uint16_t>(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

int lightningLine(PNGDRAW* d) {
  if (d->iPixelType != PNG_PIXEL_TRUECOLOR_ALPHA || d->iBpp != 8 || d->iWidth != kScreen) return 0;
  const uint8_t* p = d->pPixels;
  for (int x = 0; x < kScreen; x++, p += 4) {
    const int alpha = p[3];
    if (!alpha) continue;
    if (g_bins) g_bins->add(x, d->y, alpha);
    // Blanc violacé, d'autant plus vif que la couche est dense, avec un léger halo autour.
    const int level = 150 + alpha * 105 / 255;
    lighten(x, d->y, level, level * 235 / 255, level);
    const int halo = level / 2;
    lighten(x - 1, d->y, halo, halo * 215 / 255, halo);
    lighten(x + 1, d->y, halo, halo * 215 / 255, halo);
    lighten(x, d->y - 1, halo, halo * 215 / 255, halo);
    lighten(x, d->y + 1, halo, halo * 215 / 255, halo);
  }
  return 1;
}

}  // namespace

bool decode(JPEGDEC* jpeg, PNG* png, const uint8_t* data, size_t size, const cupola::Fit& fit, uint16_t* screen) {
  if (size < 16) return false;
  cupola::FitWriter::clear(screen, kScreen);
  cupola::FitWriter writer(fit, screen, kScreen);
  g_writer = &writer;
  const int needed = fit.srcX + fit.srcSize > fit.srcY + fit.srcSize ? fit.srcX + fit.srcSize : fit.srcY + fit.srcSize;
  bool ok = false;
  if (data[0] == 0x89 && data[1] == 'P') {
    g_png = png;
    if (png->openRAM(const_cast<uint8_t*>(data), static_cast<int>(size), pngLine) != PNG_SUCCESS) return false;
    ok = !fit.halfScale && png->getWidth() >= needed && png->getHeight() >= needed && png->getWidth() <= kScreen &&
         png->decode(nullptr, 0) == PNG_SUCCESS;
    png->close();
  } else {
    if (!jpeg->openRAM(const_cast<uint8_t*>(data), static_cast<int>(size), jpegBlock)) return false;
    jpeg->setPixelType(RGB565_LITTLE_ENDIAN);
    const int scale = fit.halfScale ? 2 : 1;
    ok = jpeg->getJPEGType() != JPEG_MODE_PROGRESSIVE && jpeg->getWidth() / scale >= needed &&
         jpeg->getHeight() / scale >= needed && jpeg->decode(0, 0, fit.halfScale ? JPEG_SCALE_HALF : 0);
    jpeg->close();
  }
  if (ok) writer.finish();
  g_writer = nullptr;
  return ok;
}

void darken(uint16_t* screen) {
  for (int i = 0; i < kScreen * kScreen; i++) screen[i] = (screen[i] >> 1) & 0x7BEF;
}

bool overlayLightning(PNG* png, const uint8_t* data, size_t size, uint16_t* screen, cupola::LightningBins* bins) {
  if (size < 16 || data[0] != 0x89 || data[1] != 'P') return false;
  g_screen = screen;
  g_bins = bins;
  if (png->openRAM(const_cast<uint8_t*>(data), static_cast<int>(size), lightningLine) != PNG_SUCCESS) return false;
  const bool ok = png->getWidth() == kScreen && png->getHeight() == kScreen && png->decode(nullptr, 0) == PNG_SUCCESS;
  png->close();
  return ok;
}

}  // namespace feed_decode
