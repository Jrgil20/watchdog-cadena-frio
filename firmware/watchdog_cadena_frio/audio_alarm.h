#pragma once

#include <Arduino.h>

// Initializes I2S clocks, ES8311 codec over shared I2C (0x18), and FM8002E PA pin.
// Assumes Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN, I2C_FREQ_HZ) was already called.
bool audioInit();

// Enables/disables the non-blocking intermittent alarm tone.
void audioSetAlarm(bool active, unsigned long nowMs);

// Must be called every loop() iteration; non-blocking (uses millis() + 0-wait I2S write).
void audioUpdate(unsigned long nowMs);
