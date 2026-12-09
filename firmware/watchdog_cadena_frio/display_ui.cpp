#include "display_ui.h"
#include <Arduino_GFX_Library.h>
#include <math.h>
#include <stdio.h>

namespace {

// Color palette (RGB565)
constexpr uint16_t COL_BG_NORMAL   = 0x0884; // Deep slate
constexpr uint16_t COL_CARD_NORMAL = 0x1127;
constexpr uint16_t COL_HEADER_NORM = 0x19C9;
constexpr uint16_t COL_BG_ALARM    = 0x1800; // Deep crimson-black
constexpr uint16_t COL_CARD_ALARM  = 0x3041;
constexpr uint16_t COL_RED         = 0xF800;
constexpr uint16_t COL_RED_DARK    = 0xA000;
constexpr uint16_t COL_GREEN       = 0x07E8;
constexpr uint16_t COL_GREEN_DARK  = 0x0362;
constexpr uint16_t COL_AMBER       = 0xFD20;
constexpr uint16_t COL_AMBER_DARK  = 0x5200;
constexpr uint16_t COL_CYAN        = 0x3E7F;
constexpr uint16_t COL_WHITE       = 0xFFFF;
constexpr uint16_t COL_GRAY        = 0x9CD3;
constexpr uint16_t COL_KEY_BG      = 0x2965;
constexpr uint16_t COL_KEY_BORDER  = 0x6B4D;

// Keypad geometry (3 columns x 4 rows inside 320x480)
constexpr int16_t KEYPAD_X0  = 12;
constexpr int16_t KEYPAD_Y0  = 206;
constexpr int16_t KEY_GAP    = 8;
constexpr int16_t KEY_W      = 93;  // 12 + 3*93 + 2*8 = 307
constexpr int16_t KEY_H      = 60;  // 206 + 4*60 + 3*8 = 470

// ST77922 320x480 QSPI initialization table derived from Espressif esp_lcd_st77922.
static const uint8_t st77922_es3c35p_init_operations[] = {
    BEGIN_WRITE,
    WRITE_COMMAND_8, 0x28,
    WRITE_COMMAND_8, 0x10,
    WRITE_C8_BYTES, 0x2A, 4, 0x00, 0x00, 0x01, 0x3F, // CASET 0..319
    WRITE_C8_BYTES, 0x2B, 4, 0x00, 0x00, 0x01, 0xDF, // RASET 0..479
    WRITE_C8_D8, 0xD0, 0x80,
    // CMD2
    WRITE_COMMAND_8, 0xF1,
    WRITE_C8_BYTES, 0x60, 3, 0x00, 0x00, 0x00,
    WRITE_C8_D8, 0x65, 0x00,
    WRITE_C8_BYTES, 0x66, 2, 0x00, 0x3F,
    WRITE_C8_BYTES, 0xBE, 3, 0x1E, 0x01, 0x06,
    WRITE_C8_BYTES, 0x70, 12, 0x02, 0x7D, 0x12, 0x14, 0x30, 0x00, 0x07, 0x52, 0x01, 0x00, 0x00, 0x1A,
    WRITE_C8_D8, 0x71, 0xD0,
    WRITE_C8_BYTES, 0x7B, 3, 0x00, 0x08, 0x08,
    WRITE_C8_BYTES, 0x80, 11, 0x55, 0x62, 0x2F, 0x17, 0xF0, 0x52, 0x70, 0xD2, 0x52, 0x62, 0xEA,
    WRITE_C8_BYTES, 0x81, 4, 0x26, 0x52, 0x72, 0x27,
    WRITE_C8_BYTES, 0x84, 2, 0x92, 0x25,
    WRITE_C8_BYTES, 0x86, 14, 0xC6, 0x04, 0xB1, 0x02, 0x58, 0x12, 0x58, 0x10, 0x13, 0x01, 0xAA, 0x00, 0xAA, 0xAA,
    WRITE_C8_BYTES, 0x87, 6, 0x10, 0x10, 0x58, 0x00, 0x02, 0x3A,
    WRITE_C8_BYTES, 0x88, 15, 0x00, 0x00, 0x2C, 0x10, 0x04, 0x00, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x00, 0x06,
    WRITE_C8_BYTES, 0x89, 3, 0x00, 0x00, 0x00,
    WRITE_C8_BYTES, 0x8A, 11, 0x13, 0x00, 0x2C, 0x00, 0x00, 0x2C, 0x10, 0x10, 0x00, 0x3E, 0x19,
    WRITE_C8_BYTES, 0x8B, 9, 0x15, 0xB1, 0xB1, 0x44, 0x96, 0x2C, 0x10, 0x97, 0x8E,
    WRITE_C8_BYTES, 0x8C, 13, 0x1D, 0xB1, 0xB1, 0x44, 0x96, 0x2C, 0x10, 0x50, 0x0F, 0x01, 0xC5, 0x12, 0x09,
    WRITE_C8_D8, 0x8D, 0x0C,
    WRITE_C8_BYTES, 0x8E, 6, 0x33, 0x01, 0x0C, 0x13, 0x01, 0x01,
    WRITE_C8_BYTES, 0x90, 9, 0x00, 0x44, 0x33, 0x36, 0x00, 0x79, 0x40, 0xB6, 0xB6,
    WRITE_C8_BYTES, 0x91, 9, 0x00, 0x44, 0x33, 0x37, 0x00, 0x78, 0x40, 0xB6, 0xB6,
    WRITE_C8_BYTES, 0x92, 10, 0x02, 0x44, 0x55, 0x82, 0x86, 0x2F, 0x00, 0x04, 0x73, 0xB6,
    WRITE_C8_BYTES, 0x93, 10, 0x0C, 0x00, 0x11, 0x81, 0x87, 0x3F, 0x00, 0x00, 0x73, 0x73,
    WRITE_C8_BYTES, 0x94, 6, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00,
    WRITE_C8_BYTES, 0x95, 5, 0x1A, 0x1A, 0x00, 0x00, 0xFF,
    WRITE_C8_BYTES, 0x96, 12, 0x44, 0x35, 0x07, 0x16, 0x20, 0x21, 0x07, 0x06, 0xB6, 0xB6, 0x00, 0x40,
    WRITE_C8_BYTES, 0x97, 12, 0x44, 0x35, 0x25, 0x34, 0x22, 0x23, 0x05, 0x04, 0xB6, 0xB6, 0x00, 0x40,
    WRITE_C8_BYTES, 0xBA, 5, 0x55, 0xB6, 0xB6, 0xB6, 0xB6,
    WRITE_C8_BYTES, 0x9A, 7, 0x40, 0x0C, 0x56, 0x01, 0x08, 0xB6, 0xB6,
    WRITE_C8_BYTES, 0x9B, 7, 0x00, 0x00, 0x06, 0x00, 0x00, 0x00, 0x00,
    WRITE_C8_BYTES, 0x9C, 13, 0x00, 0x12, 0x00, 0x00, 0x00, 0x12, 0x00, 0x00, 0x00, 0x12, 0x00, 0x00, 0x00,
    WRITE_C8_BYTES, 0x9D, 8, 0x80, 0x15, 0x00, 0x07, 0x01, 0x80, 0x73, 0x73,
    WRITE_C8_BYTES, 0x9E, 7, 0x00, 0x00, 0x00, 0x00, 0x80, 0x1E, 0x01,
    WRITE_C8_BYTES, 0x9F, 4, 0xA0, 0x09, 0x00, 0x57,
    WRITE_C8_BYTES, 0xB3, 7, 0x00, 0x30, 0x0F, 0x00, 0x00, 0x00, 0x00,
    WRITE_C8_BYTES, 0xB4, 12, 0x10, 0x1C, 0x19, 0x14, 0x18, 0x01, 0x1D, 0x03, 0x12, 0x0A, 0x11, 0x08,
    WRITE_C8_BYTES, 0xB5, 12, 0x1C, 0x1C, 0x19, 0x14, 0x18, 0x00, 0x1D, 0x02, 0x10, 0x0B, 0x13, 0x09,
    WRITE_C8_BYTES, 0xB6, 7, 0xFF, 0xFF, 0x00, 0x0F, 0xFE, 0x0F, 0xFE,
    WRITE_C8_BYTES, 0xB7, 16, 0x00, 0x09, 0x10, 0x0B, 0x0A, 0x06, 0x38, 0x04, 0x04, 0x4F, 0x09, 0x15, 0x15, 0x30, 0x37, 0x0F,
    WRITE_C8_BYTES, 0xB8, 16, 0x00, 0x09, 0x0F, 0x0A, 0x09, 0x05, 0x37, 0x03, 0x03, 0x4F, 0x09, 0x15, 0x15, 0x31, 0x36, 0x0F,
    WRITE_C8_BYTES, 0xB9, 2, 0x23, 0x23,
    WRITE_C8_BYTES, 0xBF, 6, 0x0F, 0x13, 0x13, 0x09, 0x09, 0x09,
    // CMD3
    WRITE_COMMAND_8, 0xF2,
    WRITE_C8_BYTES, 0x73, 5, 0x04, 0xBA, 0x1A, 0x58, 0x5B,
    WRITE_C8_BYTES, 0x77, 5, 0x6B, 0x5B, 0xFB, 0xC3, 0xC5,
    WRITE_C8_BYTES, 0x7A, 2, 0x15, 0x27,
    WRITE_C8_BYTES, 0x7B, 2, 0x04, 0x57,
    WRITE_C8_BYTES, 0x7E, 2, 0x01, 0x0E,
    WRITE_C8_D8, 0xBF, 0x36,
    WRITE_C8_BYTES, 0xE3, 2, 0x43, 0x43,
    // CMD1
    WRITE_COMMAND_8, 0xF0,
    WRITE_C8_D8, 0x3A, 0x55, // RGB565
    WRITE_COMMAND_8, 0x21,   // INVON
    WRITE_COMMAND_8, 0x11,   // SLPOUT
    END_WRITE,
    DELAY, 120,
    BEGIN_WRITE,
    WRITE_COMMAND_8, 0x29,   // DISPON
    END_WRITE,
    DELAY, 20,
};

class ES3C35P_ST77922 : public Arduino_ST77916 {
public:
  ES3C35P_ST77922(Arduino_DataBus *bus, int8_t rst, uint8_t r, bool ips, int16_t w, int16_t h)
      : Arduino_ST77916(bus, rst, r, ips, w, h, 0, 0, 0, 0) {}

protected:
  void tftInit() override {
    _bus->sendCommand(ST77916_SWRESET);
    delay(ST77916_RST_DELAY);
    _bus->batchOperation(st77922_es3c35p_init_operations, sizeof(st77922_es3c35p_init_operations));
    invertDisplay(false);
  }
};

Arduino_DataBus *bus = nullptr;
Arduino_GFX *gfx = nullptr;
bool displayReady = false;

// Cached strings/flags to skip redundant redraws and prevent flicker.
String lastNormalTemp = "";
String lastNormalHum = "";
int lastBannerMode = -1; // 0=ok, 1=pre-alert, 2=sensor-error
unsigned long lastPreAlertSec = 999UL;

String lastAlarmTemp = "";
String lastAlarmPin = "__init__";
int lastAlarmPinReject = -1;

void formatTemp(float tempC, char *out, size_t len) {
  if (isnan(tempC)) {
    snprintf(out, len, "--.- C");
  } else {
    snprintf(out, len, "%.1f C", tempC);
  }
}

void formatHum(float humPct, char *out, size_t len) {
  if (isnan(humPct)) {
    snprintf(out, len, "HUMEDAD: -- %%");
  } else {
    snprintf(out, len, "HUMEDAD: %.0f %%", humPct);
  }
}

void drawCenteredText(const char *txt, int16_t cx, int16_t y, uint8_t size,
                      uint16_t fg, uint16_t bg) {
  int16_t len = static_cast<int16_t>(strlen(txt));
  int16_t w = len * 6 * size;
  int16_t x = cx - (w / 2);
  if (x < 0) x = 0;
  gfx->setTextSize(size);
  gfx->setTextColor(fg, bg);
  gfx->setCursor(x, y);
  gfx->print(txt);
}

void drawNormalReadings(float tempC, float humPct, bool force) {
  char tBuf[16];
  char hBuf[24];
  formatTemp(tempC, tBuf, sizeof(tBuf));
  formatHum(humPct, hBuf, sizeof(hBuf));

  String tStr(tBuf);
  String hStr(hBuf);

  if (force || tStr != lastNormalTemp) {
    lastNormalTemp = tStr;
    gfx->fillRect(22, 98, 276, 48, COL_CARD_NORMAL);
    uint16_t tempColor = (!isnan(tempC) && tempC >= UMBRAL_TEMP_C) ? COL_AMBER : COL_GREEN;
    drawCenteredText(tBuf, LCD_WIDTH / 2, 104, 5, tempColor, COL_CARD_NORMAL);
  }

  if (force || hStr != lastNormalHum) {
    lastNormalHum = hStr;
    gfx->fillRect(22, 162, 276, 26, COL_CARD_NORMAL);
    drawCenteredText(hBuf, LCD_WIDTH / 2, 166, 2, COL_CYAN, COL_CARD_NORMAL);
  }
}

void drawNormalBanner(bool enSobretemp, unsigned long elapsedSobretempMs,
                      bool sensorError, bool force) {
  int mode = 0;
  unsigned long remainingSec = 0;
  if (sensorError) {
    mode = 2;
  } else if (enSobretemp) {
    mode = 1;
    unsigned long remMs = (elapsedSobretempMs < TIEMPO_ANOMALIA_MS)
                              ? (TIEMPO_ANOMALIA_MS - elapsedSobretempMs)
                              : 0;
    remainingSec = (remMs + 999UL) / 1000UL;
  }

  if (!force && mode == lastBannerMode && (mode != 1 || remainingSec == lastPreAlertSec)) {
    return;
  }

  lastBannerMode = mode;
  lastPreAlertSec = remainingSec;

  uint16_t bg = COL_GREEN_DARK;
  uint16_t border = COL_GREEN;
  if (mode == 1) {
    bg = COL_AMBER_DARK;
    border = COL_AMBER;
  } else if (mode == 2) {
    bg = COL_RED_DARK;
    border = COL_RED;
  }

  gfx->fillRoundRect(16, 342, 288, 96, 10, bg);
  gfx->drawRoundRect(16, 342, 288, 96, 10, border);

  if (mode == 2) {
    drawCenteredText("ERROR SENSOR DHT11", LCD_WIDTH / 2, 366, 2, COL_WHITE, bg);
    drawCenteredText("VERIFICAR CABLE IO46", LCD_WIDTH / 2, 398, 2, COL_AMBER, bg);
  } else if (mode == 1) {
    char msg[32];
    snprintf(msg, sizeof(msg), "CORTE EN %lu s", remainingSec);
    drawCenteredText("PRE-ALERTA SOBRETEMP.", LCD_WIDTH / 2, 364, 2, COL_AMBER, bg);
    drawCenteredText(msg, LCD_WIDTH / 2, 398, 2, COL_WHITE, bg);
  } else {
    drawCenteredText("OPERACION SEGURA", LCD_WIDTH / 2, 366, 2, COL_GREEN, bg);
    drawCenteredText("CARGA DE FRIO ACTIVA", LCD_WIDTH / 2, 398, 2, COL_WHITE, bg);
  }
}

void drawAlarmTemp(float tempC, bool force) {
  char tBuf[16];
  formatTemp(tempC, tBuf, sizeof(tBuf));
  String tStr(tBuf);
  if (!force && tStr == lastAlarmTemp) {
    return;
  }
  lastAlarmTemp = tStr;
  gfx->fillRect(20, 68, 280, 34, COL_CARD_ALARM);
  drawCenteredText(tBuf, LCD_WIDTH / 2, 72, 3, COL_RED, COL_CARD_ALARM);
}

void drawAlarmPinBox(const String &pinMask, bool pinRejected, bool force) {
  int rejectFlag = pinRejected ? 1 : 0;
  if (!force && pinMask == lastAlarmPin && rejectFlag == lastAlarmPinReject) {
    return;
  }
  lastAlarmPin = pinMask;
  lastAlarmPinReject = rejectFlag;

  gfx->fillRoundRect(16, 138, 288, 56, 8, COL_CARD_ALARM);
  gfx->drawRoundRect(16, 138, 288, 56, 8, pinRejected ? COL_RED : COL_GRAY);

  if (pinMask.length() > 0) {
    drawCenteredText(pinMask.c_str(), LCD_WIDTH / 2, 148, 3, COL_WHITE, COL_CARD_ALARM);
  } else {
    drawCenteredText("PIN: _ _ _ _", LCD_WIDTH / 2, 152, 2, COL_GRAY, COL_CARD_ALARM);
  }

  if (pinRejected) {
    drawCenteredText("PIN INCORRECTO", LCD_WIDTH / 2, 176, 1, COL_RED, COL_CARD_ALARM);
  } else {
    drawCenteredText("INGRESE PIN + OK", LCD_WIDTH / 2, 176, 1, COL_GRAY, COL_CARD_ALARM);
  }
}

void drawKeypad() {
  static const char *const kLabels[4][3] = {
      {"1", "2", "3"},
      {"4", "5", "6"},
      {"7", "8", "9"},
      {"BORRAR", "0", "OK"},
  };

  for (int row = 0; row < 4; ++row) {
    for (int col = 0; col < 3; ++col) {
      int16_t x = KEYPAD_X0 + col * (KEY_W + KEY_GAP);
      int16_t y = KEYPAD_Y0 + row * (KEY_H + KEY_GAP);
      uint16_t fill = COL_KEY_BG;
      uint16_t border = COL_KEY_BORDER;
      uint16_t fg = COL_WHITE;
      uint8_t textSize = 3;

      if (row == 3 && col == 0) {
        fill = COL_AMBER_DARK;
        border = COL_AMBER;
        textSize = 2;
      } else if (row == 3 && col == 2) {
        fill = COL_GREEN_DARK;
        border = COL_GREEN;
        textSize = 2;
      }

      gfx->fillRoundRect(x, y, KEY_W, KEY_H, 8, fill);
      gfx->drawRoundRect(x, y, KEY_W, KEY_H, 8, border);

      const char *lbl = kLabels[row][col];
      int16_t textH = 8 * textSize;
      int16_t ty = y + (KEY_H - textH) / 2;
      drawCenteredText(lbl, x + KEY_W / 2, ty, textSize, fg, fill);
    }
  }
}

} // namespace

bool uiInit() {
  pinMode(LCD_BL, OUTPUT);
  digitalWrite(LCD_BL, LOW);

  bus = new Arduino_ESP32QSPI(LCD_CS, LCD_SCK, LCD_D0, LCD_D1, LCD_D2, LCD_D3);
  gfx = new ES3C35P_ST77922(bus, GFX_NOT_DEFINED, 0, true /* ips */, LCD_WIDTH, LCD_HEIGHT);

  if (!gfx->begin(40000000)) {
    Serial.println("[LCD] ST77922 QSPI begin() failed");
    return false;
  }

  gfx->fillScreen(COL_BG_NORMAL);
  digitalWrite(LCD_BL, HIGH);
  displayReady = true;
  Serial.println("[LCD] ST77922 320x480 QSPI initialized");
  return true;
}

void uiDrawStateScreen(EstadoSistema estado, float tempC, float humPct,
                       bool enSobretemp, unsigned long elapsedSobretempMs,
                       bool sensorError, const String &pinMask, bool pinRejected) {
  if (!displayReady) {
    return;
  }

  if (estado == ESTADO_NORMAL) {
    lastNormalTemp = "";
    lastNormalHum = "";
    lastBannerMode = -1;

    gfx->fillScreen(COL_BG_NORMAL);
    gfx->fillRect(0, 0, LCD_WIDTH, 52, COL_HEADER_NORM);
    drawCenteredText("WATCHDOG CADENA DE FRIO", LCD_WIDTH / 2, 10, 2, COL_WHITE, COL_HEADER_NORM);
    drawCenteredText("AUTONOMO FUERA DE BANDA", LCD_WIDTH / 2, 32, 1, COL_CYAN, COL_HEADER_NORM);

    gfx->fillRoundRect(16, 66, 288, 138, 10, COL_CARD_NORMAL);
    gfx->drawRoundRect(16, 66, 288, 138, 10, COL_CYAN);
    drawCenteredText("TEMPERATURA CAMARA", LCD_WIDTH / 2, 76, 2, COL_GRAY, COL_CARD_NORMAL);
    drawNormalReadings(tempC, humPct, true);

    gfx->fillRoundRect(16, 220, 288, 106, 10, COL_CARD_NORMAL);
    gfx->drawRoundRect(16, 220, 288, 106, 10, COL_KEY_BORDER);
    char thrBuf[32];
    snprintf(thrBuf, sizeof(thrBuf), "UMBRAL: %.1f C (%lu s)",
             UMBRAL_TEMP_C, TIEMPO_ANOMALIA_MS / 1000UL);
    drawCenteredText(thrBuf, LCD_WIDTH / 2, 236, 2, COL_WHITE, COL_CARD_NORMAL);
    drawCenteredText("RELE 5V: ACTIVO - NC", LCD_WIDTH / 2, 272, 2, COL_GREEN, COL_CARD_NORMAL);
    drawCenteredText("DESBLOQUEO FISICO: PIN", LCD_WIDTH / 2, 300, 1, COL_GRAY, COL_CARD_NORMAL);

    drawNormalBanner(enSobretemp, elapsedSobretempMs, sensorError, true);
    drawCenteredText("RNF-01: SIN WIFI / BT / WEB", LCD_WIDTH / 2, 456, 1, COL_GRAY, COL_BG_NORMAL);
  } else {
    lastAlarmTemp = "";
    lastAlarmPin = "__init__";
    lastAlarmPinReject = -1;

    gfx->fillScreen(COL_BG_ALARM);
    gfx->fillRect(0, 0, LCD_WIDTH, 52, COL_RED);
    drawCenteredText("ALERTA: POSIBLE SABOTAJE", LCD_WIDTH / 2, 16, 2, COL_WHITE, COL_RED);

    gfx->fillRoundRect(16, 62, 288, 68, 8, COL_CARD_ALARM);
    gfx->drawRoundRect(16, 62, 288, 68, 8, COL_RED);
    drawAlarmTemp(tempC, true);
    drawCenteredText("CORTE DE EMERGENCIA ACTIVO", LCD_WIDTH / 2, 108, 1, COL_AMBER, COL_CARD_ALARM);

    drawAlarmPinBox(pinMask, pinRejected, true);
    drawKeypad();
  }
}

void uiUpdateNormalDynamic(float tempC, float humPct, bool enSobretemp,
                           unsigned long elapsedSobretempMs, bool sensorError) {
  if (!displayReady) {
    return;
  }
  drawNormalReadings(tempC, humPct, false);
  drawNormalBanner(enSobretemp, elapsedSobretempMs, sensorError, false);
}

void uiUpdateAlarmDynamic(float tempC, const String &pinMask, bool pinRejected) {
  if (!displayReady) {
    return;
  }
  drawAlarmTemp(tempC, false);
  drawAlarmPinBox(pinMask, pinRejected, false);
}

KeypadEvent uiMapTouchToKey(int16_t x, int16_t y) {
  KeypadEvent ev{KEY_NONE, '\0'};
  if (x < KEYPAD_X0 || y < KEYPAD_Y0) {
    return ev;
  }

  int16_t relX = x - KEYPAD_X0;
  int16_t relY = y - KEYPAD_Y0;
  int16_t pitchX = KEY_W + KEY_GAP;
  int16_t pitchY = KEY_H + KEY_GAP;

  int col = relX / pitchX;
  int row = relY / pitchY;
  if (col < 0 || col >= 3 || row < 0 || row >= 4) {
    return ev;
  }

  // Ignore taps landing inside the gap between buttons.
  if ((relX % pitchX) >= KEY_W || (relY % pitchY) >= KEY_H) {
    return ev;
  }

  static const char kDigits[3][3] = {
      {'1', '2', '3'},
      {'4', '5', '6'},
      {'7', '8', '9'},
  };

  if (row < 3) {
    ev.action = KEY_DIGIT;
    ev.digit = kDigits[row][col];
  } else if (col == 0) {
    ev.action = KEY_CLEAR;
  } else if (col == 1) {
    ev.action = KEY_DIGIT;
    ev.digit = '0';
  } else {
    ev.action = KEY_OK;
  }
  return ev;
}
