#pragma once
#include <Arduino.h>
#include <Wire.h>

namespace rtc {

// Simple POD time
struct Time {
  int year;   // 2000..2099
  int month;  // 1..12
  int day;    // 1..31
  int hour;   // 0..23
  int minute; // 0..59
  int second; // 0..59
  int wday;   // 0..6 (0=Sun)
  bool valid; // true if plausible & marked-initialized
};

// Init on a given TwoWire and I2C address (default 0x51).
bool begin(TwoWire& w, uint8_t i2c_addr = 0x51);

// Read current RTC time into t (t.valid tells you if it’s good).
bool read(Time& t);

// Set to a specific date/time (24h), also marks RTC as “initialized”.
bool set(const Time& t);

// Convenience: set from compile-time macros (__DATE__/__TIME__).
bool set_from_compile_time();

// Optional helper (for NTP later): set from Unix epoch seconds (UTC).
bool set_from_epoch(uint32_t epoch, int tz_offset_minutes = 0);

// Returns true if RTC holds a plausible time AND our “init mark” is present.
bool is_initialized();

// Clear the init mark (forces a re-set on next boot if you want).
void clear_initialized();

} // namespace rtc