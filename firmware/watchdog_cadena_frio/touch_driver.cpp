#include "touch_driver.h"
#include "config.h"
#include <Wire.h>

namespace {

constexpr uint16_t ST7123_REG_MAX_X          = 0x0005;
constexpr uint16_t ST7123_REG_MAX_TOUCHES    = 0x0009;
constexpr uint16_t ST7123_REG_ADV_TOUCH_INFO = 0x0010;
constexpr uint8_t  ST7123_HEADER_BYTES       = 4;
constexpr uint8_t  ST7123_TOUCH_STRIDE       = 7;
constexpr uint8_t  ST7123_MAX_TOUCHES        = 10;
constexpr uint8_t  ST7123_TOUCH_VALID        = 0x80;
constexpr uint8_t  ST7123_COORD_HIGH_MASK    = 0x3F;

bool touchReady = false;
uint16_t touchMaxX = LCD_WIDTH;
uint16_t touchMaxY = LCD_HEIGHT;
uint8_t touchMaxPoints = 5;

bool st7123ReadReg16(uint16_t reg, uint8_t *out, uint8_t len) {
  Wire.beginTransmission(TOUCH_I2C_ADDR);
  Wire.write((reg >> 8) & 0xFF);
  Wire.write(reg & 0xFF);
  if (Wire.endTransmission(false) != 0) {
    return false;
  }

  uint8_t count = Wire.requestFrom(TOUCH_I2C_ADDR, len);
  if (count != len) {
    return false;
  }
  for (uint8_t i = 0; i < len; ++i) {
    out[i] = Wire.read();
  }
  return true;
}

} // namespace

bool touchInit() {
  pinMode(TOUCH_INT_PIN, INPUT);
  pinMode(TOUCH_RST_PIN, OUTPUT);

  // Release hardware reset so the integrated ST7123 touch block responds at 0x55.
  digitalWrite(TOUCH_RST_PIN, LOW);
  delay(20);
  digitalWrite(TOUCH_RST_PIN, HIGH);
  delay(120);

  Wire.beginTransmission(TOUCH_I2C_ADDR);
  touchReady = (Wire.endTransmission() == 0);
  if (!touchReady) {
    Serial.printf("[TOUCH] I2C 0x%02X not detected (Serial PIN fallback active)\n", TOUCH_I2C_ADDR);
    return false;
  }

  uint8_t pts = 0;
  if (st7123ReadReg16(ST7123_REG_MAX_TOUCHES, &pts, 1) && pts >= 1 && pts <= ST7123_MAX_TOUCHES) {
    touchMaxPoints = pts;
  }

  uint8_t resBuf[4] = {0};
  if (st7123ReadReg16(ST7123_REG_MAX_X, resBuf, sizeof(resBuf))) {
    uint16_t mx = (static_cast<uint16_t>(resBuf[0]) << 8) | resBuf[1];
    uint16_t my = (static_cast<uint16_t>(resBuf[2]) << 8) | resBuf[3];
    if (mx > 0 && my > 0) {
      touchMaxX = mx;
      touchMaxY = my;
    }
  }

  Serial.printf("[TOUCH] ST7123 0x%02X detected (max=%ux%u, pts=%u)\n",
                TOUCH_I2C_ADDR, touchMaxX, touchMaxY, touchMaxPoints);
  return true;
}

TouchPoint touchReadPoint() {
  TouchPoint pt{false, 0, 0};
  if (!touchReady) {
    return pt;
  }

  // ST7123 clears its latched touch report/INT only when the full table (4 + maxPts * 7) is read.
  uint8_t buf[ST7123_HEADER_BYTES + ST7123_MAX_TOUCHES * ST7123_TOUCH_STRIDE] = {0};
  uint8_t readLen = ST7123_HEADER_BYTES + touchMaxPoints * ST7123_TOUCH_STRIDE;
  if (!st7123ReadReg16(ST7123_REG_ADV_TOUCH_INFO, buf, readLen)) {
    return pt;
  }

  const uint8_t *p = buf + ST7123_HEADER_BYTES;
  if ((p[0] & ST7123_TOUCH_VALID) == 0) {
    return pt;
  }

  uint16_t rawX = (static_cast<uint16_t>(p[0] & ST7123_COORD_HIGH_MASK) << 8) | p[1];
  uint16_t rawY = (static_cast<uint16_t>(p[2] & ST7123_COORD_HIGH_MASK) << 8) | p[3];

  int32_t mappedX = (touchMaxX > 0 && touchMaxX != LCD_WIDTH)
                        ? (static_cast<int32_t>(rawX) * LCD_WIDTH) / touchMaxX
                        : static_cast<int32_t>(rawX);
  int32_t mappedY = (touchMaxY > 0 && touchMaxY != LCD_HEIGHT)
                        ? (static_cast<int32_t>(rawY) * LCD_HEIGHT) / touchMaxY
                        : static_cast<int32_t>(rawY);

  if (mappedX < 0) mappedX = 0;
  if (mappedX >= LCD_WIDTH) mappedX = LCD_WIDTH - 1;
  if (mappedY < 0) mappedY = 0;
  if (mappedY >= LCD_HEIGHT) mappedY = LCD_HEIGHT - 1;

  pt.pressed = true;
  pt.x = static_cast<int16_t>(mappedX);
  pt.y = static_cast<int16_t>(mappedY);
  return pt;
}
