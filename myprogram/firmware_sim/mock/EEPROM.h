#pragma once

#include <array>
#include <cstdint>
#include <cstring>

class MockEEPROM {
 public:
  static constexpr int kSize = 1024;

  MockEEPROM() { reset(); }

  void reset() { storage_.fill(0xFF); }

  void begin(int) {}
  bool commit() { return true; }

  template <typename T>
  T &get(int idx, T &t) const {
    if (idx >= 0 && idx + static_cast<int>(sizeof(T)) <= kSize) {
      std::memcpy(&t, &storage_[idx], sizeof(T));
    }
    return t;
  }

  template <typename T>
  const T &put(int idx, const T &t) {
    if (idx >= 0 && idx + static_cast<int>(sizeof(T)) <= kSize) {
      std::memcpy(&storage_[idx], &t, sizeof(T));
    }
    return t;
  }

 private:
  std::array<uint8_t, kSize> storage_{};
};

inline MockEEPROM EEPROM;
