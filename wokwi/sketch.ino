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

// --- Pines (coinciden con el pinout resuelto de la ES3C35P) ---
#define PIN_DHT    46   // DHT22 en Wokwi (en la placa real: DHT11)
#define PIN_RELE   45   // LOW = seguro (NC cerrado); HIGH = corte de emergencia
#define PIN_BUZZER 1    // Buzzer pasivo en Wokwi (en la placa real: SPEAKER I2S)
#define DHTTYPE    DHT22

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

String pinIngresado = "";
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

static void releSeguro() { digitalWrite(PIN_RELE, LOW); }
static void releCorte()  { digitalWrite(PIN_RELE, HIGH); }
static void detenerAlarma() { buzzerTone(0); beepActivo = false; }

void entrarAlarma(unsigned long ahora) {
  estado = ESTADO_ALARMA_BLOQUEADA;
  releCorte();
  beepActivo = true;
  ultimoToggleBeep = ahora;
  buzzerTone(2000);
  pinIngresado = "";

  Serial.println();
  Serial.println("[FSM] >>> ESTADO_ALARMA_BLOQUEADA");
  Serial.println("[FSM] Rele HIGH: contacto NC abierto, carga cortada");
  Serial.println("[FSM] Escribi 1234 + Enter para desbloquear (simula el PIN tactil)");
}

void validarPin() {
  if (pinIngresado.length() == 0) return;

  Serial.print("[PIN] Ingresado: ");
  for (size_t i = 0; i < pinIngresado.length(); i++) Serial.print('*');
  Serial.println();

  if (pinIngresado == PIN_CORRECTO) {
    detenerAlarma();
    releSeguro();
    estado = ESTADO_NORMAL;
    enSobretemp = false;
    fallosSensor = 0;
    pinIngresado = "";
    Serial.println("[PIN] Correcto: alarma detenida, rele LOW (NC cerrado), sistema NORMAL");
  } else {
    Serial.println("[PIN] INCORRECTO: la alarma y el corte siguen activos");
    pinIngresado = "";
  }
}

void leerPinSerial() {
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\r' || c == ' ') continue;
    if (c == '\n') { validarPin(); continue; }
    if (c >= '0' && c <= '9') {
      if (pinIngresado.length() < 4) pinIngresado += c;
    } else if (c == 'b' || c == 'B') {
      pinIngresado = "";
    }
  }
}

void actualizarBeep(unsigned long ahora) {
  if (ahora - ultimoToggleBeep < 500) return;
  ultimoToggleBeep = ahora;
  beepActivo = !beepActivo;
  buzzerTone(beepActivo ? 2000 : 0);
}

void leerSensor() {
  float t = dht.readTemperature();
  float h = dht.readHumidity();

  if (isnan(t) || isnan(h)) {
    fallosSensor++;
    if (fallosSensor >= 3 && !errorSensorMostrado) {
      errorSensorMostrado = true;
      Serial.println("[SENSOR] ERROR: 3 lecturas invalidas consecutivas");
    }
    return;
  }

  if (errorSensorMostrado) {
    errorSensorMostrado = false;
    Serial.println("[SENSOR] Lectura recuperada");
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
    } else if (ahora - inicioSobretemp >= TIEMPO_ANOMALIA_MS) {
      entrarAlarma(ahora);
    }
  } else if (enSobretemp) {
    enSobretemp = false;
    Serial.printf("[FSM] Anomalia descartada: %.1f C < %.1f C antes de 5 s\n",
                  tempC, UMBRAL_TEMP_C);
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
  Serial.println("Desbloqueo: PIN 1234 + Enter por el monitor serie");
  Serial.println();

  dht.begin();
  buzzerInit();
  ultimaLectura = millis();
}

void loop() {
  unsigned long ahora = millis();

  if (estado == ESTADO_ALARMA_BLOQUEADA) {
    leerPinSerial();
    actualizarBeep(ahora);
  }

  if (ahora - ultimaLectura >= 2000) {
    ultimaLectura = ahora;
    leerSensor();
  }

  if (estado == ESTADO_NORMAL) {
    evaluarAnomalia(ahora);
  }
}
