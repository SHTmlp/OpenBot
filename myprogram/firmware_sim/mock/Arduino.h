#pragma once

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

using boolean = bool;
using byte = uint8_t;

constexpr int LOW = 0;
constexpr int HIGH = 1;

constexpr int INPUT = 0;
constexpr int OUTPUT = 1;
constexpr int INPUT_PULLUP = 2;
constexpr int INPUT_PULLDOWN = 3;

constexpr int RISING = 1;
constexpr int FALLING = 2;
constexpr int CHANGE = 3;

constexpr int SERIAL_8N1 = 0x06;

constexpr int A0 = 14;
constexpr int A1 = 15;
constexpr int A2 = 16;
constexpr int A3 = 17;
constexpr int A4 = 18;
constexpr int A5 = 19;
constexpr int A6 = 20;
constexpr int A7 = 21;

constexpr unsigned long bit(int b) {
  return 1UL << b;
}

class __FlashStringHelper;
#define F(string_literal) (reinterpret_cast<const __FlashStringHelper *>(string_literal))

template <typename A, typename B>
constexpr auto min(A a, B b) -> typename std::common_type<A, B>::type {
  using T = typename std::common_type<A, B>::type;
  return (static_cast<T>(a) < static_cast<T>(b)) ? static_cast<T>(a) : static_cast<T>(b);
}

template <typename A, typename B>
constexpr auto max(A a, B b) -> typename std::common_type<A, B>::type {
  using T = typename std::common_type<A, B>::type;
  return (static_cast<T>(a) > static_cast<T>(b)) ? static_cast<T>(a) : static_cast<T>(b);
}

using std::abs;

inline long random(long howbig) {
  if (howbig <= 0) return 0;
  return std::rand() % howbig;
}

inline long map(long x, long in_min, long in_max, long out_min, long out_max) {
  return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}

class String {
 public:
  String() = default;
  String(const char *s) : data_(s ? s : "") {}
  String(const std::string &s) : data_(s) {}
  String(char c) : data_(1, c) {}
  String(int v) : data_(std::to_string(v)) {}
  String(unsigned int v) : data_(std::to_string(v)) {}
  String(long v) : data_(std::to_string(v)) {}
  String(unsigned long v) : data_(std::to_string(v)) {}
  String(uint8_t v) : data_(std::to_string(v)) {}
  String(uint16_t v) : data_(std::to_string(v)) {}

  String(float v, int decimalPlaces = 2) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(decimalPlaces) << v;
    data_ = oss.str();
  }

  String(double v, int decimalPlaces = 2) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(decimalPlaces) << v;
    data_ = oss.str();
  }

  const char *c_str() const { return data_.c_str(); }
  size_t length() const { return data_.length(); }
  const std::string &str() const { return data_; }

  String operator+(const String &rhs) const { return String(data_ + rhs.data_); }
  String operator+(const char *rhs) const { return String(data_ + (rhs ? rhs : "")); }
  String operator+(char rhs) const { return String(data_ + rhs); }

  String &operator+=(const String &rhs) {
    data_ += rhs.data_;
    return *this;
  }
  String &operator+=(const char *rhs) {
    if (rhs) data_ += rhs;
    return *this;
  }
  String &operator+=(char rhs) {
    data_ += rhs;
    return *this;
  }

  bool operator==(const String &rhs) const { return data_ == rhs.data_; }
  bool operator==(const char *rhs) const { return data_ == (rhs ? rhs : ""); }
  bool operator!=(const String &rhs) const { return !(*this == rhs); }

 private:
  std::string data_;
};

inline String operator+(const char *lhs, const String &rhs) {
  return String(lhs) + rhs;
}

struct SimHardware {
  static constexpr int kNumPins = 32;
  using IsrFn = void (*)();

  unsigned long now_ms = 0;
  unsigned long now_us = 0;

  std::array<int, kNumPins> pin_mode{};
  std::array<int, kNumPins> digital_val{};
  std::array<int, kNumPins> pwm_val{};
  std::array<int, kNumPins> analog_in{};
  std::array<IsrFn, kNumPins> isr_fn{};
  std::array<int, kNumPins> isr_mode{};

  void reset() {
    now_ms = 0;
    now_us = 0;
    pin_mode.fill(INPUT);
    digital_val.fill(LOW);
    pwm_val.fill(0);
    analog_in.fill(0);
    isr_fn.fill(nullptr);
    isr_mode.fill(0);
  }

  void advance_ms(unsigned long ms) {
    now_ms += ms;
    now_us += ms * 1000UL;
  }

  void advance_us(unsigned long us) {
    now_us += us;
    now_ms = now_us / 1000UL;
  }

  void trigger_pin_edge(int pin, int edge) {
    if (pin < 0 || pin >= kNumPins) return;
    if (edge == RISING) {
      digital_val[pin] = HIGH;
    } else if (edge == FALLING) {
      digital_val[pin] = LOW;
    }
    IsrFn fn = isr_fn[pin];
    int mode = isr_mode[pin];
    if (fn && (mode == edge || mode == CHANGE)) {
      fn();
    }
  }
};

inline SimHardware sim_hw;

class MockSerial {
 public:
  bool echo_stdout = true;
  std::deque<char> rx_buf;
  std::vector<std::string> tx_lines;

  void begin(unsigned long, int = SERIAL_8N1) {}
  void flush() {}

  int available() const { return static_cast<int>(rx_buf.size()); }

  int read() {
    if (rx_buf.empty()) return -1;
    char c = rx_buf.front();
    rx_buf.pop_front();
    return static_cast<unsigned char>(c);
  }

  void inject_rx(const std::string &s) {
    for (char c : s) {
      rx_buf.push_back(c);
    }
  }

  void clear_tx() { tx_lines.clear(); }

  void print(const String &s) { append_tx(s.str()); }
  void print(const char *s) { append_tx(s ? s : ""); }
  void print(char c) { append_tx(std::string(1, c)); }
  void print(int v) { append_tx(std::to_string(v)); }
  void print(unsigned int v) { append_tx(std::to_string(v)); }
  void print(long v) { append_tx(std::to_string(v)); }
  void print(unsigned long v) { append_tx(std::to_string(v)); }
  void print(float v, int d = 2) { append_tx(String(v, d).str()); }
  void print(const __FlashStringHelper *s) {
    append_tx(reinterpret_cast<const char *>(s));
  }

  void println() { commit_line(); }
  template <typename T>
  void println(const T &v) {
    print(v);
    commit_line();
  }
  void println(float v, int d) {
    print(v, d);
    commit_line();
  }

 private:
  std::string current_line_;

  void append_tx(const std::string &s) {
    current_line_ += s;
    if (echo_stdout) {
      std::cout << s;
    }
  }

  void commit_line() {
    tx_lines.push_back(current_line_);
    current_line_.clear();
    if (echo_stdout) {
      std::cout << '\n';
    }
  }
};

inline MockSerial Serial;

inline void pinMode(int pin, int mode) {
  if (pin >= 0 && pin < SimHardware::kNumPins) {
    sim_hw.pin_mode[pin] = mode;
  }
}

inline void digitalWrite(int pin, int val) {
  if (pin >= 0 && pin < SimHardware::kNumPins) {
    sim_hw.digital_val[pin] = val ? HIGH : LOW;
  }
}

inline int digitalRead(int pin) {
  if (pin >= 0 && pin < SimHardware::kNumPins) {
    return sim_hw.digital_val[pin];
  }
  return LOW;
}

inline void analogWrite(int pin, int val) {
  if (pin >= 0 && pin < SimHardware::kNumPins) {
    if (val < 0) val = 0;
    if (val > 255) val = 255;
    sim_hw.pwm_val[pin] = val;
    sim_hw.digital_val[pin] = (val >= 128) ? HIGH : LOW;
  }
}

inline int analogRead(int pin) {
  if (pin >= 0 && pin < SimHardware::kNumPins) {
    return sim_hw.analog_in[pin];
  }
  return 0;
}

inline unsigned long millis() { return sim_hw.now_ms; }
inline unsigned long micros() { return sim_hw.now_us; }

inline void delay(unsigned long ms) { sim_hw.advance_ms(ms); }
inline void delayMicroseconds(unsigned long us) { sim_hw.advance_us(us); }
