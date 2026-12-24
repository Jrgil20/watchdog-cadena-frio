#pragma once

#include <Arduino.h>

// ============================================================================
// Watchdog Independiente de Cadena de Frio — Hardware & FSM Configuration
// Board: Hosyond ESP32-S3 3.5" CYD Capacitive Touch (LCDWiki ES3C35P)
// RNF-01: Strictly offline — NO Wi-Fi, Bluetooth, WebServer, or MQTT.
// ============================================================================

// --- External Peripherals (JST IO Port, 3.3V logic) ---
// IO38/IO39 are reserved for the internal I2C bus (touch 0x55 + ES8311 0x18).
constexpr int PIN_RELE = 45;  // LOW = safe (NC closed, load ON); HIGH = emergency cut
constexpr int PIN_DHT  = 46;  // DHT11 DATA (3.3V, 4.7-10k pull-up)

// --- Internal LCD Display (ST77922 320x480 over QSPI, RST tied to EN) ---
constexpr int LCD_WIDTH  = 320;
constexpr int LCD_HEIGHT = 480;
constexpr int LCD_CS     = 10;
constexpr int LCD_SCK    = 12;
constexpr int LCD_D0     = 11;
constexpr int LCD_D1     = 13;
constexpr int LCD_D2     = 14;
constexpr int LCD_D3     = 9;
constexpr int LCD_BL     = 41;

// --- Internal Shared I2C Bus (Capacitive Touch + ES8311 Audio Codec) ---
constexpr int I2C_SDA_PIN        = 38;
constexpr int I2C_SCL_PIN        = 39;
constexpr uint32_t I2C_FREQ_HZ   = 400000;

// --- Capacitive Touch Controller (ST77922 integrated Sitronix block) ---
constexpr uint8_t TOUCH_I2C_ADDR = 0x55;
constexpr int TOUCH_INT_PIN      = 47;
constexpr int TOUCH_RST_PIN      = 48;

// --- Audio Subsystem (ES8311 Codec + FM8002E Amplifier) ---
constexpr uint8_t ES8311_I2C_ADDR = 0x18;
constexpr int AUDIO_PA_EN_PIN     = 1;   // LOW enables FM8002E amp, HIGH mutes
constexpr int AUDIO_I2S_MCLK      = 17;
constexpr int AUDIO_I2S_BCLK      = 18;
constexpr int AUDIO_I2S_LRCK      = 21;
constexpr int AUDIO_I2S_DOUT      = 15;
constexpr int AUDIO_I2S_DIN       = 16;

// --- Optional Offline Event Log (ES3C35P built-in microSD / SD_MMC) ---
// Disabled by default because the physical ES3C35P board is not currently
// available for hardware validation. In Wokwi, SD logging runs over SPI.
// Pins per LCDWiki ES3C35P schematic (CLK=5, CMD=4, D0=6, D1=7, D2=2, D3=3).
#ifndef ENABLE_SD_LOG
#define ENABLE_SD_LOG 0
#endif
constexpr char SD_LOG_PATH[]  = "/eventos.csv";
constexpr int SD_MMC_CLK_PIN  = 5;
constexpr int SD_MMC_CMD_PIN  = 4;
constexpr int SD_MMC_D0_PIN   = 6;
constexpr int SD_MMC_D1_PIN   = 7;
constexpr int SD_MMC_D2_PIN   = 2;
constexpr int SD_MMC_D3_PIN   = 3;

// --- Safety FSM Parameters ---
constexpr float UMBRAL_TEMP_C                   = 28.0f;
constexpr unsigned long TIEMPO_ANOMALIA_MS      = 5000UL;
constexpr unsigned long TIEMPO_GRACIA_POST_PIN_MS = 30000UL;
constexpr unsigned long DHT_INTERVAL_MS         = 2000UL;
constexpr unsigned long TOUCH_DEBOUNCE_MS       = 120UL;
constexpr unsigned long BEEP_INTERVAL_MS        = 500UL;
constexpr uint8_t MAX_SENSOR_FAILS          = 3;
constexpr size_t PIN_MAX_LEN                = 4;
constexpr char PIN_CORRECTO[]               = "1234";

// --- System States ---
enum EstadoSistema : uint8_t {
  ESTADO_NORMAL = 0,
  ESTADO_ALARMA_BLOQUEADA = 1
};
