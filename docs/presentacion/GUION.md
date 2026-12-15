# Guion — Watchdog de Cadena de Frío

Duración objetivo: **14:45** (límite 15:00).

**Reparto**: **A = Gabriel Castellano** · **B = Jesus Gil** (si lo prefieren al revés, se cambia en un minuto).

Criterios que se evalúan: Funcionalidad 40 % · Claridad técnica 30 % · Estructura y síntesis 20 % · Trabajo en equipo 10 %.

---

## 1 · Portada — 0:20 · A · [0:00 → 0:20]

- Saludo, nombres y curso.
- Una frase: *"Un vigilante independiente para cámaras frigoríficas: mide por su cuenta y corta la carga con un relé, sin estar en la red."*

---

## 2 · El problema — 1:00 · A · [0:20 → 1:20]

- Octubre–noviembre 2026, Europa: atacantes entran a controladores IoT de refrigeración expuestos a Internet.
- Fuerzan **descongelados prolongados**: de ahí los ~50 °C sostenidos.
- **Lo grave no es el frío perdido, es que el mismo equipo que enfría es el que avisa.** Silenciaron las alarmas y el ataque quedó invisible.
- Pierden perecederos y suministros médicos. Cierre: *"si vigilar y operar viven en el mismo equipo, el que controla a uno controla a los dos."*

---

## 3 · La propuesta — 0:50 · A · [1:20 → 2:10]

Recorrer los tres verbos:

1. **Percibe** con su propio sensor (DHT11), alimentado a 3.3 V desde la placa. No lo configura nadie de afuera.
2. **Decide** con su propia FSM: 28.0 °C sostenidos 5 s. Sin red, sin nube, sin comandos entrantes.
3. **Corta** con un contacto físico **NC** en serie con la carga. *"Apagar la alarma ya no es un comando: es agarrar un destornillador."*

Frase de cierre: **para volver atrás, alguien tiene que tocar la pantalla** (PIN 1234).

---

## 4 · Requisitos — 0:40 · B · [2:10 → 2:50]

Tabla RF-01…RF-04 + RNF-01, de a una línea:

- RF-01: mide cada 2 s. RF-02: 28 °C durante 5 s. RF-03: abre NC y suena. RF-04: solo con PIN.
- RNF-01: **el binario no tiene Wi-Fi, Bluetooth, HTTP ni MQTT**.
- Dos reglas de arquitectura: nada de `delay()` en `loop()` y relé a LOW antes que cualquier otra cosa.

---

## 5 · La placa — 0:50 · B · [2:50 → 3:40]

- Hoseyond **ES3C35P**: ESP32-S3 con 16 MB flash y 8 MB PSRAM.
- Pantalla **320×480 por QSPI** (ST77922), **táctil capacitivo** ST7123 por I²C, **códec ES8311** + amplificador FM8002E.
- *"Por qué no un Arduino + LCD: acá la interfaz, el audio y la lógica viven en el mismo chip, sin una PC al lado."*
- Si hay foto: señalar la placa encendida, no leer specs.

---

## 6 · Lista de materiales — 0:40 · B · [3:40 → 4:20]

Recorrer rápido, agrupando:

- **Cerebro y cara**: la placa.
- **Sentido**: DHT11 KY-015.
- **Mano**: relé 5 V + PN2222 + 1N4007 + 1 kΩ / 330 Ω.
- **Testigo**: LED rojo (carga) y LED verde.
- **Energía**: 5 V (Mega 2560 o MB102) solo para bobina y COM; **tierra común obligatoria**.
- **Cable**: JST 4 pines a Dupont, sin soldadura.

---

## 7 · Pinout — 0:55 · B · [4:20 → 5:15]

Punto fuerte de claridad técnica:

- El JST **I²C (IO38/IO39) NO se usa**: es el bus interno compartido por el táctil y el códec. Colgar algo ahí rompe pantalla o audio.
- Se usa el JST **IO (IO45/IO46)**: 3.3 V, libre.
- **IO46 → DHT11**: strapping benigno (puede arrancar en alto).
- **IO45 → relé**: al reset tiene que estar en 0 porque es `VDD_SPI`; el firmware hace `digitalWrite(RELE, LOW)` antes que cualquier otra cosa.
- Cerrar: *"la spec original decía IO38/IO39; se corrigió al revisar el bus del táctil."* (muestra criterio, no error).

---

## 8 · Conexiones I — 0:50 · B · [5:15 → 6:05]

Recorrer la mitad izquierda del diagrama en orden:

1. JST IO: pin 1 = 3.3 V → VCC del DHT; pin 3 = IO46 → S (DATA); pin 2 = GND → **cable verde**, la única tierra.
2. IO45 → **1 kΩ** → base del PN2222 (pata central).
3. Emisor (pata izquierda) → tierra común.
4. Colector (pata derecha) → bobina 2 + **ánodo** del 1N4007 (lado negro).
5. **Cátodo** (franja plateada) → bobina 1, que también va a +5 V.

---

## 9 · Conexiones II — 0:50 · B · [6:05 → 6:55]

1. **Riel +5 V** → bobina 1 y **COM** del relé.
2. **NC** → 330 Ω → LED rojo → GND. **NO queda libre**.
3. "Fuente" = Arduino Mega usado **solo como 5 V** (o MB102 + 9 V): alimenta bobina y COM.
4. **Tierra común**: el cable verde une el GND del JST IO con el riel GND. Sin eso, el relé conmuta solo.
5. Nunca 5 V a IO45, IO46 ni 3.3 V: la ESP32-S3 es de 3.3 V.

---

## 10 · Fail-safe — 0:50 · B · [6:55 → 7:45]

Este es el argumento de ingeniería, decirlo despacio:

- **Reposo = seguro**: LOW ⇒ bobina apagada ⇒ NC cerrado ⇒ la cámara enfría y el LED está encendido.
- **Alarma = corte**: HIGH ⇒ bobina energizada ⇒ NC abre ⇒ el LED se apaga. Se oye el clic.
- Si el firmware se cuelga, se resetea o el sensor falla, el sistema **se queda en el estado seguro**.
- El 1N4007 en paralelo con la bobina es la rueda libre del pico inductivo.

---

## 11 · Firmware · módulos — 0:35 · A · [7:45 → 8:20]

- `watchdog_cadena_frio.ino`: FSM y PIN.
- `config.h`: pines, umbrales, tiempos (todo en un lugar).
- `display_ui`: QSPI + framebuffer Arduino_Canvas + las dos vistas.
- `touch_driver`: ST7123, debounce 120 ms.
- `audio_alarm`: tono I²S sin bloquear.
- `flash.sh`: flasheo offline + monitor 115200.

*"Un sketch, cinco responsabilidades: el que lee el sensor no dibuja la pantalla."*

---

## 12 · FSM — 1:00 · A · [8:20 → 9:20]

Recorrer los tres estados con el dedo:

- **NORMAL** → si T ≥ 28.0 °C pasa a **PRE_ALERTA** (cuenta 5000 ms).
- Si baja antes de los 5 s → vuelve a NORMAL: **así se filtran los falsos positivos**.
- 5 s continuos → **ALARMA BLOQUEADA**: relé corta, sirena, teclado.
- Aunque la temperatura baje, **el bloqueo persiste**; solo sale con PIN 1234 + OK.
- Después del PIN: **30 s de gracia** antes de volver a vigilar.
- Sensor: `isnan` no cambia de estado; tras **3 lecturas inválidas** seguidas avisa, sin disparar.
- Todo con `millis()`: ningún `delay()` en `loop()`.

---

## 13 · UI táctil — 0:40 · A · [9:20 → 10:00]

- **Vista normal**: temperatura grande, humedad, umbral y estado del relé `ACTIVO – NC`.
- **Vista alarma**: banner rojo `ALERTA: POSIBLE SABOTAJE`, temperatura crítica, aviso de corte y teclado 0–9 / BORRAR / OK con PIN enmascarado.
- Detalle: el framebuffer se redibuja solo cuando cambia algo (menos parpadeo).

Si hay foto: señalar la vista real y compararla con lo que acaban de describir.

---

## 14 · Demo en vivo — 3:00 · A · [10:00 → 13:00]

**Antes de empezar**: prototipo encendido y estable; DHT a temperatura ambiente; monitor serie abierto (opcional); tener el link de Wokwi a mano.

1. **Arranque seguro** (10 s): LED rojo encendido, pantalla en verde, `ACTIVO – NC`.
2. **Rebote térmico** (30 s): acercar la mano/calor **menos de 5 s** y retirar → no debe disparar. *Esto demuestra el filtro anti-falsos-positivos.*
3. **Disparo** (40 s): calentar sostenido hasta pasar los 28 °C → banner rojo, sirena, **clic del relé**: el LED se apaga. Señalar el LED apagado mientras suena.
4. **Persistencia** (30 s): dejar enfriar el sensor. *"Podría bajar a 20 °C y seguiría bloqueado."*
5. **PIN incorrecto** (20 s): `0000` + OK → rechazo; nada vuelve.
6. **Desbloqueo** (30 s): `1234` + OK → la sirena calla, el LED vuelve, comienza la gracia de 30 s.
7. **Cierre de demo** (20 s): *"el corte no fue una línea de código: fue un contacto que se abrió."*

**Si algo falla**: no improvisar con el hardware. Pasar al gemelo de Wokwi (`wokwi.com/projects/482960920509855745`) y seguir el mismo guion (ahí el PIN va por el monitor serie). Se dice y se sigue: *"por eso lo validamos también en simulación."*

---

## 15 · Validación — 0:45 · B · [13:00 → 13:45]

- Ocho pruebas P1–P8, todas OK: arranque, rebote, disparo, persistencia, PIN incorrecto, desbloqueo, fallo de sensor y aislamiento de red.
- **Hardware real (2026-12-09)**: LCD QSPI, táctil ST7123, audio ES8311 y DHT11 verificados; FSM y relé en banco.
- **Wokwi**: ciclo completo, con relé simulado `transistor: pnp` para que HIGH corte igual que el PN2222 real.
- Decir la prueba de P7 (fallo de sensor) y P8 (sin red): son las que más pesan en el diseño.

---

## 16 · Conclusiones — 0:45 · A · [13:45 → 14:30]

- **Cumplido**: watchdog fuera de banda, fail-safe por diseño (reposo = seguro), desbloqueo exclusivamente físico.
- **Limitaciones**: DHT11 ±2 °C y 1 °C de resolución; un solo sensor; carga simulada con LED; Wokwi no simula LCD/táctil/I²S.
- **Trabajo futuro**: redundancia con votación por mayoría; registro en microSD; watchdog de hardware + respaldo de energía; encapsulado y prueba sobre una carga real.

---

## 17 · Cierre — 0:15 · A · [14:30 → 14:45]

- "Gracias." Repo y Wokwi en pantalla.
- Invitar preguntas. Si preguntan por IO38/IO39 → responder con slide 7. Si preguntan por el relé → slide 10.

---

## Reparto (resumen)

| Bloque | Láminas | Quién |
|---|---|---|
| Contexto y propuesta | 1–3 | A |
| Requisitos | 4 | B |
| Hardware (placa, BOM, pinout, conexiones, fail-safe) | 5–10 | B |
| Firmware (módulos, FSM, UI) | 11–13 | A |
| Demo | 14 | A |
| Validación | 15 | B |
| Conclusiones y cierre | 16–17 | A |

Tiempo total: **14:45**. Si vas con reloj y llegas a 13:00 en la lámina 14, acortar el paso 2 (rebote) a 15 s.
