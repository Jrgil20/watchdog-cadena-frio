#include "touch_driver.h"
#include "config.h"
#include <Wire.h>

static bool touchReady = false;

bool touchInit() {
  pinMode(TOUCH_INT_PIN, INPUT);
  pinMode(TOUCH_RST_PIN, OUTPUT);

  // Release hardware reset so the ST77922 touch controller responds at 0x55.
  digitalWrite(TOUCH_RST_PIN, LOW);
  delay(20);
  digitalWrite(TOUCH_RST_PIN, HIGH);
  delay(120);

  Wire.beginTransmission(TOUCH_I2C_ADDR);
  touchReady = (Wire.endTransmission() == 0);
  Serial.printf("[TOUCH] I2C 0x%02X %s\n", TOUCH_I2C_ADDR,
                touchReady ? "detected" : "not detected (Serial PIN fallback active)");
  return touchReady;
}

TouchPoint touchReadPoint() {
  TouchPoint pt{false, 0, 0};
  if (!touchReady) {
    return pt;
  }

  // Sitronix / ST77922 touch register block uses 16-bit big-endian addressing.
  // Point 1 starts at 0x0010 (7 bytes: status, x_hi, x_lo, y_hi, y_lo, area, misc).
  constexpr uint16_t REG_POINT1 = 0x0010;
  Wire.beginTransmission(TOUCH_I2C_ADDR);
  Wire.write((REG_POINT1 >> 8) & 0xFF);
  Wire.write(REG_POINT1 & 0xFF);
  if (Wire.endTransmission(false) != 0) {
    return pt;
  }

  uint8_t buf[7] = {0};
  uint8_t count = Wire.requestFrom(TOUCH_I2C_ADDR, static_cast<uint8_t>(sizeof(buf)));
  if (count != sizeof(buf)) {
    return pt;
  }
  for (uint8_t i = 0; i < sizeof(buf); ++i) {
    buf[i] = Wire.read();
  }

  if ((buf[0] & 0x80) == 0) {
    return pt;
  }

  int16_t rawX = ((buf[1] & 0x0F) << 8) | buf[2];
  int16_t rawY = ((buf[3] & 0x0F) << 8) | buf[4];

  if (rawX < 0) rawX = 0;
  if (rawX >= LCD_WIDTH) rawX = LCD_WIDTH - 1;
  if (rawY < 0) rawY = 0;
  if (rawY >= LCD_HEIGHT) rawY = LCD_HEIGHT - 1;

  pt.pressed = true;
  pt.x = rawX;
  pt.y = rawY;
  return pt;
}
