# Guion — Watchdog de Cadena de Frío

Duración objetivo: **14:25** (límite 15:00).

**Reparto**: **A = Gabriel Castellano** · **B = Jesus Gil** (si lo prefieren al revés, se cambia en un minuto).

Criterios que se evalúan: Funcionalidad 40 % · Claridad técnica 30 % · Estructura y síntesis 20 % · Trabajo en equipo 10 %.

---

## 1 · Portada — 0:20 · A · [0:00 → 0:20]

- Saludo, nombres y curso.
- Una frase: *"Un vigilante independiente para cámaras frigoríficas: mide por su cuenta y corta la carga con un relé, sin estar en la red."*

---

## 2 · El problema — 0:50 · A · [0:20 → 1:10]

- Octubre–noviembre 2026, Europa: atacantes entran a controladores IoT de refrigeración expuestos a Internet.
- Fuerzan **descongelados prolongados**: de ahí los ~50 °C sostenidos.
- **Lo grave no es el frío perdido, es que el mismo equipo que enfría es el que avisa.** Silenciaron las alarmas y el ataque quedó invisible.
- Pierden perecederos y suministros médicos. Cierre: *"si vigilar y operar viven en el mismo equipo, el que controla a uno controla a los dos."*

---

## 3 · La propuesta — 0:45 · A · [1:10 → 1:55]

Recorrer los tres verbos:

1. **Percibe** con su propio sensor (DHT11), alimentado a 3.3 V desde la placa. No lo configura nadie de afuera.
2. **Decide** con su propia FSM: 28.0 °C sostenidos 5 s. Sin red, sin nube, sin comandos entrantes.
3. **Corta** con un contacto físico **NC** en serie con la carga. *"Apagar la alarma ya no es un comando: es agarrar un destornillador."*

Frase de cierre: **para volver atrás, alguien tiene que tocar la pantalla** (PIN 1234).

---

## 4 · Requisitos — 0:40 · B · [1:55 → 2:35]

Tabla RF-01…RF-04 + RNF-01, de a una línea:

- RF-01: mide cada 2 s. RF-02: 28 °C durante 5 s. RF-03: abre NC y suena. RF-04: solo con PIN.
- RNF-01: **el binario no tiene Wi-Fi, Bluetooth, HTTP ni MQTT**.
- Dos reglas de arquitectura: nada de `delay()` en `loop()` y relé a LOW antes que cualquier otra cosa.

---

## 5 · La placa — 0:50 · B · [2:35 → 3:25]

- Hoseyond **ES3C35P**: ESP32-S3 con 16 MB flash y 8 MB PSRAM.
- Pantalla **320×480 por QSPI** (ST77922), **táctil capacitivo** ST7123 por I²C, **códec ES8311** + amplificador FM8002E.
- *"Por qué no un Arduino + LCD: acá la interfaz, el audio y la lógica viven en el mismo chip, sin una PC al lado."*
- Señalar la placa encendida de la foto, no leer specs.

---

## 6 · Lista de materiales — 0:40 · B · [3:25 → 4:05]

Recorrer rápido, agrupando:

- **Cerebro y cara**: la placa.
- **Sentido**: DHT11 KY-015.
- **Mano**: relé 5 V + PN2222 + 1N4007 + 1 kΩ / 330 Ω.
- **Testigo**: LED rojo (carga) y LED verde.
- **Energía**: 5 V (Mega 2560 o MB102) solo para bobina y COM; **tierra común obligatoria**.
- **Cable**: JST 4 pines a Dupont, sin soldadura.

---

## 7 · Pinout — 0:55 · B · [4:05 → 5:00]

Punto fuerte de claridad técnica:

- El JST **I²C (IO38/IO39) NO se usa**: es el bus interno compartido por el táctil y el códec. Colgar algo ahí rompe pantalla o audio.
- Se usa el JST **IO (IO45/IO46)**: 3.3 V, libre.
- **IO46 → DHT11**: strapping benigno (puede arrancar en alto).
- **IO45 → relé**: al reset tiene que estar en 0 porque es `VDD_SPI`; el firmware hace `digitalWrite(RELE, LOW)` antes que cualquier otra cosa.
- Cerrar: *"la spec original decía IO38/IO39; se corrigió al revisar el bus del táctil."* (muestra criterio, no error).

---

## 8 · Conexiones I — 0:45 · B · [5:00 → 5:45]

Recorrer la mitad izquierda del diagrama en orden:

1. JST IO: pin 1 = 3.3 V → VCC del DHT; pin 3 = IO46 → S (DATA); pin 2 = GND → **cable verde**, la única tierra.
2. IO45 → **1 kΩ** → base del PN2222 (pata central).
3. Emisor (pata izquierda) → tierra común.
4. Colector (pata derecha) → bobina 2 + **ánodo** del 1N4007 (lado negro).
5. **Cátodo** (franja plateada) → bobina 1, que también va a +5 V.

---

## 9 · Conexiones II — 0:45 · B · [5:45 → 6:30]

1. **Riel +5 V** → bobina 1 y **COM** del relé.
2. **NC** → 330 Ω → LED rojo → GND. **NO queda libre**.
3. "Fuente" = Arduino Mega usado **solo como 5 V** (o MB102 + 9 V): alimenta bobina y COM.
4. **Tierra común**: el cable verde une el GND del JST IO con el riel GND. Sin eso, el relé conmuta solo.
5. Nunca 5 V a IO45, IO46 ni 3.3 V: la ESP32-S3 es de 3.3 V.

---

## 10 · Conexiones III · el circuito en Wokwi — 0:35 · B · [6:30 → 7:05]

- *"Y este es el mismo circuito armado en el simulador."*
- **Mismos GPIO que la placa real**: IO46 al DHT y IO45 al relé — el firmware es el mismo.
- Lo que cambia son las piezas, porque Wokwi no tiene las de la CYD: un **DHT22** hace de DHT11, el relé es un **módulo con transistor pnp** (equivalente al PN2222) y el **buzzer** reemplaza al speaker I²S.
- Señalar el **LED rojo**: es la carga conectada en NC. El buzzer, abajo.
- El táctil no existe en Wokwi: el PIN va por el monitor serie (se muestra en la lámina 16).

---

## 11 · Fail-safe — 0:50 · B · [7:05 → 7:55]

Este es el argumento de ingeniería, decirlo despacio:

- **Reposo = seguro**: LOW ⇒ bobina apagada ⇒ NC cerrado ⇒ la cámara enfría y el LED está encendido.
- **Alarma = corte**: HIGH ⇒ bobina energizada ⇒ NC abre ⇒ el LED se apaga. Se oye el clic.
- Si el firmware se cuelga, se resetea o el sensor falla, el sistema **se queda en el estado seguro**.
- El 1N4007 en paralelo con la bobina es la rueda libre del pico inductivo.

---

## 12 · Firmware · módulos — 0:35 · A · [7:55 → 8:30]

- `watchdog_cadena_frio.ino`: FSM y PIN.
- `config.h`: pines, umbrales, tiempos (todo en un lugar).
- `display_ui`: QSPI + framebuffer Arduino_Canvas + las dos vistas.
- `touch_driver`: ST7123, debounce 120 ms.
- `audio_alarm`: tono I²S sin bloquear.
- `flash.sh`: flasheo offline + monitor 115200.

*"Un sketch, cinco responsabilidades: el que lee el sensor no dibuja la pantalla."*

---

## 13 · FSM — 0:55 · A · [8:30 → 9:25]

Recorrer los tres estados con el dedo:

- **NORMAL** → si T ≥ 28.0 °C pasa a **PRE_ALERTA** (cuenta 5000 ms).
- Si baja antes de los 5 s → vuelve a NORMAL: **así se filtran los falsos positivos**.
- 5 s continuos → **ALARMA BLOQUEADA**: relé corta, sirena, teclado.
- Aunque la temperatura baje, **el bloqueo persiste**; solo sale con PIN 1234 + OK.
- Después del PIN: **30 s de gracia** antes de volver a vigilar.
- Sensor: `isnan` no cambia de estado; tras **3 lecturas inválidas** seguidas avisa, sin disparar.
- Todo con `millis()`: ningún `delay()` en `loop()`.

---

## 14 · UI táctil — 0:35 · A · [9:25 → 10:00]

- **Vista normal**: temperatura grande, humedad, umbral y estado del relé `ACTIVO – NC`.
- **Vista alarma**: banner rojo `ALERTA: POSIBLE SABOTAJE`, temperatura crítica, aviso de corte y teclado 0–9 / BORRAR / OK con PIN enmascarado.
- Detalle: el framebuffer se redibuja solo cuando cambia algo (menos parpadeo).
- Señalar las dos fotos reales (24.7 °C normal / 30.9 °C alarma).

---

## 15 · Demo en vivo — 2:30 · A · [10:00 → 12:30]

**Antes de empezar**: prototipo encendido y estable; DHT a temperatura ambiente; monitor serie abierto (opcional); tener el link de Wokwi a mano.

1. **Arranque seguro** (10 s): LED rojo encendido, pantalla en verde, `ACTIVO – NC`.
2. **Rebote térmico** (25 s): acercar la mano/calor **menos de 5 s** y retirar → no debe disparar. *Esto demuestra el filtro anti-falsos-positivos.*
3. **Disparo** (35 s): calentar sostenido hasta pasar los 28 °C → banner rojo, sirena, **clic del relé**: el LED se apaga. Señalar el LED apagado mientras suena.
4. **Persistencia** (20 s): dejar enfriar el sensor. *"Podría bajar a 20 °C y seguiría bloqueado."*
5. **PIN incorrecto** (15 s): `0000` + OK → rechazo; nada vuelve.
6. **Desbloqueo** (25 s): `1234` + OK → la sirena calla, el LED vuelve, comienza la gracia de 30 s.
7. **Cierre de demo** (10 s): *"el corte no fue una línea de código: fue un contacto que se abrió."*

**Si algo falla**: no improvisar con el hardware. Pasar a la lámina 16 (Wokwi) y seguir el mismo guion. Se dice y se sigue: *"por eso lo validamos también en simulación."*

---

## 16 · Entorno de simulación · Wokwi — 0:20 · A · [12:30 → 12:50]

- **Qué simula**: ESP32-S3 (DevKitC-1), DHT22 en IO46, módulo de relé con `transistor: pnp` en IO45, LED rojo como carga NC, buzzer pasivo.
- **Qué no**: LCD 320×480, táctil ST7123 y códec I²S — por eso el altavoz pasa a buzzer y el teclado al monitor serie (`1234` + Enter).
- Corrida verificada: 24.0 → 30.6 °C → PRE-ALERTA → a los 5 s `ESTADO_ALARMA_BLOQUEADA` → `Rele HIGH: contacto NC abierto, carga cortada`.
- El QR y el link quedan en la lámina: es el plan B de la demo y el "entorno de simulación" de la entrega.

---

## 17 · Validación — 0:40 · B · [12:50 → 13:30]

- Ocho pruebas P1–P8, todas OK: arranque, rebote, disparo, persistencia, PIN incorrecto, desbloqueo, fallo de sensor y aislamiento de red.
- **Hardware real (2026-12-09)**: LCD QSPI, táctil ST7123, audio ES8311 y DHT11 verificados; FSM y relé en banco.
- **Wokwi**: ciclo completo, con relé simulado `transistor: pnp` para que HIGH corte igual que el PN2222 real.
- Decir la prueba de P7 (fallo de sensor) y P8 (sin red): son las que más pesan en el diseño.

---

## 18 · Conclusiones — 0:40 · A · [13:30 → 14:10]

- **Cumplido**: watchdog fuera de banda, fail-safe por diseño (reposo = seguro), desbloqueo exclusivamente físico.
- **Limitaciones**: DHT11 ±2 °C y 1 °C de resolución; un solo sensor; carga simulada con LED; Wokwi no simula LCD/táctil/I²S.
- **Trabajo futuro**: redundancia con votación por mayoría; registro en microSD; watchdog de hardware + respaldo de energía; encapsulado y prueba sobre una carga real.

---

## 19 · Cierre — 0:15 · A · [14:10 → 14:25]

- "Gracias." Repo y Wokwi en pantalla.
- Invitar preguntas. Si preguntan por IO38/IO39 → responder con lámina 7. Si preguntan por el relé → lámina 11.

---

## Reparto (resumen)

| Bloque | Láminas | Quién |
|---|---|---|
| Contexto y propuesta | 1–3 | A |
| Requisitos | 4 | B |
| Hardware (placa, BOM, pinout, conexiones 1–3, fail-safe) | 5–11 | B |
| Firmware (módulos, FSM, UI) | 12–14 | A |
| Demo | 15 | A |
| Simulación Wokwi | 16 | A |
| Validación | 17 | B |
| Conclusiones y cierre | 18–19 | A |

Tiempo total: **14:25**. Si vas con reloj y llegás a 10:00 en la lámina 15, venís bien.
