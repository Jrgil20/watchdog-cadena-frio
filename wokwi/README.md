# Simulación Wokwi — Watchdog de Cadena de Frío

Proyecto mínimo para validar la lógica de seguridad en [wokwi.com](https://wokwi.com).
Wokwi no simula la LCD táctil ni el códec I2S de la CYD, así que aquí el prototipo usa:

| Pieza real | En Wokwi |
| --- | --- |
| ESP32-S3 3.5" CYD | `board-esp32-s3-devkitc-1` |
| DHT11 | `wokwi-dht22` (mismo protocolo, librería Adafruit) |
| Relé 5V + PN2222 | `wokwi-relay-module` con `transistor: "pnp"` (HIGH = corte) |
| Carga NC | LED rojo + resistencia 330 Ω |
| SPEAKER I2S | `wokwi-buzzer` pasivo en IO1 |
| Teclado táctil PIN | Monitor serie (escribir `1234` + Enter) |
| Ranura microSD (`SD_MMC`) | `wokwi-microsd-card` por SPI (`CS=10`, `DI=11`, `SCK=12`, `DO=13`) |

## Archivos

- `diagram.json` — hardware simulado (incluye `wokwi-microsd-card`), conexiones y monitor serie
- `sketch.ino` — FSM no bloqueante (`millis`), umbral 28 °C / 5 s, PIN por serie y registro CSV opcional en `/eventos.csv`
- `libraries.txt` — `DHT sensor library` + `Adafruit Unified Sensor` (`SD` y `SPI` vienen integradas en el core ESP32)

## Cargar en wokwi.com

Proyecto guardado: <https://wokwi.com/projects/482960920509855745>

> Nota: si actualizas desde la versión anterior sin microSD, pega el nuevo `diagram.json` y `sketch.ino` en tu copia de Wokwi.

Para recrearlo desde cero:

1. Crear proyecto nuevo: <https://wokwi.com/projects/new/esp32-s3>
2. Pestaña del diagrama → botón de código/JSON → pegar `diagram.json`.
3. Pestaña `sketch.ino` → pegar el contenido (reemplazar el blink).
4. Library Manager (`+`) → agregar **DHT sensor library** (arrastra la dependencia
   **Adafruit Unified Sensor**).
5. Play.

> El monitor serie debe mostrar `=== Watchdog de Cadena de Frio ... ===` a 115200 baud.

## Guion de demo

1. Arranque seguro: LED de carga **encendido**, relé `LOW` (COM-NC cerrado).
2. Calentar: click en el DHT22 → `temperature` a `30.0`.
3. Pre-alerta: el monitor muestra `PRE-ALERTA` y el conteo de 5000 ms.
4. A los 5 s: `ESTADO_ALARMA_BLOQUEADA`, el LED se apaga (contacto NC abierto)
   y el buzzer suena intermitente.
5. Bajar la temperatura a `24.0`: el bloqueo **persiste**.
6. Desbloquear: escribir `1234` + Enter en el monitor serie → alarma se detiene,
   relé vuelve a `LOW` y el LED de carga se enciende.
7. PIN incorrecto (`0000` + Enter): feedback de rechazo, sigue bloqueado.
8. Consultar registro persistente: escribir `log` (o `dump`) + Enter en el monitor
   serie para imprimir el contenido de `/eventos.csv` guardado en la microSD virtual.

## Notas

- `transistor: "pnp"` es obligatorio para que el módulo de Wokwi sea activo en HIGH
  como el PN2222 real; sin eso el relé simulado invierte la lógica.
- En Wokwi la microSD usa SPI (`IO10–IO13`) porque la placa simulada no tiene pantalla QSPI ni ranura `SD_MMC`. En la ES3C35P real, `IO10–IO13` están ocupados por la LCD ST77922 y la ranura microSD integrada usa `SD_MMC` (`CLK=5`, `CMD=4`, `D0=6`, `D1=7`, `D2=2`, `D3=3`).
- Si se desactiva la tarjeta (`#define ENABLE_SD_LOG 0`) o falla su inicialización, la lógica de seguridad sigue funcionando con normalidad.
- El sketch es solo simulación. El firmware de producción (LCD/táctil/I2S) está en `firmware/watchdog_cadena_frio/`.
