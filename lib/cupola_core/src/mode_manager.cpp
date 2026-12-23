#include "mode_manager.h"

namespace cupola {

void ModeManager::begin(uint32_t nowMs) {
  for (Mode* m : modes_) m->init();
  index_ = defaultIndex_;
  lastActivityMs_ = nowMs;
  if (!modes_.empty()) modes_[index_]->enter();
}

void ModeManager::switchTo(int i) {
  if (i == index_) return;
  modes_[index_]->exit();
  index_ = i;
  modes_[index_]->enter();
}

void ModeManager::rotate(int delta, uint32_t nowMs) {
  lastActivityMs_ = nowMs;
  if (delta == 0 || modes_.empty()) return;
  if (override_) {
    override_->onEncoder(delta);
    return;
  }
  if (modes_[index_]->onEncoder(delta)) return;
  const int n = count();
  switchTo(((index_ + delta) % n + n) % n);
}

void ModeManager::click(uint32_t nowMs) {
  lastActivityMs_ = nowMs;
  if (!modes_.empty() || override_) current()->onClick();
}

void ModeManager::touch(int x, int y, uint32_t nowMs) {
  lastActivityMs_ = nowMs;
  if (!modes_.empty() || override_) current()->onTouch(x, y);
}

bool ModeManager::back(uint32_t nowMs) {
  lastActivityMs_ = nowMs;
  if (modes_.empty() && !override_) return false;
  return current()->onBack();
}

bool ModeManager::drag(int dx, int dy, uint32_t nowMs) {
  lastActivityMs_ = nowMs;
  if (modes_.empty() && !override_) return false;
  return current()->onDrag(dx, dy);
}

void ModeManager::tick(uint32_t nowMs) {
  if (modes_.empty() && !override_) return;
  // Soustraction non signée : reste juste quand millis() reboucle.
  if (!override_ && index_ != defaultIndex_ && nowMs - lastActivityMs_ >= inactivityMs_) {
    switchTo(defaultIndex_);
  }
  current()->update(nowMs);
}

void ModeManager::takeOver(Mode* mode, uint32_t nowMs) {
  if (override_ == mode) return;
  if (override_) override_->exit();
  else if (!modes_.empty()) modes_[index_]->exit();
  override_ = mode;
  lastActivityMs_ = nowMs;
  override_->enter();
}

void ModeManager::release(uint32_t nowMs) {
  if (!override_) return;
  override_->exit();
  override_ = nullptr;
  lastActivityMs_ = nowMs;
  if (!modes_.empty()) modes_[index_]->enter();
}

}  // namespace cupola
