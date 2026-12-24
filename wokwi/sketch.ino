/*
 * Watchdog Independiente de Cadena de Frío — firmware de SIMULACIÓN para Wokwi
 * ---------------------------------------------------------------------------
 * Este sketch reproduce la lógica de seguridad (FSM, umbral 28 °C, 5 s,
 * corte de relé y bloqueo) sobre el hardware simplificado que Wokwi sí simula:
 * DHT22 + módulo de relé + buzzer pasivo + LED de carga.
 *
 * NO es el firmware de producción: la placa real (LCD táctil 320x480, audio
 * I2S ES8311, táctil capacitivo) la mantiene agy en el checkout principal.
 * Aquí el PIN se ingresa por el monitor serie para suplir el teclado táctil.
 */

#include <Arduino.h>
#include <DHT.h>
#include <SD.h>
#include <SPI.h>

// --- Pines (coinciden con el pinout resuelto de la ES3C35P) ---
#define PIN_DHT    46   // DHT22 en Wokwi (en la placa real: DHT11)
#define PIN_RELE   45   // LOW = seguro (NC cerrado); HIGH = corte de emergencia
#define PIN_BUZZER 1    // Buzzer pasivo en Wokwi (en la placa real: SPEAKER I2S)
#define DHTTYPE    DHT22

// --- Persistencia opcional en microSD por SPI (Wokwi: wokwi-microsd-card) ---
// En la ES3C35P real los pines de LCD QSPI ocupan IO10-IO13 y la microSD usa
// SD_MMC dedicado (CLK=5, CMD=4, D0=6, D1=7, D2=2, D3=3).
#define ENABLE_SD_LOG 1
#define PIN_SD_CS     10
#define PIN_SD_MOSI   11
#define PIN_SD_SCK    12
#define PIN_SD_MISO   13
const char* SD_LOG_PATH = "/eventos.csv";
const char* SD_CSV_HEADER = "uptime_ms,evento,temp_c,hum_pct,rele_high,detalle\n";

// --- Parámetros de seguridad (ajustables para la demo) ---
const float UMBRAL_TEMP_C = 28.0f;
const unsigned long TIEMPO_ANOMALIA_MS = 5000UL;  // 5 s continuos sobre umbral
const char* PIN_CORRECTO = "1234";

// --- Máquina de estados ---
enum EstadoSistema { ESTADO_NORMAL, ESTADO_ALARMA_BLOQUEADA };
EstadoSistema estado = ESTADO_NORMAL;

DHT dht(PIN_DHT, DHTTYPE);

float tempC = NAN;
float humPct = NAN;
unsigned long ultimaLectura = 0;
unsigned long inicioSobretemp = 0;
bool enSobretemp = false;
int fallosSensor = 0;
bool errorSensorMostrado = false;
bool sdReady = false;

String entradaSerial = "";
bool beepActivo = false;
unsigned long ultimoToggleBeep = 0;

// --- Buzzer pasivo por LEDC (compatible con core ESP32 2.x y 3.x) ---
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  static void buzzerInit() { ledcAttach(PIN_BUZZER, 2000, 10); }
  static void buzzerTone(uint32_t hz) { ledcWriteTone(PIN_BUZZER, hz); }
#else
  #define BUZZER_CH 0
  static void buzzerInit() { ledcSetup(BUZZER_CH, 2000, 10); ledcAttachPin(PIN_BUZZER, BUZZER_CH); }
  static void buzzerTone(uint32_t hz) { ledcWriteTone(BUZZER_CH, hz); }
#endif

// --- Registro CSV opcional en microSD ---
static void sdInit() {
#if ENABLE_SD_LOG
  SPI.begin(PIN_SD_SCK, PIN_SD_MISO, PIN_SD_MOSI, PIN_SD_CS);
  if (!SD.begin(PIN_SD_CS, SPI)) {
    Serial.println("[SD] No se detecto tarjeta microSD; el watchdog opera sin log SD");
    sdReady = false;
    return;
  }
  sdReady = true;
  if (!SD.exists(SD_LOG_PATH)) {
    File f = SD.open(SD_LOG_PATH, FILE_WRITE);
    if (f) {
      f.print(SD_CSV_HEADER);
      f.close();
    } else {
      Serial.println("[SD] Aviso: no se pudo crear /eventos.csv");
      sdReady = false;
      return;
    }
  }
  Serial.printf("[SD] Registro persistente activo en %s (escribe 'log' + Enter para leer)\n",
                SD_LOG_PATH);
#endif
}

static void sdLog(unsigned long ahora, const char* evento, bool releHigh, const char* detalle) {
#if ENABLE_SD_LOG
  if (!sdReady) return;

  char tempBuf[16];
  char humBuf[16];
  if (isnan(tempC)) snprintf(tempBuf, sizeof(tempBuf), "NA");
  else snprintf(tempBuf, sizeof(tempBuf), "%.1f", tempC);
  if (isnan(humPct)) snprintf(humBuf, sizeof(humBuf), "NA");
  else snprintf(humBuf, sizeof(humBuf), "%.0f", humPct);

  File f = SD.open(SD_LOG_PATH, FILE_APPEND);
  if (!f) {
    Serial.println("[SD] Aviso: error abriendo /eventos.csv");
    return;
  }
  f.printf("%lu,%s,%s,%s,%d,%s\n",
           ahora, evento, tempBuf, humBuf, releHigh ? 1 : 0, detalle ? detalle : "");
  f.flush();
  f.close();
#else
  (void)ahora; (void)evento; (void)releHigh; (void)detalle;
#endif
}

static void sdDump() {
#if ENABLE_SD_LOG
  if (!sdReady) {
    Serial.println("[SD] Registro microSD no disponible");
    return;
  }
  File f = SD.open(SD_LOG_PATH, FILE_READ);
  if (!f) {
    Serial.println("[SD] No se pudo abrir /eventos.csv");
    return;
  }
  Serial.println("--- INICIO /eventos.csv ---");
  while (f.available()) {
    Serial.write(f.read());
  }
  Serial.println("--- FIN /eventos.csv ---");
  f.close();
#else
  Serial.println("[SD] Registro microSD desactivado (ENABLE_SD_LOG=0)");
#endif
}

static void releSeguro() { digitalWrite(PIN_RELE, LOW); }
static void releCorte()  { digitalWrite(PIN_RELE, HIGH); }
static void detenerAlarma() { buzzerTone(0); beepActivo = false; }

void entrarAlarma(unsigned long ahora) {
  estado = ESTADO_ALARMA_BLOQUEADA;
  releCorte();
  beepActivo = true;
  ultimoToggleBeep = ahora;
  buzzerTone(2000);
  entradaSerial = "";

  Serial.println();
  Serial.println("[FSM] >>> ESTADO_ALARMA_BLOQUEADA");
  Serial.println("[FSM] Rele HIGH: contacto NC abierto, carga cortada");
  Serial.println("[FSM] Escribi 1234 + Enter para desbloquear (simula el PIN tactil)");
  sdLog(ahora, "ALARMA_BLOQUEADA", true, "corte_rele");
}

void validarPin(unsigned long ahora, const String& pin) {
  if (pin.length() == 0) return;

  Serial.print("[PIN] Ingresado: ");
  for (size_t i = 0; i < pin.length(); i++) Serial.print('*');
  Serial.println();

  if (pin == PIN_CORRECTO) {
    detenerAlarma();
    releSeguro();
    estado = ESTADO_NORMAL;
    enSobretemp = false;
    fallosSensor = 0;
    Serial.println("[PIN] Correcto: alarma detenida, rele LOW (NC cerrado), sistema NORMAL");
    sdLog(ahora, "PIN_OK", false, "desbloqueo_normal");
  } else {
    Serial.println("[PIN] INCORRECTO: la alarma y el corte siguen activos");
    sdLog(ahora, "PIN_FAIL", true, "bloqueo_activo");
  }
}

void procesarSerial(unsigned long ahora) {
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      String cmd = entradaSerial;
      entradaSerial = "";
      cmd.trim();
      if (cmd.length() == 0) continue;

      if (cmd.equalsIgnoreCase("log") || cmd.equalsIgnoreCase("dump")) {
        sdDump();
      } else if (estado == ESTADO_ALARMA_BLOQUEADA) {
        if (cmd.equalsIgnoreCase("b")) {
          Serial.println("[PIN] Borrado");
        } else {
          validarPin(ahora, cmd);
        }
      }
      continue;
    }
    if (entradaSerial.length() < 16) {
      entradaSerial += c;
    }
  }
}

void actualizarBeep(unsigned long ahora) {
  if (ahora - ultimoToggleBeep < 500) return;
  ultimoToggleBeep = ahora;
  beepActivo = !beepActivo;
  buzzerTone(beepActivo ? 2000 : 0);
}

void leerSensor(unsigned long ahora) {
  float t = dht.readTemperature();
  float h = dht.readHumidity();

  if (isnan(t) || isnan(h)) {
    fallosSensor++;
    if (fallosSensor >= 3 && !errorSensorMostrado) {
      errorSensorMostrado = true;
      Serial.println("[SENSOR] ERROR: 3 lecturas invalidas consecutivas");
      sdLog(ahora, "SENSOR_ERROR", estado == ESTADO_ALARMA_BLOQUEADA, "3_fallos_consecutivos");
    }
    return;
  }

  if (errorSensorMostrado) {
    errorSensorMostrado = false;
    Serial.println("[SENSOR] Lectura recuperada");
    sdLog(ahora, "SENSOR_OK", estado == ESTADO_ALARMA_BLOQUEADA, "recuperado");
  }
  fallosSensor = 0;
  tempC = t;
  humPct = h;

  if (!enSobretemp) {
    Serial.printf("[SENSOR] T=%.1f C  H=%.0f %%  (umbral %.1f C)\n", tempC, humPct, UMBRAL_TEMP_C);
  }
}

void evaluarAnomalia(unsigned long ahora) {
  if (isnan(tempC)) return;

  if (tempC >= UMBRAL_TEMP_C) {
    if (!enSobretemp) {
      enSobretemp = true;
      inicioSobretemp = ahora;
      Serial.printf("[FSM] PRE-ALERTA: %.1f C >= %.1f C; contando %lu ms\n",
                    tempC, UMBRAL_TEMP_C, TIEMPO_ANOMALIA_MS);
      sdLog(ahora, "PRE_ALERTA", false, "inicio_conteo");
    } else if (ahora - inicioSobretemp >= TIEMPO_ANOMALIA_MS) {
      entrarAlarma(ahora);
    }
  } else if (enSobretemp) {
    enSobretemp = false;
    Serial.printf("[FSM] Anomalia descartada: %.1f C < %.1f C antes de 5 s\n",
                  tempC, UMBRAL_TEMP_C);
    sdLog(ahora, "PRE_ALERTA_CANCEL", false, "rebote_termico");
  }
}

void setup() {
  // Seguridad primero: relé desenergizado y NC cerrado (carga encendida)
  digitalWrite(PIN_RELE, LOW);
  pinMode(PIN_RELE, OUTPUT);

  Serial.begin(115200);
  Serial.println();
  Serial.println("=== Watchdog de Cadena de Frio (SIMULACION WOKWI) ===");
  Serial.println("FSM: NORMAL -> (>=28.0 C por 5 s) -> ALARMA_BLOQUEADA");
  Serial.println("Comandos Serial: '1234' + Enter (desbloqueo) | 'log' + Enter (ver CSV en microSD)");
  Serial.println();

  dht.begin();
  buzzerInit();
  sdInit();
  sdLog(millis(), "BOOT", false, "rele_low_seguro");
  ultimaLectura = millis();
}

void loop() {
  unsigned long ahora = millis();

  procesarSerial(ahora);

  if (estado == ESTADO_ALARMA_BLOQUEADA) {
    actualizarBeep(ahora);
  }

  if (ahora - ultimaLectura >= 2000) {
    ultimaLectura = ahora;
    leerSensor(ahora);
  }

  if (estado == ESTADO_NORMAL) {
    evaluarAnomalia(ahora);
  }
}
