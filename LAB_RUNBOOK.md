# Runbook Offline de Laboratorio — Watchdog Cadena de Frío

Guía rápida de arranque tras reiniciar la laptop o trabajar sin internet en el laboratorio.

## 1. Qué ya está guardado en local (persiste tras reiniciar)

Nada depende de `/tmp` ni de conexión a internet:

- Firmware fuente: `firmware/watchdog_cadena_frio/`
- Binario precompilado: `firmware/build/` (`*.bin` listo para flashear en segundos)
- Script de flasheo + monitor serie: `firmware/flash.sh`
- CLI y toolchain offline: `~/.local/bin/arduino-cli`, `~/.arduino15/` (core `esp32:esp32` 2.0.9 + `esptool`)
- Librerías Arduino: `~/Arduino/libraries/` (`DHT_sensor_library`, `Adafruit_Unified_Sensor`, `GFX_Library_for_Arduino` v1.5.5)
- Dependencia Python: `pyserial` (`python3 -m serial.tools.miniterm`)

---

## 2. Pasos al llegar al laboratorio (tras reiniciar)

1. Conectar la **ESP32-S3 (`ES3C35P`)** por USB-C a la laptop.
2. Abrir terminal y ejecutar:

```bash
cd ~/watchdog-cadena-frio && ./firmware/flash.sh
```

El script detecta `/dev/ttyACM*` o `/dev/ttyUSB*`, flashea el binario precompilado sin recompilar y abre el monitor serie a `115200` baudios (salir con `Ctrl+]`).

### Si aparece "Permiso denegado" en el puerto serie

```bash
sudo chmod 666 /dev/ttyACM0
./firmware/flash.sh
```

*(Para hacerlo permanente: `sudo usermod -aG dialout $USER` y volver a iniciar sesión.)*

### Si modificaste el código en el laboratorio

```bash
./firmware/flash.sh --rebuild
```

Recompila todo 100% offline y vuelve a flashear.

---

## 3. Cableado con Arduino Mega (solo fuente 5 V) + ESP32-S3

> **Regla eléctrica crítica:** La ESP32-S3 trabaja estrictamente a **3.3 V**. Nunca conectar 5 V a `IO45`, `IO46`, `3.3V` ni al bus I2C interno (`IO38`/`IO39`). El módulo DHT11 (KY-015) **DEBE** alimentarse a `3.3 V` desde la ESP32-S3 (nunca desde los `5 V` del Mega, porque su pull-up interno inyectaría 5 V a `IO46`).

| Origen (y color cable JST `IO`) | Destino | Notas |
| --- | --- | --- |
| Arduino Mega `5V` | Riel `+5V` protoboard → Relé `VCC` y borne `COM` | Alimenta solo bobina del relé y carga LED |
| Arduino Mega `GND` | Riel `GND` protoboard ↔ ESP32-S3 `GND` (Verde) | **Tierra común obligatoria** |
| ESP32-S3 `3.3V` (Rojo) | DHT11 KY-015 **pin central (`+`/`VCC`)** | Alimentación segura `3.3 V` (pull-up `5.1 kΩ` integrado) |
| ESP32-S3 `IO46` (Negro) | DHT11 KY-015 **pin `S` (`DATA`)** | Lectura cada `2000 ms` |
| ESP32-S3 `IO45` (Amarillo) | Resistencia `1 kΩ` → Base `PN2222` → Relé `IN` | `LOW` = seguro (NC cerrado); `HIGH` = corte |
| Relé `NC` | Resistencia `330 Ω` → LED carga → `GND` | Encendido en reposo, se apaga al cortar |

*(No conectar nada al puerto JST `I2C` `IO38`/`IO39`: está reservado internamente para el táctil `ST7123` `0x55` y el códec de audio `ES8311` `0x18`.)*

---

## 4. Verificación rápida en vivo (Demo)

1. **Arranque seguro:** Al encender, el LED de carga queda **encendido** (`IO45 = LOW`), la pantalla muestra temperatura/humedad en verde y `RELE 5V: ACTIVO - NC`.
2. **Sobrecalentamiento:** Calentar el DHT11 (`>= 28.0 °C` durante `5 s` continuos) → aparece `PRE-ALERTA` con cuenta regresiva.
3. **Corte físico y alarma:** A los `5 s` entra a `ESTADO_ALARMA_BLOQUEADA`, el relé pasa a `HIGH` (LED se apaga), suena alarma intermitente por el speaker y aparece el teclado táctil (`ST7123`, `120 ms` + detección de soltado).
4. **Persistencia:** Aunque el DHT11 vuelva a enfriarse, el corte continúa bloqueado.
5. **Desbloqueo y gracia de 30 s:** Ingresar `1234` + `OK` en pantalla táctil (o `1234` + Enter por monitor serie) → alarma se detiene, el LED vuelve a encender y entra un **período de gracia de 30 s** (`DESBLOQUEADO (GRACIA)` / `VIGILANCIA EN X s`) para que el sensor enfríe sin re-disparar la alarma.

---

## 5. Solución rápida de problemas

- **Pantalla en negro tras flashear con `esptool`:** En la `ES3C35P` el `RST` del LCD va atado a `EN`/`CHIP_PU`. Desenchufar el USB-C ~3 segundos y volver a enchufar para hacer un *power-cycle* en frío del panel ST77922.
- **No entra en modo flasheo al subir (pull-up en `IO46`):** Desconectar momentáneamente el cable `S` del DHT11 o mantener presionado `BOOT`, pulsar `RESET`, soltar `BOOT` y correr `./firmware/flash.sh`.
- **Ambos USB conectados (Mega + ESP32-S3):** `flash.sh` detecta automáticamente el puerto Espressif (`VID 303a`) e ignora el Arduino Mega (`VID 2341`).
- **El puerto no aparece:** Probar otro cable USB-C (algunos son solo de carga, sin líneas de datos) y revisar con `ls /dev/ttyACM* /dev/ttyUSB*`.
- **Táctil no responde en una demo:** Usar el fallback inmediato por monitor serie escribiendo `1234` + Enter.
