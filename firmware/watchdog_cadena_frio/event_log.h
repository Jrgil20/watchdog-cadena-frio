#pragma once

#include <stddef.h>
#include <stdint.h>

// Formats a single CSV audit row into `out` (always NUL-terminated if outSize > 0).
// Pure function (no Arduino/hardware dependency) so it can be unit-tested on host.
// Format: uptime_ms,evento,temp_c,hum_pct,rele_high,detalle
size_t eventLogFormatCsv(char* out, size_t outSize, unsigned long uptimeMs,
                         const char* eventName, float tempC, float humPct,
                         bool relayHigh, const char* detail);

#ifdef ARDUINO
bool eventLogInit();
bool eventLogIsReady();
bool eventLogRecord(unsigned long uptimeMs, const char* eventName, float tempC,
                    float humPct, bool relayHigh, const char* detail = "");
void eventLogDumpToSerial();
#endif
