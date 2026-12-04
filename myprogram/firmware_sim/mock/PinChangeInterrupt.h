#pragma once

#include "Arduino.h"

inline int digitalPinToPinChangeInterrupt(int pin) {
  return pin;
}

inline void attachPinChangeInterrupt(int pcint, void (*isr)(), int mode) {
  if (pcint >= 0 && pcint < SimHardware::kNumPins) {
    sim_hw.isr_fn[pcint] = isr;
    sim_hw.isr_mode[pcint] = mode;
  }
}

inline void detachPinChangeInterrupt(int pcint) {
  if (pcint >= 0 && pcint < SimHardware::kNumPins) {
    sim_hw.isr_fn[pcint] = nullptr;
    sim_hw.isr_mode[pcint] = 0;
  }
}
