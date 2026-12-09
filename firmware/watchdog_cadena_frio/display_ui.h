#pragma once

#include "config.h"
#include <Arduino.h>

enum KeypadAction : uint8_t {
  KEY_NONE = 0,
  KEY_DIGIT,
  KEY_CLEAR,
  KEY_OK
};

struct KeypadEvent {
  KeypadAction action;
  char digit;
};

// Initializes QSPI ST77922 320x480 display and turns on backlight (GPIO 41).
bool uiInit();

// Full screen redraw on state transition only (no flicker inside same state).
void uiDrawStateScreen(EstadoSistema estado, float tempC, float humPct,
                       bool enSobretemp, unsigned long elapsedSobretempMs,
                       bool sensorError, const String &pinMask, bool pinRejected,
                       unsigned long graceRemainingMs = 0);

// Partial updates of dynamic zones inside ESTADO_NORMAL.
void uiUpdateNormalDynamic(float tempC, float humPct, bool enSobretemp,
                           unsigned long elapsedSobretempMs, bool sensorError,
                           unsigned long graceRemainingMs = 0);

// Partial updates of dynamic zones inside ESTADO_ALARMA_BLOQUEADA.
void uiUpdateAlarmDynamic(float tempC, const String &pinMask, bool pinRejected);

// Maps screen touch coordinates (x, y) to keypad action in ESTADO_ALARMA_BLOQUEADA.
KeypadEvent uiMapTouchToKey(int16_t x, int16_t y);
