#include "cst820.h"
#include <Wire.h>

static bool i2c_read_bytes(uint8_t addr, uint8_t reg, uint8_t *buf, size_t n) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  size_t got = Wire.requestFrom((int)addr, (int)n);
  if (got != n) return false;
  for (size_t i=0;i<n;i++) buf[i] = Wire.read();
  return true;
}

bool cst820_begin(uint8_t i2c_addr) {
  // quick probe
  Wire.beginTransmission(i2c_addr);
  return (Wire.endTransmission() == 0);
}

// Many CST8xx chips expose a simple packet:
// 0x01:G (gesture), 0x02:P (points), 0x03:XH, 0x04:XL, 0x05:YH, 0x06:YL
// Coordinates are usually 12-bit: X = ((XH&0x0F)<<8)|XL, Y similarly.
bool cst820_read(CST820Point &pt, uint8_t i2c_addr) {
  uint8_t d[7];
  if (!i2c_read_bytes(i2c_addr, 0x01, d, sizeof(d))) return false;

  uint8_t P = d[1];
  pt.pressed = (P > 0);

  uint16_t x = ((d[2] & 0x0F) << 8) | d[3];
  uint16_t y = ((d[4] & 0x0F) << 8) | d[5];

  pt.x = x;
  pt.y = y;
  return true;
}