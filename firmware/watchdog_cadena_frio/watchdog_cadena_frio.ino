/*
 * Watchdog Independiente de Cadena de Frio — Firmware de Produccion
 * -----------------------------------------------------------------
 * Placa: Hosyond ESP32-S3 3.5" CYD Capacitive Touch (LCDWiki ES3C35P)
 * RNF-01: Aislamiento estricto de red (sin Wi-Fi, Bluetooth, Web ni MQTT).
 * Arquitectura no bloqueante: loop() controlado exclusivamente por millis().
 */

#include "audio_alarm.h"
#include "config.h"
#include "display_ui.h"
#include "event_log.h"
#include "touch_driver.h"
#include <Arduino.h>
#include <DHT.h>
#include <Wire.h>

DHT dht(PIN_DHT, DHT11);

EstadoSistema estadoActual = ESTADO_NORMAL;
float tempActual = NAN;
float humActual = NAN;

unsigned long ultimaLecturaMs = 0;
unsigned long inicioSobretempMs = 0;
unsigned long inicioGraciaMs = 0;
unsigned long ultimoTouchMs = 0;

bool enSobretemp = false;
bool enGraciaPostPin = false;
uint8_t fallosConsecutivos = 0;
bool errorSensorActivo = false;

String pinIngresado = "";
bool pinRechazado = false;
bool touchWasPressed = false;

static void releSeguro() {
  digitalWrite(PIN_RELE, LOW);
}

static void releCorteEmergencia() {
  digitalWrite(PIN_RELE, HIGH);
}

static String buildPinMask() {
  String mask = "";
  for (size_t i = 0; i < pinIngresado.length(); ++i) {
    mask += '*';
  }
  return mask;
}

static void transicionarAlarma(unsigned long ahoraMs) {
  estadoActual = ESTADO_ALARMA_BLOQUEADA;
  releCorteEmergencia();
  pinIngresado = "";
  pinRechazado = false;
  touchWasPressed = false;

  audioSetAlarm(true, ahoraMs);
  uiDrawStateScreen(estadoActual, tempActual, humActual, enSobretemp,
                    TIEMPO_ANOMALIA_MS, errorSensorActivo, "", false);

  Serial.println();
  Serial.println("[FSM] >>> ESTADO_ALARMA_BLOQUEADA");
  Serial.println("[FSM] Rele IO45=HIGH (NC abierto, carga cortada)");
  Serial.println("[FSM] Ingrese PIN en pantalla tactil (o 1234 + Enter por Serial)");
  eventLogRecord(ahoraMs, "ALARMA_BLOQUEADA", tempActual, humActual, true,
                 "corte_rele");
}

static void validarPin(unsigned long ahoraMs) {
  if (pinIngresado.length() == 0) {
    return;
  }

  Serial.printf("[PIN] Verificando %s\n", buildPinMask().c_str());

  if (pinIngresado == PIN_CORRECTO) {
    audioSetAlarm(false, ahoraMs);
    releSeguro();
    estadoActual = ESTADO_NORMAL;
    enSobretemp = false;
    enGraciaPostPin = true;
    inicioGraciaMs = ahoraMs;
    fallosConsecutivos = 0;
    errorSensorActivo = false;
    pinIngresado = "";
    pinRechazado = false;

    uiDrawStateScreen(estadoActual, tempActual, humActual, false, 0,
                      errorSensorActivo, "", false, TIEMPO_GRACIA_POST_PIN_MS);
    Serial.println("[PIN] Correcto: alarma detenida, rele IO45=LOW, gracia 30 s");
    eventLogRecord(ahoraMs, "PIN_OK", tempActual, humActual, false, "gracia_30s");
  } else {
    pinIngresado = "";
    pinRechazado = true;
    uiUpdateAlarmDynamic(tempActual, "", true);
    Serial.println("[PIN] INCORRECTO: corte fisico y alarma permanecen activos");
    eventLogRecord(ahoraMs, "PIN_FAIL", tempActual, humActual, true,
                   "bloqueo_activo");
  }
}

static void procesarTecladoTactil(unsigned long ahoraMs) {
  TouchPoint pt = touchReadPoint();
  if (!pt.pressed) {
    touchWasPressed = false;
    return;
  }

  if (touchWasPressed || (ahoraMs - ultimoTouchMs < TOUCH_DEBOUNCE_MS)) {
    return;
  }

  KeypadEvent ev = uiMapTouchToKey(pt.x, pt.y);
  if (ev.action == KEY_NONE) {
    return;
  }

  touchWasPressed = true;
  ultimoTouchMs = ahoraMs;
  Serial.printf("[TOUCH] x=%d y=%d action=%u digit=%c\n",
                pt.x, pt.y, static_cast<unsigned>(ev.action),
                ev.digit ? ev.digit : '-');

  if (ev.action == KEY_DIGIT) {
    if (pinIngresado.length() < PIN_MAX_LEN) {
      pinIngresado += ev.digit;
      pinRechazado = false;
      uiUpdateAlarmDynamic(tempActual, buildPinMask(), false);
    }
  } else if (ev.action == KEY_CLEAR) {
    pinIngresado = "";
    pinRechazado = false;
    uiUpdateAlarmDynamic(tempActual, "", false);
  } else if (ev.action == KEY_OK) {
    validarPin(ahoraMs);
  }
}

static void procesarPinSerialFallback(unsigned long ahoraMs) {
  while (Serial.available()) {
    char c = static_cast<char>(Serial.read());
    if (c == '\r' || c == ' ') {
      continue;
    }
    if (c == '\n') {
      validarPin(ahoraMs);
      continue;
    }
    if (c >= '0' && c <= '9') {
      if (pinIngresado.length() < PIN_MAX_LEN) {
        pinIngresado += c;
        pinRechazado = false;
        uiUpdateAlarmDynamic(tempActual, buildPinMask(), false);
      }
    } else if (c == 'b' || c == 'B') {
      pinIngresado = "";
      pinRechazado = false;
      uiUpdateAlarmDynamic(tempActual, "", false);
    }
  }
}

static void leerSensorDht() {
  float t = dht.readTemperature();
  float h = dht.readHumidity();

  if (isnan(t) || isnan(h)) {
    fallosConsecutivos++;
    Serial.printf("[SENSOR] Lectura invalida (%u/%u)\n",
                  fallosConsecutivos, MAX_SENSOR_FAILS);
    if (fallosConsecutivos >= MAX_SENSOR_FAILS) {
      if (!errorSensorActivo) {
        eventLogRecord(millis(), "SENSOR_ERROR", tempActual, humActual,
                       estadoActual == ESTADO_ALARMA_BLOQUEADA,
                       "3_fallos_consecutivos");
      }
      errorSensorActivo = true;
    }
    return;
  }

  if (errorSensorActivo) {
    Serial.println("[SENSOR] Lectura DHT11 recuperada");
    eventLogRecord(millis(), "SENSOR_OK", t, h,
                   estadoActual == ESTADO_ALARMA_BLOQUEADA, "recuperado");
  }
  fallosConsecutivos = 0;
  errorSensorActivo = false;
  tempActual = t;
  humActual = h;

  Serial.printf("[SENSOR] T=%.1f C  H=%.0f %% (umbral %.1f C)\n",
                tempActual, humActual, UMBRAL_TEMP_C);
}

static void evaluarAnomalia(unsigned long ahoraMs) {
  unsigned long graceRemMs = 0;
  if (enGraciaPostPin) {
    unsigned long elapsedGracia = ahoraMs - inicioGraciaMs;
    if (elapsedGracia >= TIEMPO_GRACIA_POST_PIN_MS) {
      enGraciaPostPin = false;
      Serial.println("[FSM] Periodo de gracia finalizado; vigilancia activa");
      eventLogRecord(ahoraMs, "GRACIA_FIN", tempActual, humActual, false,
                     "vigilancia_activa");
    } else {
      enSobretemp = false;
      graceRemMs = TIEMPO_GRACIA_POST_PIN_MS - elapsedGracia;
    }
  }

  if (!enGraciaPostPin && !isnan(tempActual)) {
    if (tempActual >= UMBRAL_TEMP_C) {
      if (!enSobretemp) {
        enSobretemp = true;
        inicioSobretempMs = ahoraMs;
        Serial.printf("[FSM] PRE-ALERTA: %.1f C >= %.1f C; contando %lu ms\n",
                      tempActual, UMBRAL_TEMP_C, TIEMPO_ANOMALIA_MS);
        eventLogRecord(ahoraMs, "PRE_ALERTA", tempActual, humActual, false,
                       "inicio_conteo");
      } else if (ahoraMs - inicioSobretempMs >= TIEMPO_ANOMALIA_MS) {
        transicionarAlarma(ahoraMs);
        return;
      }
    } else if (enSobretemp) {
      enSobretemp = false;
      Serial.printf("[FSM] Anomalia descartada: %.1f C < %.1f C antes de %lu ms\n",
                    tempActual, UMBRAL_TEMP_C, TIEMPO_ANOMALIA_MS);
      eventLogRecord(ahoraMs, "PRE_ALERTA_CANCEL", tempActual, humActual, false,
                     "rebote_termico");
    }
  }

  unsigned long elapsed = enSobretemp ? (ahoraMs - inicioSobretempMs) : 0;
  uiUpdateNormalDynamic(tempActual, humActual, enSobretemp, elapsed,
                        errorSensorActivo, graceRemMs);
}

void setup() {
  // Arranque fail-safe obligatorio: rele LOW (NC cerrado) antes que cualquier otra cosa.
  digitalWrite(PIN_RELE, LOW);
  pinMode(PIN_RELE, OUTPUT);

  Serial.begin(115200);
  Serial.println();
  Serial.println("=== Watchdog Independiente de Cadena de Frio (ES3C35P) ===");
  Serial.println("RNF-01: Modo autonomo sin red | PIN_RELE=IO45 (LOW=seguro) | PIN_DHT=IO46");

  // Inicializar bus I2C interno compartido UNA sola vez (tactil 0x55 + ES8311 0x18).
  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN, I2C_FREQ_HZ);

  dht.begin();
  uiInit();
  touchInit();
  audioInit();
  eventLogInit();
  eventLogRecord(millis(), "BOOT", NAN, NAN, false, "rele_low_seguro");

  uiDrawStateScreen(estadoActual, tempActual, humActual, false, 0, false, "", false);
  ultimaLecturaMs = millis();
}

void loop() {
  unsigned long ahoraMs = millis();

  if (ahoraMs - ultimaLecturaMs >= DHT_INTERVAL_MS) {
    ultimaLecturaMs = ahoraMs;
    leerSensorDht();
    if (estadoActual == ESTADO_ALARMA_BLOQUEADA) {
      uiUpdateAlarmDynamic(tempActual, buildPinMask(), pinRechazado);
    }
  }

  if (estadoActual == ESTADO_NORMAL) {
    evaluarAnomalia(ahoraMs);
  } else {
    procesarTecladoTactil(ahoraMs);
    procesarPinSerialFallback(ahoraMs);
    audioUpdate(ahoraMs);
  }
}
