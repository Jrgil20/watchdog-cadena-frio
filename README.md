# Watchdog Independiente de Cadena de Frío (ESP32-S3 3.5" Táctil)

Monitor autónomo fuera de banda (*out-of-band*) basado en **ESP32-S3** que vigila la temperatura de una cámara fría y ejecuta un corte físico de emergencia (*fail-safe*) mediante un relé 5V ante sobrecalentamiento sostenido, requiriendo desbloqueo físico mediante PIN en pantalla táctil.

## Restricciones Arquitectónicas Críticas

- **RNF-01 (Aislamiento estricto de red):** Prohibido habilitar Wi-Fi, Bluetooth, servidores web, APIs REST, WebSockets o clientes MQTT. El dispositivo no debe exponer ninguna superficie de control remoto.
- **Arquitectura no bloqueante:** Prohibido usar `delay()` dentro de `loop()` para lecturas de sensor, temporizador de anomalía, alarma sonora o teclado táctil. Todo el control temporal debe basarse en `millis()`.
- **Arranque seguro (*fail-safe*):** Ejecutar `digitalWrite(PIN_RELE, LOW); pinMode(PIN_RELE, OUTPUT);` como primera instrucción de hardware en `setup()`.

## Hardware y Pinout Confirmado

**Placa:** Hosyond ESP32-S3 3.5" CYD Capacitive Touch (diseño **LCDWiki `ES3C35P`**), `ESP32S3 Dev Module`, Flash 16 MB (`Huge APP 3MB No OTA`), `OPI PSRAM`, `USB CDC On Boot: Enabled`.

### Pinout Interno (`ES3C35P`)

| Subsistema | Controlador / Bus | Pines ESP32-S3 |
|---|---|---|
| **LCD (320×480)** | `ST77922` por QSPI (sin pin DC) | `CS=10`, `SCK=12`, `D0=11`, `D1=13`, `D2=14`, `D3=9`, `BL=41` (PWM), `RST=EN` |
| **Táctil Capacitivo** | I2C (`0x55`) | `SDA=IO38`, `SCL=IO39`, `INT=47`, `RST=48` |
| **Audio / Speaker** | Códec `ES8311` (`0x18`) + Amp `FM8002E` | Control I2C: `SDA=IO38`, `SCL=IO39`; I2S: `MCLK=17`, `BCLK=18`, `LRCK=21`, `DOUT=15`, `DIN=16`, `PA_EN=1` (`LOW` habilita) |

### Pinout Externo (Puerto JST `IO`, lógica 3.3 V)

> **Advertencia de hardware:** No usar el puerto JST `I2C` (`IO38`/`IO39`) para periféricos externos, ya que comparte el bus I2C interno con la pantalla táctil y el códec de audio `ES8311`.

| Señal | Pin ESP32-S3 | Conexión Externa | Lógica |
|---|---|---|---|
| `PIN_RELE` | `IO45` | `1 kΩ` → Base `PN2222` → Relé 5V (`COM-NC`) + diodo flyback `1N4007` | `LOW` = estado seguro (carga encendida vía NC); `HIGH` = corte de emergencia |
| `PIN_DHT` | `IO46` | Sensor `DHT11` alimentado a `3.3V` | Lectura cada `2000 ms` |
| `SPEAKER` | Puerto JST 2-pin | Altavoz integrado en la placa | Alarma sonora intermitente no bloqueante vía I2S (`ES8311`) |

## Requisitos Funcionales de la FSM

- **Estados principales:** `ESTADO_NORMAL` y `ESTADO_ALARMA_BLOQUEADA`.
- **Lectura DHT11 (RF-01):** Cada `2000 ms`, validando `isnan(t) || isnan(h)`. No disparar falsos positivos si falla la lectura; registrar en Serial (`115200` baudios) y mostrar aviso de error si falla 3 veces consecutivas.
- **Detección anti-falsos positivos (RF-02):** `UMBRAL_TEMP_C = 28.0`, `TIEMPO_ANOMALIA_MS = 5000`. Requiere `>= 28.0 °C` continuos durante 5 s para transicionar a `ESTADO_ALARMA_BLOQUEADA`; si desciende antes de los 5 s, reiniciar el contador.
- **Corte físico y alarma (RF-03):** En `ESTADO_ALARMA_BLOQUEADA`, fijar `PIN_RELE` en `HIGH`, emitir alarma intermitente no bloqueante por `SPEAKER` y mostrar la Vista de Alerta y Bloqueo.
- **Desbloqueo por PIN (RF-04):** Mantener el bloqueo aunque la temperatura descienda. Teclado táctil `ST7123` (`0x55`) con detección de soltado y debounce (`120 ms`): `0–9` (máximo 4 dígitos enmascarados con `*`), `BORRAR` y `OK` contra `PIN_CORRECTO = "1234"`. Tras desbloquear, aplica un **período de gracia de `30 s`** antes de re-evaluar sobretemperatura mientras el sensor enfría.
- **Interfaz 320×480 sin parpadeo:** Driver QSPI nativo (`1L` comandos / `4L` píxeles DMA para `ST77922`) con framebuffer `Arduino_Canvas`; redibuja y vuelca el frame solo ante cambios de estado o valores dinámicos.

## Documentación de Conexiones

- [Guía de armado en protoboard (HTML + SVG)](docs/diagrama_protoboard.html)
- [Esquema de simulación Wokwi](docs/wokwi_diagram.json)

## Flasheo rápido offline en laboratorio

El binario queda precompilado en `firmware/build/` y toda la toolchain (`arduino-cli`, core `esp32:esp32`, librerías y `pyserial`) está cacheada en local sin depender de internet.

1. Conectar la ESP32-S3 por **USB-C**.
2. Ejecutar:

```bash
./firmware/flash.sh
```

- Flashea directamente el binario precompilado en `firmware/build/` sin esperar compilación y abre el monitor serie a `115200` baudios (fallback de PIN: `1234` + Enter).
- Si editás código en el lab, recompilá offline con:

```bash
./firmware/flash.sh --rebuild
```

### Checklist de seguridad eléctrica (Arduino Mega como fuente de 5 V)

- **Arduino Mega `5V` → SOLO** al riel `5V` del relé (`VCC` de bobina) y `COM` de la carga LED.
- **Arduino Mega `GND` ↔ ESP32-S3 `GND`** obligatoriamente unidos (tierra común).
- **DHT11 KY-015 → SOLO a `3.3V`** de la ESP32-S3 (pin central `+` al rojo `3.3V`, `S` al negro `IO46`, `-` al verde `GND`).
- **NUNCA** conectar `5V` a `IO45`, `IO46`, `3.3V` ni a los pines I2C internos (`IO38`/`IO39`).
