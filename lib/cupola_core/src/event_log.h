// Petit journal circulaire en mémoire, consultable sur la page locale.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>

namespace cupola {

class EventLog {
 public:
  static constexpr int kLines = 48;
  static constexpr int kLineLength = 96;

  void add(int64_t unixSeconds, const char* text) {
    std::lock_guard<std::mutex> guard(mutex_);
    Entry& e = entries_[next_ % kLines];
    e.time = unixSeconds;
    strncpy(e.text, text, kLineLength - 1);
    e.text[kLineLength - 1] = '\0';
    next_++;
  }

  int size() const { return next_ < kLines ? static_cast<int>(next_) : kLines; }

  // Du plus ancien au plus récent, une ligne par entrée : "<secondes Unix>\t<texte>\n".
  std::string dump() {
    std::lock_guard<std::mutex> guard(mutex_);
    std::string out;
    const uint32_t count = next_ < kLines ? next_ : kLines;
    for (uint32_t i = next_ - count; i < next_; i++) {
      const Entry& e = entries_[i % kLines];
      char head[24];
      snprintf(head, sizeof head, "%lld\t", static_cast<long long>(e.time));
      out += head;
      out += e.text;
      out += '\n';
    }
    return out;
  }

 private:
  struct Entry {
    int64_t time;
    char text[kLineLength];
  };
  Entry entries_[kLines] = {};
  uint32_t next_ = 0;
  std::mutex mutex_;
};

}  // namespace cupola
