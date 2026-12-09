#pragma once

#include <Arduino.h>

struct TouchPoint {
  bool pressed;
  int16_t x;
  int16_t y;
};

// Initializes touch RST/INT pins and verifies I2C presence at 0x55.
// Assumes Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN, I2C_FREQ_HZ) was already called.
bool touchInit();

// Non-blocking read of the current touch point (returns pressed=false if none).
TouchPoint touchReadPoint();
