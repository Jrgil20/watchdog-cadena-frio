#include "display_ui.h"
#include <Arduino_GFX_Library.h>
#include <driver/spi_master.h>
#include <esp_heap_caps.h>
#include <stdio.h>
#include <string.h>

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

constexpr size_t kChunkRows   = 16;
constexpr size_t kChunkPixels = LCD_WIDTH * kChunkRows; // 5120 px = 10240 bytes

spi_device_handle_t spiDev = nullptr;
uint8_t *cmdDmaBuf = nullptr;
uint16_t *pixelDmaBuf = nullptr;
Arduino_Canvas *gfx = nullptr;
bool displayReady = false;

// Cached strings/flags to skip redundant flushes and prevent unnecessary SPI transfers.
String lastNormalTemp = "";
String lastNormalHum = "";
int lastBannerMode = -1; // 0=ok, 1=pre-alert, 2=sensor-error
unsigned long lastPreAlertSec = 999UL;

String lastAlarmTemp = "";
String lastAlarmPin = "__init__";
int lastAlarmPinReject = -1;

struct InitCmd {
  uint8_t reg;
  uint8_t len;
  uint8_t data[16];
};

// Verified ES3C35P 320x480 ST77922 QSPI factory init table (from jlmeredith/ES3C35P).
static const InitCmd kSt77922InitSeq[] = {
    {0xF1, 1, {0x00}},
    {0x60, 3, {0x00, 0x00, 0x00}},
    {0x65, 1, {0x80}},
    {0x79, 1, {0x06}},
    {0x7B, 3, {0x00, 0x08, 0x08}},
    {0x80, 11, {0x55, 0x62, 0x2F, 0x17, 0xF0, 0x52, 0x70, 0xD2, 0x52, 0x62, 0xEA}},
    {0x81, 4, {0x26, 0x52, 0x72, 0x27}},
    {0x84, 2, {0x92, 0x25}},
    {0x87, 6, {0x10, 0x10, 0x58, 0x00, 0x02, 0x3A}},
    {0x88, 15, {0x00, 0x00, 0x2C, 0x10, 0x04, 0x00, 0x00, 0x00, 0x01, 0x01, 0x01, 0x01, 0x01, 0x00, 0x06}},
    {0x89, 3, {0x00, 0x00, 0x00}},
    {0x8A, 11, {0x13, 0x00, 0x2C, 0x00, 0x00, 0x2C, 0x10, 0x10, 0x00, 0x3E, 0x19}},
    {0x8B, 9, {0x15, 0xB1, 0xB1, 0x44, 0x96, 0x2C, 0x10, 0x97, 0x8E}},
    {0x8C, 13, {0x1D, 0xB1, 0xB1, 0x44, 0x96, 0x2C, 0x10, 0x50, 0x0F, 0x01, 0xC5, 0x12, 0x09}},
    {0x8D, 1, {0x0C}},
    {0x8E, 6, {0x33, 0x01, 0x0C, 0x13, 0x01, 0x01}},
    {0xB3, 2, {0x00, 0x30}},
    {0xF1, 1, {0x00}},
    {0x71, 1, {0xD0}},
    {0x66, 2, {0x02, 0x3F}},
    {0xBE, 3, {0x26, 0x00, 0x9D}},
    {0x70, 12, {0x01, 0xA6, 0x11, 0x40, 0xE0, 0x00, 0x11, 0x60, 0x11, 0x00, 0x00, 0x1A}},
    {0x90, 9, {0x04, 0x04, 0x55, 0x74, 0x00, 0x40, 0x43, 0x2D, 0x2D}},
    {0x91, 9, {0x04, 0x04, 0x55, 0x75, 0x00, 0x40, 0x42, 0x2D, 0x2D}},
    {0x92, 10, {0x04, 0x44, 0x55, 0xC0, 0x06, 0x00, 0x07, 0x05, 0x90, 0x2D}},
    {0x93, 10, {0x04, 0x43, 0x11, 0x00, 0x00, 0x00, 0x00, 0x05, 0x90, 0x2D}},
    {0x94, 6, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
    {0x95, 5, {0x96, 0x16, 0x00, 0x00, 0xFF}},
    {0x96, 12, {0x44, 0x53, 0x03, 0x12, 0x23, 0x24, 0x06, 0x05, 0x9A, 0x2D, 0x00, 0x44}},
    {0x97, 12, {0x44, 0x53, 0x47, 0x56, 0x20, 0x20, 0x02, 0x01, 0x9A, 0x2D, 0x00, 0x44}},
    {0xBA, 5, {0x55, 0x9A, 0x2D, 0x9A, 0x2D}},
    {0x9A, 7, {0x40, 0x00, 0x06, 0x00, 0x00, 0x00, 0x00}},
    {0x9B, 7, {0x00, 0x00, 0x06, 0x00, 0x00, 0x00, 0x00}},
    {0x9C, 13, {0x5C, 0x12, 0x00, 0x00, 0x10, 0x12, 0x00, 0x00, 0x10, 0x02, 0x00, 0x00, 0x00}},
    {0x9D, 8, {0x8A, 0x51, 0x00, 0x00, 0x00, 0x80, 0x1E, 0x01}},
    {0x9E, 7, {0x51, 0x00, 0x00, 0x00, 0x80, 0x1E, 0x01}},
    {0xB4, 12, {0x1D, 0x1C, 0x1E, 0x0B, 0x14, 0x02, 0x13, 0x09, 0x1E, 0x00, 0x1E, 0x10}},
    {0xB5, 12, {0x1D, 0x1C, 0x1E, 0x0A, 0x15, 0x03, 0x11, 0x08, 0x1E, 0x01, 0x1E, 0x12}},
    {0xB6, 7, {0x77, 0x77, 0x00, 0x0A, 0xFF, 0x0A, 0xFF}},
    {0x86, 14, {0xC6, 0x04, 0xB1, 0x02, 0x58, 0x12, 0x58, 0x0C, 0x13, 0x01, 0xA5, 0x00, 0xA5, 0xA5}},
    {0xB7, 16, {0x07, 0x0A, 0x0E, 0x06, 0x05, 0x03, 0x2B, 0x03, 0x03, 0x42, 0x07, 0x10, 0x10, 0x2E, 0x3F, 0x0D}},
    {0xB8, 16, {0x07, 0x0A, 0x0D, 0x05, 0x05, 0x02, 0x2B, 0x02, 0x03, 0x42, 0x06, 0x10, 0x0F, 0x2E, 0x3F, 0x0D}},
    {0xB9, 2, {0x23, 0x23}},
    {0xBF, 6, {0x10, 0x14, 0x14, 0x0B, 0x0B, 0x0B}},
    {0xF2, 1, {0x00}},
    {0x73, 5, {0x04, 0xDA, 0x12, 0x54, 0x47}},
    {0x77, 5, {0x6B, 0x5B, 0xFD, 0xC3, 0xC5}},
    {0x7A, 2, {0x15, 0x27}},
    {0x7B, 2, {0x04, 0x57}},
    {0x7E, 2, {0x01, 0x0E}},
    {0xBF, 1, {0x36}},
    {0xE3, 2, {0x40, 0x40}},
    {0xF0, 1, {0x00}},
    {0xD0, 1, {0x00}},
    {0x2A, 4, {0x00, 0x00, 0x01, 0x3F}}, // 0..319
    {0x2B, 4, {0x00, 0x00, 0x01, 0xDF}}, // 0..479
};

void qspiWriteCmd(uint8_t reg, const uint8_t *data, size_t len) {
  spi_transaction_ext_t t;
  memset(&t, 0, sizeof(t));
  t.base.flags = 0; // 1-line cmd (0x02), 1-line addr (reg << 8), 1-line data
  t.base.cmd = 0x02;
  t.base.addr = static_cast<uint32_t>(reg) << 8;
  if (len > 0 && data != nullptr) {
    memcpy(cmdDmaBuf, data, len);
    t.base.tx_buffer = cmdDmaBuf;
    t.base.length = len * 8;
  }

  digitalWrite(LCD_CS, LOW);
  spi_device_polling_transmit(spiDev, &t.base);
  digitalWrite(LCD_CS, HIGH);
}

void st77922InitPanel() {
  qspiWriteCmd(0x01, nullptr, 0); // SWRESET
  delay(120);

  for (size_t i = 0; i < sizeof(kSt77922InitSeq) / sizeof(kSt77922InitSeq[0]); ++i) {
    qspiWriteCmd(kSt77922InitSeq[i].reg, kSt77922InitSeq[i].data, kSt77922InitSeq[i].len);
  }

  const uint8_t colmod = 0x55; // 16-bit RGB565
  const uint8_t madctl = 0x00; // RGB portrait
  qspiWriteCmd(0x3A, &colmod, 1);
  qspiWriteCmd(0x36, &madctl, 1);
  qspiWriteCmd(0x21, nullptr, 0); // INVON
  qspiWriteCmd(0x11, nullptr, 0); // SLPOUT
  delay(150);
  qspiWriteCmd(0x29, nullptr, 0); // DISPON
  delay(30);
}

void flushDisplay() {
  if (!displayReady || gfx == nullptr) {
    return;
  }

  static const uint8_t caset[4] = {0x00, 0x00, 0x01, 0x3F};
  static const uint8_t raset[4] = {0x00, 0x00, 0x01, 0xDF};
  qspiWriteCmd(0x2A, caset, 4);
  qspiWriteCmd(0x2B, raset, 4);

  uint16_t *fb = gfx->getFramebuffer();
  size_t totalPixels = static_cast<size_t>(LCD_WIDTH) * LCD_HEIGHT;
  size_t offset = 0;
  bool firstChunk = true;

  digitalWrite(LCD_CS, LOW);
  while (offset < totalPixels) {
    size_t chunk = totalPixels - offset;
    if (chunk > kChunkPixels) {
      chunk = kChunkPixels;
    }

    for (size_t i = 0; i < chunk; ++i) {
      uint16_t px = fb[offset + i];
      pixelDmaBuf[i] = static_cast<uint16_t>((px >> 8) | (px << 8));
    }

    spi_transaction_ext_t t;
    memset(&t, 0, sizeof(t));
    if (firstChunk) {
      // 1-line cmd (0x32), 1-line addr (0x002C00 = RAMWR), 4-line QIO pixel data
      t.base.flags = SPI_TRANS_MODE_QIO;
      t.base.cmd = 0x32;
      t.base.addr = 0x002C00;
      firstChunk = false;
    } else {
      t.base.flags = SPI_TRANS_MODE_QIO | SPI_TRANS_VARIABLE_CMD |
                     SPI_TRANS_VARIABLE_ADDR | SPI_TRANS_VARIABLE_DUMMY;
      t.command_bits = 0;
      t.address_bits = 0;
      t.dummy_bits = 0;
    }
    t.base.tx_buffer = pixelDmaBuf;
    t.base.length = chunk * 16;

    spi_device_polling_transmit(spiDev, &t.base);
    offset += chunk;
  }
  digitalWrite(LCD_CS, HIGH);
}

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

bool drawNormalReadings(float tempC, float humPct, bool force) {
  char tBuf[16];
  char hBuf[24];
  formatTemp(tempC, tBuf, sizeof(tBuf));
  formatHum(humPct, hBuf, sizeof(hBuf));

  String tStr(tBuf);
  String hStr(hBuf);
  bool dirty = false;

  if (force || tStr != lastNormalTemp) {
    lastNormalTemp = tStr;
    gfx->fillRect(22, 98, 276, 48, COL_CARD_NORMAL);
    uint16_t tempColor = (!isnan(tempC) && tempC >= UMBRAL_TEMP_C) ? COL_AMBER : COL_GREEN;
    drawCenteredText(tBuf, LCD_WIDTH / 2, 104, 5, tempColor, COL_CARD_NORMAL);
    dirty = true;
  }

  if (force || hStr != lastNormalHum) {
    lastNormalHum = hStr;
    gfx->fillRect(22, 162, 276, 26, COL_CARD_NORMAL);
    drawCenteredText(hBuf, LCD_WIDTH / 2, 166, 2, COL_CYAN, COL_CARD_NORMAL);
    dirty = true;
  }
  return dirty;
}

bool drawNormalBanner(bool enSobretemp, unsigned long elapsedSobretempMs,
                      bool sensorError, unsigned long graceRemainingMs, bool force) {
  int mode = 0; // 0=ok, 1=pre-alert, 2=sensor-error, 3=post-pin-grace
  unsigned long remainingSec = 0;
  if (sensorError) {
    mode = 2;
  } else if (graceRemainingMs > 0) {
    mode = 3;
    remainingSec = (graceRemainingMs + 999UL) / 1000UL;
  } else if (enSobretemp) {
    mode = 1;
    unsigned long remMs = (elapsedSobretempMs < TIEMPO_ANOMALIA_MS)
                              ? (TIEMPO_ANOMALIA_MS - elapsedSobretempMs)
                              : 0;
    remainingSec = (remMs + 999UL) / 1000UL;
  }

  if (!force && mode == lastBannerMode &&
      ((mode != 1 && mode != 3) || remainingSec == lastPreAlertSec)) {
    return false;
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
  } else if (mode == 3) {
    bg = COL_CARD_NORMAL;
    border = COL_CYAN;
  }

  gfx->fillRoundRect(16, 342, 288, 96, 10, bg);
  gfx->drawRoundRect(16, 342, 288, 96, 10, border);

  if (mode == 2) {
    drawCenteredText("ERROR SENSOR DHT11", LCD_WIDTH / 2, 366, 2, COL_WHITE, bg);
    drawCenteredText("VERIFICAR CABLE IO46", LCD_WIDTH / 2, 398, 2, COL_AMBER, bg);
  } else if (mode == 3) {
    char msg[32];
    snprintf(msg, sizeof(msg), "VIGILANCIA EN %lu s", remainingSec);
    drawCenteredText("DESBLOQUEADO (GRACIA)", LCD_WIDTH / 2, 364, 2, COL_CYAN, bg);
    drawCenteredText(msg, LCD_WIDTH / 2, 398, 2, COL_WHITE, bg);
  } else if (mode == 1) {
    char msg[32];
    snprintf(msg, sizeof(msg), "CORTE EN %lu s", remainingSec);
    drawCenteredText("PRE-ALERTA SOBRETEMP.", LCD_WIDTH / 2, 364, 2, COL_AMBER, bg);
    drawCenteredText(msg, LCD_WIDTH / 2, 398, 2, COL_WHITE, bg);
  } else {
    drawCenteredText("OPERACION SEGURA", LCD_WIDTH / 2, 366, 2, COL_GREEN, bg);
    drawCenteredText("CARGA DE FRIO ACTIVA", LCD_WIDTH / 2, 398, 2, COL_WHITE, bg);
  }
  return true;
}

bool drawAlarmTemp(float tempC, bool force) {
  char tBuf[16];
  formatTemp(tempC, tBuf, sizeof(tBuf));
  String tStr(tBuf);
  if (!force && tStr == lastAlarmTemp) {
    return false;
  }
  lastAlarmTemp = tStr;
  gfx->fillRect(20, 68, 280, 34, COL_CARD_ALARM);
  drawCenteredText(tBuf, LCD_WIDTH / 2, 72, 3, COL_RED, COL_CARD_ALARM);
  return true;
}

bool drawAlarmPinBox(const String &pinMask, bool pinRejected, bool force) {
  int rejectFlag = pinRejected ? 1 : 0;
  if (!force && pinMask == lastAlarmPin && rejectFlag == lastAlarmPinReject) {
    return false;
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
  return true;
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
  pinMode(LCD_CS, OUTPUT);
  digitalWrite(LCD_CS, HIGH);

  cmdDmaBuf = static_cast<uint8_t *>(heap_caps_malloc(32, MALLOC_CAP_DMA));
  pixelDmaBuf = static_cast<uint16_t *>(heap_caps_aligned_alloc(16, kChunkPixels * 2, MALLOC_CAP_DMA));
  if (!cmdDmaBuf || !pixelDmaBuf) {
    Serial.println("[LCD] DMA buffer allocation failed");
    return false;
  }

  spi_bus_config_t buscfg = {};
  buscfg.mosi_io_num = LCD_D0;
  buscfg.miso_io_num = LCD_D1;
  buscfg.sclk_io_num = LCD_SCK;
  buscfg.quadwp_io_num = LCD_D2;
  buscfg.quadhd_io_num = LCD_D3;
  buscfg.data4_io_num = -1;
  buscfg.data5_io_num = -1;
  buscfg.data6_io_num = -1;
  buscfg.data7_io_num = -1;
  buscfg.max_transfer_sz = kChunkPixels * 2 + 8;
  buscfg.flags = SPICOMMON_BUSFLAG_MASTER | SPICOMMON_BUSFLAG_GPIO_PINS;

  if (spi_bus_initialize(SPI2_HOST, &buscfg, SPI_DMA_CH_AUTO) != ESP_OK) {
    Serial.println("[LCD] QSPI bus init failed");
    return false;
  }

  spi_device_interface_config_t devcfg = {};
  devcfg.command_bits = 8;
  devcfg.address_bits = 24;
  devcfg.mode = 0;
  devcfg.clock_speed_hz = 40000000;
  devcfg.spics_io_num = -1;
  devcfg.flags = SPI_DEVICE_HALFDUPLEX;
  devcfg.queue_size = 1;

  if (spi_bus_add_device(SPI2_HOST, &devcfg, &spiDev) != ESP_OK) {
    Serial.println("[LCD] QSPI add device failed");
    return false;
  }

  gfx = new Arduino_Canvas(LCD_WIDTH, LCD_HEIGHT, nullptr);
  if (!gfx || !gfx->begin(GFX_SKIP_OUTPUT_BEGIN)) {
    Serial.println("[LCD] Canvas framebuffer allocation failed");
    return false;
  }

  st77922InitPanel();
  displayReady = true;

  gfx->fillScreen(COL_BG_NORMAL);
  flushDisplay();
  digitalWrite(LCD_BL, HIGH);
  Serial.println("[LCD] ST77922 320x480 QSPI initialized");
  return true;
}

void uiDrawStateScreen(EstadoSistema estado, float tempC, float humPct,
                       bool enSobretemp, unsigned long elapsedSobretempMs,
                       bool sensorError, const String &pinMask, bool pinRejected,
                       unsigned long graceRemainingMs) {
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

    drawNormalBanner(enSobretemp, elapsedSobretempMs, sensorError, graceRemainingMs, true);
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

  flushDisplay();
}

void uiUpdateNormalDynamic(float tempC, float humPct, bool enSobretemp,
                           unsigned long elapsedSobretempMs, bool sensorError,
                           unsigned long graceRemainingMs) {
  if (!displayReady) {
    return;
  }
  bool dirty = drawNormalReadings(tempC, humPct, false);
  if (drawNormalBanner(enSobretemp, elapsedSobretempMs, sensorError, graceRemainingMs, false)) {
    dirty = true;
  }
  if (dirty) {
    flushDisplay();
  }
}

void uiUpdateAlarmDynamic(float tempC, const String &pinMask, bool pinRejected) {
  if (!displayReady) {
    return;
  }
  bool dirty = drawAlarmTemp(tempC, false);
  if (drawAlarmPinBox(pinMask, pinRejected, false)) {
    dirty = true;
  }
  if (dirty) {
    flushDisplay();
  }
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
