#pragma once
#include <Arduino.h>

struct GPSData {
  // Position
  double lat = 0.0;       // degrees (+N, -S)
  double lon = 0.0;       // degrees (+E, -W)
  double alt = NAN;       // meters
  int    sats = 0;        // satellites in use
  float  hdop = NAN;      // dilution of precision

  // Fix flags
  bool   valid = false;   // true if RMC says status 'A' (valid)
  
  // UTC time from GPS (RMC/GGA)
  bool   hasTime = false;
  int    year = 0;        // full year (e.g. 2025)
  int    month = 0;       // 1..12
  int    day = 0;         // 1..31
  int    hour = 0;        // 0..23
  int    minute = 0;      // 0..59
  int    second = 0;      // 0..59
};

namespace gps_lc76g {
  // Start the GPS port. Defaults match your Waveshare board wiring.
  void begin(HardwareSerial &serial,
             uint32_t baud = 115200,
             int rxPin = 44, int txPin = 43);

  // Feed and parse. Returns true when a full sentence was parsed
  // and 'out' contains the latest known fields.
  bool read(GPSData &out);
}