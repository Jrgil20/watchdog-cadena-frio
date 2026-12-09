#include "audio_alarm.h"
#include "config.h"
#include <Wire.h>
#include <driver/i2s.h>

namespace {

constexpr i2s_port_t kI2sPort = I2S_NUM_0;
constexpr uint32_t kSampleRateHz = 16000;
constexpr size_t kToneFrames = 64; // 4 cycles of 1 kHz / 8 cycles of 2 kHz at 16 kHz

bool i2sReady = false;
bool codecReady = false;
bool alarmEnabled = false;
bool beepPhaseOn = false;
unsigned long lastToggleMs = 0;

int16_t toneStereoBuf[kToneFrames * 2];

bool es8311WriteReg(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(ES8311_I2C_ADDR);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}

void buildToneBuffer() {
  // 2 kHz square-ish tone at 16 kHz sample rate (period = 8 samples)
  constexpr int16_t kAmp = 10000;
  for (size_t i = 0; i < kToneFrames; ++i) {
    int16_t sample = ((i % 8) < 4) ? kAmp : -kAmp;
    toneStereoBuf[i * 2] = sample;
    toneStereoBuf[i * 2 + 1] = sample;
  }
}

void setAmpEnabled(bool enabled) {
  // ES3C35P FM8002E: LOW enables speaker output, HIGH places amp in shutdown.
  digitalWrite(AUDIO_PA_EN_PIN, enabled ? LOW : HIGH);
}

} // namespace

bool audioInit() {
  pinMode(AUDIO_PA_EN_PIN, OUTPUT);
  setAmpEnabled(false);
  buildToneBuffer();

  i2s_config_t i2sConfig = {
      .mode = static_cast<i2s_mode_t>(I2S_MODE_MASTER | I2S_MODE_TX),
      .sample_rate = kSampleRateHz,
      .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
      .channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT,
      .communication_format = I2S_COMM_FORMAT_STAND_I2S,
      .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
      .dma_buf_count = 4,
      .dma_buf_len = 128,
      .use_apll = false,
      .tx_desc_auto_clear = true,
      .fixed_mclk = 0,
  };

  i2s_pin_config_t pinConfig = {
      .mck_io_num = AUDIO_I2S_MCLK,
      .bck_io_num = AUDIO_I2S_BCLK,
      .ws_io_num = AUDIO_I2S_LRCK,
      .data_out_num = AUDIO_I2S_DOUT,
      .data_in_num = AUDIO_I2S_DIN,
  };

  if (i2s_driver_install(kI2sPort, &i2sConfig, 0, nullptr) != ESP_OK) {
    Serial.println("[AUDIO] I2S driver install failed");
    return false;
  }
  if (i2s_set_pin(kI2sPort, &pinConfig) != ESP_OK) {
    Serial.println("[AUDIO] I2S set pin failed");
    return false;
  }
  i2s_zero_dma_buffer(kI2sPort);
  i2sReady = true;

  // ES8311 requires active MCLK/BCLK/LRCK before codec initialization.
  Wire.beginTransmission(ES8311_I2C_ADDR);
  if (Wire.endTransmission() != 0) {
    Serial.printf("[AUDIO] ES8311 0x%02X not detected\n", ES8311_I2C_ADDR);
    return false;
  }

  es8311WriteReg(0x00, 0x1F);
  delay(20);
  es8311WriteReg(0x00, 0x80); // Power on, slave I2S mode
  es8311WriteReg(0x01, 0x3F);
  es8311WriteReg(0x02, 0x00);
  es8311WriteReg(0x03, 0x10);
  es8311WriteReg(0x04, 0x10);
  es8311WriteReg(0x05, 0x00);
  es8311WriteReg(0x06, 0x03);
  es8311WriteReg(0x07, 0x00);
  es8311WriteReg(0x08, 0xFF);
  es8311WriteReg(0x09, 0x0C); // 16-bit Philips I2S
  es8311WriteReg(0x0A, 0x0C);
  es8311WriteReg(0x0D, 0x01); // Enable DAC analog path
  es8311WriteReg(0x0E, 0x02);
  es8311WriteReg(0x12, 0x00); // DAC power on
  es8311WriteReg(0x13, 0x10); // Enable output to HP/SPK driver
  es8311WriteReg(0x32, 0xBF); // DAC volume (~moderate loud)
  es8311WriteReg(0x44, 0x08);

  codecReady = true;
  Serial.println("[AUDIO] ES8311 + I2S initialized (amp muted)");
  return true;
}

void audioSetAlarm(bool active, unsigned long nowMs) {
  alarmEnabled = active;
  if (active) {
    beepPhaseOn = true;
    lastToggleMs = nowMs;
    if (codecReady) {
      setAmpEnabled(true);
    }
  } else {
    beepPhaseOn = false;
    setAmpEnabled(false);
    if (i2sReady) {
      i2s_zero_dma_buffer(kI2sPort);
    }
  }
}

void audioUpdate(unsigned long nowMs) {
  if (!alarmEnabled || !i2sReady || !codecReady) {
    return;
  }

  if (nowMs - lastToggleMs >= BEEP_INTERVAL_MS) {
    lastToggleMs = nowMs;
    beepPhaseOn = !beepPhaseOn;
    setAmpEnabled(beepPhaseOn);
    if (!beepPhaseOn) {
      i2s_zero_dma_buffer(kI2sPort);
      return;
    }
  }

  if (beepPhaseOn) {
    size_t bytesWritten = 0;
    // ticks_to_wait = 0 keeps loop() strictly non-blocking.
    i2s_write(kI2sPort, toneStereoBuf, sizeof(toneStereoBuf), &bytesWritten, 0);
  }
}
