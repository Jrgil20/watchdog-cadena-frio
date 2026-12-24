#include "event_log.h"

#include <math.h>
#include <stdio.h>

size_t eventLogFormatCsv(char* out, size_t outSize, unsigned long uptimeMs,
                         const char* eventName, float tempC, float humPct,
                         bool relayHigh, const char* detail) {
  if (!out || outSize == 0) {
    return 0;
  }

  char tempBuf[16];
  char humBuf[16];

  if (isnan(tempC)) {
    snprintf(tempBuf, sizeof(tempBuf), "NA");
  } else {
    snprintf(tempBuf, sizeof(tempBuf), "%.1f", tempC);
  }

  if (isnan(humPct)) {
    snprintf(humBuf, sizeof(humBuf), "NA");
  } else {
    snprintf(humBuf, sizeof(humBuf), "%.0f", humPct);
  }

  const char* ev = (eventName && eventName[0] != '\0') ? eventName : "EVENTO";
  const char* det = detail ? detail : "";

  int n = snprintf(out, outSize, "%lu,%s,%s,%s,%d,%s\n", uptimeMs, ev, tempBuf,
                   humBuf, relayHigh ? 1 : 0, det);
  if (n < 0) {
    out[0] = '\0';
    return 0;
  }
  return static_cast<size_t>(n < static_cast<int>(outSize) ? n : outSize - 1);
}

#ifdef ARDUINO
#include "config.h"
#include <Arduino.h>

#if ENABLE_SD_LOG
#include <SD_MMC.h>

static bool sdReady = false;
static constexpr char SD_CSV_HEADER[] =
    "uptime_ms,evento,temp_c,hum_pct,rele_high,detalle\n";

bool eventLogInit() {
  sdReady = false;
  if (!SD_MMC.setPins(SD_MMC_CLK_PIN, SD_MMC_CMD_PIN, SD_MMC_D0_PIN,
                      SD_MMC_D1_PIN, SD_MMC_D2_PIN, SD_MMC_D3_PIN)) {
    Serial.println("[SD] Error configurando pines SD_MMC; registro desactivado");
    return false;
  }

  // Mount in 1-bit mode first for robustness across microSD cards; fail softly.
  if (!SD_MMC.begin("/sdcard", true)) {
    Serial.println("[SD] No se detecto tarjeta microSD; el watchdog opera sin log SD");
    return false;
  }

  sdReady = true;
  if (!SD_MMC.exists(SD_LOG_PATH)) {
    File f = SD_MMC.open(SD_LOG_PATH, FILE_WRITE);
    if (f) {
      f.print(SD_CSV_HEADER);
      f.close();
    } else {
      Serial.println("[SD] Aviso: no se pudo crear el archivo de eventos");
      sdReady = false;
      return false;
    }
  }

  Serial.printf("[SD] Registro persistente activo en %s\n", SD_LOG_PATH);
  return true;
}

bool eventLogIsReady() {
  return sdReady;
}

bool eventLogRecord(unsigned long uptimeMs, const char* eventName, float tempC,
                    float humPct, bool relayHigh, const char* detail) {
  if (!sdReady) {
    return false;
  }

  char line[160];
  size_t len = eventLogFormatCsv(line, sizeof(line), uptimeMs, eventName, tempC,
                                 humPct, relayHigh, detail);
  if (len == 0) {
    return false;
  }

  File f = SD_MMC.open(SD_LOG_PATH, FILE_APPEND);
  if (!f) {
    Serial.println("[SD] Aviso: error abriendo archivo para append");
    return false;
  }

  size_t written = f.write(reinterpret_cast<const uint8_t*>(line), len);
  f.flush();
  f.close();
  return written == len;
}

void eventLogDumpToSerial() {
  if (!sdReady) {
    Serial.println("[SD] Registro microSD no disponible");
    return;
  }

  File f = SD_MMC.open(SD_LOG_PATH, FILE_READ);
  if (!f) {
    Serial.println("[SD] No se pudo abrir el archivo de eventos");
    return;
  }

  Serial.println("--- INICIO /eventos.csv ---");
  while (f.available()) {
    Serial.write(f.read());
  }
  Serial.println("--- FIN /eventos.csv ---");
  f.close();
}

#else

bool eventLogInit() {
  return false;
}

bool eventLogIsReady() {
  return false;
}

bool eventLogRecord(unsigned long, const char*, float, float, bool,
                    const char*) {
  return false;
}

void eventLogDumpToSerial() {
  Serial.println("[SD] Registro microSD desactivado en compilacion (ENABLE_SD_LOG=0)");
}

#endif  // ENABLE_SD_LOG
#endif  // ARDUINO
