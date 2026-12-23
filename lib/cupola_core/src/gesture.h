// Reconnaissance de gestes simples sur l'écran tactile : appui bref, balayage horizontal
// et glissement dans une direction quelconque.
#pragma once
#include <cstdint>
#include <cstdlib>

namespace cupola {

enum class Gesture { None, Tap, SwipeLeft, SwipeRight, Drag };

class GestureDetector {
 public:
  // À appeler à chaque lecture du tactile. Renvoie un geste au moment où le doigt se lève.
  // Pour un Tap, tapX()/tapY() donnent la position ; pour un balayage ou un glissement,
  // dx()/dy() donnent le déplacement du doigt en pixels.
  Gesture update(bool touched, int x, int y, uint32_t nowMs) {
    if (touched) {
      if (!down_) {
        down_ = true;
        startX_ = x;
        startY_ = y;
        startMs_ = nowMs;
      }
      lastX_ = x;
      lastY_ = y;
      lastSeenMs_ = nowMs;
      return Gesture::None;
    }
    // Le contrôleur ne signale pas toujours le contact à chaque lecture : on attend un court
    // silence avant de considérer que le doigt est levé.
    if (!down_ || nowMs - lastSeenMs_ < kReleaseMs) return Gesture::None;
    down_ = false;
    const int dx = dx_ = lastX_ - startX_, dy = dy_ = lastY_ - startY_;
    const uint32_t duration = lastSeenMs_ - startMs_;
    if (abs(dx) >= kSwipePx && abs(dx) > 2 * abs(dy) && duration <= kSwipeMaxMs)
      return dx < 0 ? Gesture::SwipeLeft : Gesture::SwipeRight;
    if (abs(dx) <= kTapPx && abs(dy) <= kTapPx) return duration <= kTapMaxMs ? Gesture::Tap : Gesture::None;
    if ((abs(dx) >= kDragPx || abs(dy) >= kDragPx) && duration <= kDragMaxMs) return Gesture::Drag;
    return Gesture::None;
  }
  int tapX() const { return startX_; }
  int tapY() const { return startY_; }
  int dx() const { return dx_; }
  int dy() const { return dy_; }

 private:
  static constexpr int kSwipePx = 90, kTapPx = 25, kDragPx = 30;
  static constexpr uint32_t kReleaseMs = 60, kTapMaxMs = 600, kSwipeMaxMs = 900, kDragMaxMs = 2500;
  bool down_ = false;
  int startX_ = 0, startY_ = 0, lastX_ = 0, lastY_ = 0, dx_ = 0, dy_ = 0;
  uint32_t startMs_ = 0, lastSeenMs_ = 0;
};

}  // namespace cupola
