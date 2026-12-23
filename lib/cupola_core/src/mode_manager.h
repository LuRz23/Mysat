// Gestionnaire de modes, indépendant du matériel.
#pragma once
#include <cstdint>
#include <vector>

namespace cupola {

class Mode {
 public:
  virtual ~Mode() = default;
  virtual const char* name() const = 0;
  virtual void init() {}
  virtual void enter() {}
  virtual void update(uint32_t nowMs) { (void)nowMs; }
  virtual void exit() {}
  // Renvoie true si le mode consomme la rotation (ex. remonter le temps) ;
  // sinon la couronne change de mode.
  virtual bool onEncoder(int delta) { (void)delta; return false; }
  virtual void onClick() {}
  // Appui bref sur l'écran. Par défaut, il vaut un appui sur la couronne.
  virtual void onTouch(int x, int y) { (void)x; (void)y; onClick(); }
  // Glissement du doigt sur l'écran, en pixels. Renvoie true si le mode l'utilise ;
  // sinon un balayage horizontal change de mode.
  virtual bool onDrag(int dx, int dy) { (void)dx; (void)dy; return false; }
  // Appui long. Renvoie true si le mode s'en sert pour revenir en arrière (sortir de la prise en
  // main de la couronne) ; sinon l'appui long ouvre le menu rapide.
  virtual bool onBack() { return false; }
  // Ce que fait un appui dans ce mode, rappelé brièvement en arrivant dessus (nullptr : rien à dire).
  virtual const char* pressHint() const { return nullptr; }
};

class ModeManager {
 public:
  void add(Mode* mode) { modes_.push_back(mode); }
  void begin(uint32_t nowMs);

  void rotate(int delta, uint32_t nowMs);
  void click(uint32_t nowMs);
  void touch(int x, int y, uint32_t nowMs);
  bool drag(int dx, int dy, uint32_t nowMs);
  bool back(uint32_t nowMs);
  void tick(uint32_t nowMs);

  // Un mode peut prendre la main (passage visible de l'ISS), puis la rendre.
  void takeOver(Mode* mode, uint32_t nowMs);
  void release(uint32_t nowMs);

  // Reconstruit l'écran du mode en cours (après un changement de réglages, par exemple).
  void refresh() {
    if (modes_.empty() && !override_) return;
    current()->exit();
    current()->enter();
  }

  void setDefaultIndex(int i) { defaultIndex_ = i; }
  void setInactivityMs(uint32_t ms) { inactivityMs_ = ms; }

  Mode* current() const { return override_ ? override_ : modes_[index_]; }
  int index() const { return index_; }
  int count() const { return static_cast<int>(modes_.size()); }
  bool overridden() const { return override_ != nullptr; }

 private:
  void switchTo(int i);

  std::vector<Mode*> modes_;
  Mode* override_ = nullptr;
  int index_ = 0;
  int defaultIndex_ = 0;
  uint32_t inactivityMs_ = 5 * 60 * 1000;
  uint32_t lastActivityMs_ = 0;
};

}  // namespace cupola
