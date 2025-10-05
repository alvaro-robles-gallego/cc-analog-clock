#pragma once
#include <Arduino.h>

namespace backlight {

struct Cfg {
  int pin = 6;
  int ledcChan = 0;     // 0..7
  int ledcTimer = 0;    // 0..3
  uint32_t freqHz = 20000; // 20 kHz (quiet)
  int resBits = 8;      // valid: 1..20 (we clamp)
  bool usePwm = true;   // set false to force simple on/off
};

bool begin(const Cfg &cfg);
void set(uint8_t level);  // 0..255
uint8_t get();            // Get current brightness level (0..255)
void on();
void off();

} // namespace backlight