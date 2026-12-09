# Watchdog Independiente de Cadena de Frío

Monitor autónomo fuera de banda (ESP32-S3 + LCD táctil 3.5" + DHT11 + relé 5V) que vigila la
temperatura de una cámara frigorífica y ejecuta un corte físico de emergencia ante
sobrecalentamiento sostenido. El restablecimiento exige PIN físico en la pantalla táctil.
Sin Wi-Fi, sin Bluetooth, sin MQTT ni servidores web (RNF-01).

**Curso:** Arquitectura del Computador Aplicada
**Placa:** Hosyond ESP32-S3 3.5" CYD Capacitive Touch (LCDWiki ES3C35P)

## Estado

- [x] Pinout interno resuelto (ES3C35P)
- [x] Diagrama de conexiones en protoboard + diagrama Wokwi (`docs/`)
- [ ] Firmware Arduino IDE: FSM, UI, audio I2S, táctil
- [ ] Web (opencode)

## Pinout

| Función | Pin | Notas |
| --- | --- | --- |
| DHT11 DATA | IO46 | Puerto JST IO (3.3V, GND, IO45, IO46); pull-up 4.7–10 kΩ |
| Relé IN | IO45 | LOW = seguro (NC cerrado, carga encendida); HIGH = corte |
| LCD QSPI | CS 10, SCK 12, D0 11, D1 13, D2 14, D3 9, BL 41 | ST77922, sin pin DC; RST = EN |
| Táctil capacitivo | SDA IO38, SCL IO39, INT 47, RST 48 | I²C interno de la placa |
| Audio (ES8311 + FM8002E) | I²C SDA 38 / SCL 39; I2S MCLK 17, BCLK 18, LRCK 21, DOUT 15, DIN 16, PA_EN 1 | PA_EN LOW habilita |

> **Contradicción pendiente:** la especificación original (`docs/`) indica DHT11 en IO38 y
> relé en IO39 usando el puerto I2C. En esta placa IO38/IO39 son el I²C interno compartido
> por táctil (0x55) y códec ES8311 (0x18): usarlos para periféricos externos rompe el táctil
> y el audio. Por eso el cable JST va al puerto IO. Falta actualizar la spec y el firmware.

## Estructura

```
docs/            especificación, diagramas de armado y Wokwi
firmware/        (pendiente, agy)
```

## Documentos

- `docs/Especificación_Técnica_y_Guía_de_Armado_-_Watchdog_de_Cadena_de_Frío.md` — spec original
- `docs/diagrama_protoboard.html` — guía visual de conexiones en protoboard
- `docs/wokwi_diagram.json` — diagrama importable en wokwi.com (DHT22, relé, LED de carga, buzzer)

## Colaboración

Dos agentes trabajan este repo en paralelo; ver `AGENTS.md`.
