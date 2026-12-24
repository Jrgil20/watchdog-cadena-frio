# Watchdog Independiente de Cadena de Frío

**Sistema embebido fuera de banda con corte físico *fail-safe* para cámaras frigoríficas**

| | |
|---|---|
| **Curso** | Arquitectura del Computador Aplicada |
| **Autor** | [@Jrgil20](https://github.com/Jrgil20) |
| **Placa** | Hosyond ESP32-S3 3.5" CYD Capacitive Touch (LCDWiki **ES3C35P**) |
| **Repositorio** | <https://github.com/Jrgil20/watchdog-cadena-frio> |
| **Estado** | Hardware validado · binario precompilado · demo lista |

---

## Resumen

Los ataques registrados en Europa durante octubre y noviembre de 2026 contra
infraestructuras de refrigeración industrial explotaron controladores IoT expuestos a
Internet para forzar ciclos de descongelado prolongados mientras silenciaban las alarmas
del propio equipo. El fallo de fondo fue depender del mismo controlador conectado a la red
para operar **y** vigilar el sistema.

Este proyecto implementa un monitor independiente *fuera de banda* (out-of-band) sobre un
**ESP32-S3** con pantalla táctil capacitiva de 3.5". El dispositivo vigila la temperatura
real de la cámara de forma autónoma, no acepta comandos entrantes por red y ejecuta un
corte físico de emergencia mediante un relé cuando detecta sobrecalentamiento sostenido.
El restablecimiento exige la presencia física de un operador, que debe ingresar un PIN en
la pantalla táctil.

---

## 1. Contexto y problema

Un ataque de descongelado forzado eleva la temperatura interna de la cámara hasta valores
críticos (~50 °C) mientras el atacante silencia las alarmas digitales del controlador
comprometido. Si la vigilancia y el corte dependen del mismo equipo en red, el ataque
anula ambos a la vez.

La solución propone una **vigilancia fuera de banda**: un controlador independiente, sin
superficie de red, que mide la temperatura con su propio sensor, decide con su propia
máquina de estados y corta la carga con un relé físico (contacto NC). La única vía de
restablecimiento es física: el PIN en la pantalla táctil.

---

## 2. Objetivos

**Objetivo general.** Diseñar e implementar un watchdog embebido autónomo que detecte
sobrecalentamiento sostenido en una cámara frigorífica y ejecute un corte físico de
emergencia *fail-safe*, con desbloqueo exclusivamente físico.

**Objetivos específicos.**

1. Integrar la placa ESP32-S3 3.5" (LCD QSPI, táctil capacitivo y audio I2S) con un
   sensor DHT11 y una etapa de potencia con relé 5 V.
2. Implementar una máquina de estados finitos no bloqueante basada en `millis()`.
3. Filtrar falsos positivos mediante una ventana continua de 5 s sobre el umbral.
4. Garantizar arranque seguro: relé desenergizado (contacto NC cerrado) al energizar.
5. Validar la lógica en simulación (Wokwi) y en hardware real, con un protocolo de pruebas
   reproducible.

---

## 3. Alcance y restricciones

### 3.1 Alcance

- Lectura de temperatura y humedad cada 2 s y visualización en pantalla.
- Detección de sobretemperatura sostenida (≥ 28.0 °C durante 5 s continuos).
- Corte físico de una carga simulada (LED) mediante relé en configuración NC.
- Alarma sonora intermitente por el speaker integrado.
- Bloqueo persistente y desbloqueo por PIN (`1234`) en pantalla táctil.
- Registro de eventos por puerto serie a 115200 baudios.

### 3.2 Restricciones arquitectónicas

- **RNF-01 — Aislamiento estricto de red:** prohibido Wi-Fi, Bluetooth, servidores web,
  APIs REST, WebSockets o clientes MQTT. El dispositivo no expone ninguna superficie de
  control remoto.
- **Arquitectura no bloqueante:** prohibido `delay()` dentro de `loop()` para el
  temporizador de 5 s, las lecturas del sensor, la alarma sonora o el teclado táctil.
- **Arranque seguro:** `digitalWrite(PIN_RELE, LOW); pinMode(PIN_RELE, OUTPUT);` como
  primeras instrucciones de hardware en `setup()`.

---

## 4. Arquitectura del sistema

### 4.1 Diagrama en bloques

```mermaid
flowchart LR
    USB["USB-C 5 V"] --> MCU
    DHT["DHT11 KY-015<br/>IO46"] -->|"1-Wire"| MCU
    subgraph Board["ESP32-S3 ES3C35P"]
        MCU["ESP32-S3<br/>N16R8"]
        LCD["LCD 320×480<br/>ST77922 QSPI"]
        TOUCH["Táctil ST7123<br/>I²C 0x55"]
        CODEC["Códec ES8311<br/>+ FM8002E"]
        MCU --- LCD
        MCU --- TOUCH
        MCU --- CODEC
    end
    MCU -->|"IO45 · HIGH = corte"| Q["PN2222 + 1 kΩ"]
    Q --> RELAY["Relé 5 V<br/>COM–NC"]
    RELAY --> LOAD["Carga 5 V<br/>LED / refrigeración"]
    PSU["Mega 5 V<br/>(solo bobina y COM)"] --> RELAY
    CODEC --> SPK["Speaker"]
```

La ESP32-S3 se alimenta por USB-C. El Arduino Mega se usa **únicamente como fuente de
5 V** para la bobina del relé y el contacto COM de la carga; su GND debe unirse al GND de
la ESP32-S3 (tierra común).

### 4.2 Hardware y lista de materiales

| Componente | Cant. | Origen | Función |
|---|---|---|---|
| ESP32-S3 3.5" LCD táctil 320×480 + speaker (ES3C35P) | 1 | Propio | Controlador principal, HMI y alarma sonora |
| Sensor DHT11 KY-015 | 1 | Laboratorio | Medición de temperatura y humedad |
| Relé 5 V + transistor PN2222 + diodo 1N4007 | 1 | Laboratorio | Corte físico *fail-safe* (COM–NC) |
| Resistencias 1 kΩ y 330 Ω | 2 | Laboratorio | Base del transistor y límite del LED |
| LED rojo (carga) y LED verde (indicador) | 2 | Laboratorio | Simulación visual de la carga |
| Arduino Mega (fuente 5 V) o módulo MB102 + adaptador | 1 | Laboratorio | Alimentación de la bobina del relé |
| Cable JST 4 pines a Dupont + jumpers | — | Propio / Lab | Conexión de periféricos |

### 4.3 Pinout

**Pinout interno de la placa (ES3C35P).**

| Subsistema | Controlador / bus | Pines ESP32-S3 |
|---|---|---|
| LCD 320×480 | `ST77922` por QSPI (sin pin DC) | `CS=10`, `SCK=12`, `D0=11`, `D1=13`, `D2=14`, `D3=9`, `BL=41` (PWM), `RST=EN` |
| Táctil capacitivo | I²C (`0x55`) | `SDA=IO38`, `SCL=IO39`, `INT=47`, `RST=48` |
| Audio / speaker | Códec `ES8311` (`0x18`) + amplificador `FM8002E` | I²C: `SDA=IO38`, `SCL=IO39`; I²S: `MCLK=17`, `BCLK=18`, `LRCK=21`, `DOUT=15`, `DIN=16`, `PA_EN=1` (LOW habilita) |

**Pinout externo (puerto JST IO, lógica 3.3 V).**

| Señal | Pin | Conexión | Lógica |
|---|---|---|---|
| `PIN_RELE` | `IO45` | `1 kΩ` → base `PN2222` → relé 5 V (`COM–NC`) + diodo `1N4007` | `LOW` = seguro (carga encendida por NC); `HIGH` = corte de emergencia |
| `PIN_DHT` | `IO46` | DHT11 KY-015 alimentado a `3.3 V` | Lectura cada 2000 ms |
| `SPEAKER` | JST 2 pines | Altavoz integrado | Alarma intermitente no bloqueante por I²S |

> **Advertencia de hardware.** No usar el puerto JST I²C (`IO38`/`IO39`) para periféricos
> externos: es el bus I²C interno compartido por el táctil `ST7123` y el códec `ES8311`.
> El diseño final mueve el cable JST al puerto IO (`IO45`/`IO46`). La especificación
> original (`docs/especificacion-tecnica.md`) todavía indica `IO38`/`IO39`; el pinout
> resuelto de este README es el vigente.

### 4.4 Máquina de estados finitos

```mermaid
stateDiagram-v2
    [*] --> NORMAL
    NORMAL --> PRE_ALERTA: T >= 28.0 °C
    PRE_ALERTA --> NORMAL: T < 28.0 °C antes de 5 s
    PRE_ALERTA --> ALARMA: 5 s continuos
    ALARMA --> ALARMA: T < 28.0 °C (bloqueo persiste)
    ALARMA --> NORMAL: PIN 1234 + OK (gracia 30 s)
```

- `UMBRAL_TEMP_C = 28.0`, `TIEMPO_ANOMALIA_MS = 5000`, `TIEMPO_GRACIA_POST_PIN_MS = 30000`.
- Si el sensor falla (`isnan`) no se altera el estado ni se disparan falsos positivos;
  tras 3 lecturas inválidas consecutivas se muestra un aviso de error de sensor.
- En `ESTADO_ALARMA_BLOQUEADA` la temperatura puede descender: el bloqueo **persiste**
  hasta el PIN correcto.
- Tras el PIN correcto se aplica una **gracia de 30 s** mientras el sensor enfría; al
  finalizar, la vigilancia se reanuda y un nuevo sobrecalentamiento requiere otros 5 s.

### 4.5 Interfaz de usuario (320×480)

- **Vista Normal:** fondo oscuro de alto contraste, temperatura grande (verde si < 28 °C,
  amarillo/naranja durante el conteo), humedad, umbral visible y estado del relé
  (`ACTIVO - NC`).
- **Vista Alerta/Bloqueo:** banner rojo (`ALERTA: POSIBLE SABOTAJE`), temperatura crítica
  en rojo, aviso de corte activo y teclado táctil grande (`0–9`, `BORRAR`, `OK`) con PIN
  enmascarado.
- El framebuffer (`Arduino_Canvas`) se redibuja solo al cambiar de estado o de valores
  dinámicos, con volcado QSPI `1L` (comandos) / `4L` (píxeles por DMA) para evitar
  parpadeo.

---

## 5. Firmware

### 5.1 Módulos

| Archivo | Responsabilidad |
|---|---|
| `firmware/watchdog_cadena_frio/watchdog_cadena_frio.ino` | FSM, lectura DHT11, detección, PIN y trazas serie |
| `firmware/watchdog_cadena_frio/config.h` | Pines, umbrales, tiempos y constantes de seguridad |
| `firmware/watchdog_cadena_frio/display_ui.cpp/.h` | Driver QSPI `ST77922`, framebuffer y vistas |
| `firmware/watchdog_cadena_frio/touch_driver.cpp/.h` | Táctil `ST7123` (`0x55`), debounce 120 ms y detección de soltado |
| `firmware/watchdog_cadena_frio/audio_alarm.cpp/.h` | Tono de alarma I²S por `ES8311` |
| `firmware/watchdog_cadena_frio/event_log.cpp/.h` | Registro persistente opcional en microSD (`SD_MMC`, `ENABLE_SD_LOG=0` por defecto) |
| `firmware/flash.sh` | Flasheo offline del binario precompilado y monitor serie |

### 5.2 Configuración de compilación (Arduino IDE / `arduino-cli`)

| Parámetro | Valor |
|---|---|
| Placa | `ESP32S3 Dev Module` |
| Core | `esp32` de Espressif (3.x o 2.0.17) |
| USB CDC On Boot | Enabled |
| Flash / particiones | 16 MB / `Huge APP (3MB No OTA)` |
| PSRAM | `OPI PSRAM` (o QSPI según revisión) |
| Librerías | `Arduino_GFX`, `DHT sensor library`, `Adafruit Unified Sensor` |

### 5.3 Compilación y flasheo

El binario final está precompilado en `firmware/build/` para flashear en segundos sin
depender de Internet:

```bash
./firmware/flash.sh            # flashea firmware/build/ y abre el monitor serie
./firmware/flash.sh --rebuild  # recompila offline y luego flashea
```

El script detecta automáticamente el puerto Espressif (`VID 303a`) e ignora el Arduino
Mega (`VID 2341`). Procedimiento completo en [`LAB_RUNBOOK.md`](LAB_RUNBOOK.md).

### 5.4 Trazas serie (115200 baudios)

```
=== Watchdog de Cadena de Frio ===
RNF-01: Modo autonomo sin red | PIN_RELE=IO45 (LOW=seguro) | PIN_DHT=IO46
[SENSOR] T=24.0 C  H=55 % (umbral 28.0 C)
[FSM] PRE-ALERTA: 32.0 C >= 28.0 C; contando 5000 ms
[FSM] >>> ESTADO_ALARMA_BLOQUEADA
[PIN] Correcto: alarma detenida, rele IO45=LOW, gracia 30 s
```

Fallback de desbloqueo por monitor serie: `1234` + Enter.

---

## 6. Simulación (Wokwi)

Proyecto guardado: <https://wokwi.com/projects/482960920509855745>

La simulación reproduce la FSM completa sobre hardware simplificado (DHT22, módulo de
relé, LED de carga, buzzer y tarjeta microSD por SPI) porque Wokwi no simula la LCD, el
táctil ni el códec I²S de la CYD. El relé simulado usa `transistor: "pnp"` para que
`HIGH` corte la carga, igual que la etapa `PN2222` real. La microSD virtual registra
eventos en `/eventos.csv` (consultables con `log` + Enter en el monitor serie). En la
ES3C35P real, `IO10–IO13` los ocupa la LCD QSPI, por lo que `event_log.cpp` usa
`SD_MMC` (`CLK=5`, `CMD=4`, `D0=6`, `D1=7`, `D2=2`, `D3=3`) y queda desactivado por
defecto (`ENABLE_SD_LOG=0`) mientras no se cuente con la placa física para validarlo.
Archivos y guion de demo en [`wokwi/README.md`](wokwi/README.md).

---

## 7. Validación

### 7.1 Protocolo de pruebas

| # | Prueba | Procedimiento | Resultado esperado |
|---|---|---|---|
| P1 | Arranque seguro | Encender el prototipo | `IO45=LOW`, LED de carga encendido, UI `ACTIVO - NC` |
| P2 | Rebote térmico | ≥ 28.0 °C por menos de 5 s y enfriar | Sin alarma; contador reiniciado |
| P3 | Disparo real | ≥ 28.0 °C durante 5 s continuos | `ESTADO_ALARMA_BLOQUEADA`, `IO45=HIGH`, LED apagado, alarma sonora y teclado |
| P4 | Persistencia | Enfriar el sensor en alarma | El bloqueo y el corte continúan |
| P5 | PIN incorrecto | `0000` + `OK` | Mensaje `PIN INCORRECTO`; alarma y relé sin cambios |
| P6 | Desbloqueo | `1234` + `OK` | Alarma detenida, `IO45=LOW`, LED encendido, gracia 30 s |
| P7 | Fallo de sensor | 3 lecturas inválidas consecutivas | Aviso de error; sin falso disparo |
| P8 | Aislamiento de red | Inspección del firmware y del binario | Sin Wi-Fi, Bluetooth, MQTT ni servidores |

### 7.2 Resultados

- **Hardware real (2026-12-09):** LCD QSPI `ST77922`, táctil `ST7123`, audio `ES8311` y
  DHT11 verificados en la placa ES3C35P; FSM y corte de relé validados en banco.
- **Simulación Wokwi:** ciclo completo verificado (pre-alerta → alarma a los 5 s → PIN
  `1234` desbloquea).
- **Entrega:** binario con gracia de 30 s precompilado en `firmware/build/` y flasheable
  con `./firmware/flash.sh`.

### 7.3 Limitaciones

- Wokwi no simula LCD, táctil ni I²S; la simulación cubre solo la lógica de seguridad.
- El DHT11 tiene precisión de ±2 °C y resolución de 1 °C; el umbral de 28.0 °C es una
  configuración de laboratorio.
- Un único sensor: no hay redundancia ni votación entre sensores.
- La carga es simulada (LED); no se valida sobre un compresor real.

---

## 8. Estructura del repositorio

```
watchdog-cadena-frio/
├── firmware/
│   ├── watchdog_cadena_frio/   # sketch modular (FSM, UI, táctil, audio, config)
│   ├── build/                  # binarios precompilados para flasheo offline
│   └── flash.sh
├── wokwi/                      # simulación (diagrama, sketch y librerías)
├── docs/                       # informe final, especificación, diagramas y presentación
├── LAB_RUNBOOK.md              # guía operativa de laboratorio
├── AGENTS.md                   # reglas de colaboración de herramientas
└── README.md
```

**Documentos del proyecto.**

- [`docs/informe.md`](docs/informe.md) / [`.pdf`](docs/informe.pdf) — informe final del proyecto
- [`docs/especificacion-tecnica.md`](docs/especificacion-tecnica.md) / [`.pdf`](docs/especificacion-tecnica.pdf) — especificación técnica original
- [`docs/diagrama_protoboard.html`](docs/diagrama_protoboard.html) — guía visual de conexiones
- [`LAB_RUNBOOK.md`](LAB_RUNBOOK.md) — runbook de laboratorio y solución de problemas
- [`wokwi/`](wokwi/) — simulación y guion de demo

---

## 9. Conclusiones y trabajo futuro

El prototipo demuestra que un watchdog fuera de banda puede detectar sobrecalentamiento
sostenido y ejecutar un corte físico independiente del controlador en red, con
restablecimiento exclusivamente presencial. La FSM no bloqueante y el arranque seguro
mantienen el comportamiento *fail-safe* incluso ante fallos del sensor.

Líneas de trabajo futuro:

1. Redundancia de sensores con votación por mayoría.
2. Validar en hardware físico (cuando vuelva a haber una placa ES3C35P) el registro persistente en microSD vía `SD_MMC` (`ENABLE_SD_LOG=1`).
3. Watchdog de hardware externo y respaldo de energía.
4. Encapsulado y validación sobre una carga de refrigeración real.

---

## 10. Referencias

1. LCDWiki. *3.5inch ESP32-S3 Display (ES3C35P)*. <https://www.lcdwiki.com/3.5inch_ESP32-S3_Display>
2. Espressif Systems. *ESP32-S3 Series Datasheet*. <https://www.espressif.com/sites/default/files/documentation/esp32-s3_datasheet_en.pdf>
3. Espressif Systems. *Arduino-ESP32 Core Documentation*. <https://docs.espressif.com/projects/arduino-esp32/en/latest/>
4. Moon On Our Nation. *Arduino_GFX Library*. <https://github.com/moononournation/Arduino_GFX>
5. Adafruit. *DHT11/DHT22 Sensor Tutorial*. <https://learn.adafruit.com/dht>
6. Wokwi. *Documentation*. <https://docs.wokwi.com>

---

## 11. Licencia

Distribuido bajo la licencia [MIT](LICENSE). Copyright (c) 2026 Jrgil20.
