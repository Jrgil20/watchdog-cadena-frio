# Watchdog Independiente de Cadena de Frío

**Sistema embebido fuera de banda con corte físico *fail-safe* para cámaras frigoríficas**

| | |
|---|---|
| **Autores** | Gabriel Castellano · Jesús Gil |
| **Docente** | Eva Ruiz |
| **Asignatura** | Arquitectura del Computador Aplicada — Proyecto Final |
| **Fecha** | Diciembre de 2026 |
| **Repositorio** | <https://github.com/Jrgil20/watchdog-cadena-frio> |
| **Simulación** | <https://wokwi.com/projects/482960920509855745> |

## Resumen

Los incidentes de ciberseguridad de octubre y noviembre de 2026 contra infraestructuras de
refrigeración industrial expusieron un fallo de diseño: el mismo controlador conectado a
Internet que operaba la cámara era el que vigilaba su temperatura. Un atacante que
comprometió ese equipo pudo forzar ciclos de descongelado prolongados y silenciar las
alarmas al mismo tiempo. Este proyecto propone y construye un **watchdog independiente
fuera de banda**: un sistema embebido autónomo basado en un ESP32-S3 con pantalla táctil
de 3.5" (placa Hosyond ES3C35P) que mide la temperatura con su propio sensor DHT11, decide
con su propia máquina de estados y corta la carga mediante un relé físico en configuración
normalmente cerrada (NC). El dispositivo no expone ni invoca ninguna interfaz de red
(RNF-01), no utiliza `delay()` en su bucle principal y garantiza un arranque seguro con el
relé desenergizado. La detección exige que la temperatura supere los 28.0 °C durante 5
segundos continuos para filtrar falsos positivos; una vez en alarma, el bloqueo persiste
aunque la temperatura descienda y solo se restablece con el PIN `1234` ingresado en la
pantalla táctil, tras lo cual se concede una ventana de gracia de 30 segundos. Se validó
el prototipo en hardware real y en simulación (Wokwi) mediante un protocolo de ocho
pruebas (P1–P8).

**Palabras clave:** sistema embebido; ESP32-S3; watchdog; cadena de frío; fail-safe;
fuera de banda; máquina de estados; relé.

## 1. Introducción

### 1.1 Contexto y motivación

Entre octubre y noviembre de 2026 se registraron en Europa ataques contra
infraestructuras de refrigeración industrial en los que los atacantes aprovecharon
controladores IoT expuestos a Internet para forzar ciclos de descongelado prolongados,
elevando la temperatura interna hasta aproximadamente 50 °C. El daño no se limitó a la
pérdida de productos perecederos y suministros médicos: los atacantes también silenciaron
las alarmas digitales del propio equipo, de modo que el incidente parecía una anomalía
térmica legítima del sistema.

La lección de diseño es directa: si la función de operar y la función de vigilar viven en
el mismo equipo, quien controla una controla también la otra. La vigilancia debe ser
independiente del controlador que se quiere vigilar.

### 1.2 Planteamiento del problema

Se requiere un monitor autónomo, fuera de banda, que:

1. mida la temperatura real de la cámara con un sensor propio;
2. determine por sí mismo, sin red, si existe un sobrecalentamiento sostenido;
3. ejecute un corte físico de emergencia de la carga (fail-safe) ante esa condición;
4. mantenga el bloqueo aunque la temperatura descienda; y
5. permita el restablecimiento únicamente mediante una acción física presente, sin
   superficie de control remoto.

### 1.3 Objetivos

**Objetivo general.** Diseñar e implementar un prototipo de watchdog embebido fuera de
banda que detecte sobrecalentamiento sostenido en una cámara frigorífica y ejecute un
corte físico de emergencia, con desbloqueo exclusivamente físico mediante PIN.

**Objetivos específicos.**

- Integrar la placa ESP32-S3 3.5" (pantalla QSPI, táctil capacitivo y audio I²S) con un
  sensor DHT11 y una etapa de potencia con relé de 5 V.
- Implementar una máquina de estados finitos no bloqueante basada en `millis()`.
- Filtrar falsos positivos mediante una ventana continua de 5 s sobre el umbral.
- Garantizar un arranque seguro con el relé desenergizado y el contacto NC cerrado.
- Validar el comportamiento en simulación (Wokwi) y en hardware real mediante un
  protocolo reproducible de ocho pruebas.

### 1.4 Alcance

El prototipo cubre la medición de temperatura y humedad, la detección de anomalías, el
corte físico de una carga simulada con un LED, la alarma sonora por el altavoz integrado,
la interfaz gráfica táctil, el desbloqueo por PIN y el registro de eventos por puerto
serie. Quedan fuera del alcance la actuación sobre un compresor real, la redundancia de
sensores y el registro persistente en almacenamiento no volátil, que se plantean como
trabajo futuro.

## 2. Marco teórico

### 2.1 Vigilancia fuera de banda y diversidad de defensa

Un mecanismo *out-of-band* opera por un canal distinto del que usa el sistema vigilado.
Aplicado a este problema, implica un controlador independiente con su propio sensor y su
propia lógica de decisión, de modo que un compromiso del controlador principal no anule
la vigilancia. Es el mismo principio de diversidad funcional que recomienda la ingeniería
de seguridad para sistemas críticos: no depender de un único componente para detectar y
reaccionar ante una falla.

### 2.2 Diseño *fail-safe* con contacto normalmente cerrado

Un sistema *fail-safe* se diseña para que su estado de reposo o de falla sea el estado
seguro. En este proyecto el relé se energiza únicamente durante la alarma:

- **Reposo (estado seguro):** IO45 en `LOW`, bobina desenergizada, contacto NC cerrado,
  carga alimentada.
- **Alarma:** IO45 en `HIGH`, bobina energizada, contacto NC abierto, carga cortada.

Si el firmware se cuelga, la placa se reinicia o falla la alimentación del relé, la bobina
se desenergiza y el contacto NC vuelve a cerrar: la carga queda encendida, que es el
estado seguro deliberado (la refrigeración sigue operando y no se corta por un fallo del
watchdog). El diodo 1N4007 en paralelo con la bobina actúa como rueda libre y absorbe el
pico inductivo al desenergizar el coil.

### 2.3 Sistemas embebidos no bloqueantes

El firmware utiliza una máquina de estados finitos (FSM) gobernada por marcas de tiempo
obtenidas con `millis()`. Ninguna tarea espera activamente: la lectura del sensor, el
temporizador de anomalía, la alarma sonora y la lectura del teclado táctil conviven en el
mismo `loop()` sin `delay()`, de modo que la respuesta al toque no depende de esperar al
sensor ni la alarma deja de sonar mientras se dibuja la pantalla.

### 2.4 Aislamiento de red

El requisito no funcional RNF-01 prohíbe Wi-Fi, Bluetooth, servidores web, APIs REST,
WebSockets y clientes MQTT. El dispositivo es un sistema autónomo sin superficie de
control remoto; la única vía de restablecimiento es física.

### 2.5 Plataforma y componentes

- **ESP32-S3 (N16R8):** doble núcleo Xtensa LX7 a 240 MHz, 512 KB de SRAM, 16 MB de
  flash y 8 MB de PSRAM OPI.
- **Placa Hosyond ES3C35P (LCDWiki):** LCD IPS de 3.5" (320×480) con controlador ST77922
  por QSPI; táctil capacitivo por I²C (ST7123, dirección 0x55); códec de audio ES8311
  (0x18) con amplificador FM8002E y altavoz integrado.
- **DHT11 (módulo KY-015):** sensor digital de temperatura (±2 °C) y humedad (protocolo
  one-wire), alimentado a 3.3 V.
- **Etapa de potencia:** relé de 5 V (SRD-05VDC-SL-C), transistor NPN PN2222, resistencia
  de base de 1 kΩ, diodo de rueda libre 1N4007 y resistencia de carga de 330 Ω.
- **Simulación:** Wokwi, que modela el ESP32-S3, el DHT22, el módulo de relé y el buzzer,
  pero no la pantalla, el táctil ni el códec de audio de la placa.

## 3. Requisitos

| ID | Requisito | Implementación |
|---|---|---|
| **RF-01** | Monitoreo continuo de temperatura y humedad | DHT11 sobre IO46, lectura cada 2000 ms con validación `isnan` |
| **RF-02** | Detección de sobrecalentamiento sostenido | Umbral 28.0 °C durante 5000 ms continuos |
| **RF-03** | Corte físico *fail-safe* y alarma sonora | Relé en IO45 abre el contacto NC; alarma intermitente por el códec ES8311 |
| **RF-04** | Restablecimiento físico por PIN | Teclado táctil ST7123, PIN `1234`, gracia de 30 s tras el desbloqueo |
| **RNF-01** | Aislamiento estricto de red | Sin Wi-Fi, Bluetooth, HTTP, WebSocket ni MQTT |

Además se impusieron dos restricciones arquitectónicas: **cero `delay()` en `loop()`**
(todo el control temporal con `millis()`) y **arranque seguro**, fijando `IO45` en `LOW`
antes de cualquier otra instrucción de hardware en `setup()`.

## 4. Diseño e implementación

### 4.1 Arquitectura general

El sistema se organiza en tres capas: percepción (DHT11), decisión (FSM en el ESP32-S3
con su HMI táctil) y actuación (etapa PN2222–relé–contacto NC en serie con la carga). La
Figura 1 resume la arquitectura de hardware y las conexiones entre la placa, el módulo
DHT11, la etapa de potencia y la fuente de 5 V.

![Figura 1. Arquitectura de hardware y conexiones: placa ES3C35P, DHT11 en IO46, etapa PN2222-relé en IO45, fuente de 5 V, carga NC con LED y tierra común.](informe-assets/arquitectura-hardware.png)

### 4.2 Hardware y lista de materiales

| Componente | Cant. | Origen | Función |
|---|---|---|---|
| ESP32-S3 3.5" LCD táctil 320×480 + speaker (ES3C35P) | 1 | Propio | Controlador principal, HMI y alarma sonora |
| Sensor DHT11 módulo KY-015 | 1 | Laboratorio | Medición de temperatura y humedad |
| Relé 5 V SRD-05VDC-SL-C + PN2222 + 1N4007 | 1 | Laboratorio | Corte físico *fail-safe* (COM–NC) |
| Resistencias 1 kΩ (base) y 330 Ω (carga) | 2 | Laboratorio | Polarización del transistor y límite del LED |
| LED rojo (carga) y LED verde (indicador) | 2 | Laboratorio | Simulación visual de la carga |
| Arduino Mega 2560 o módulo MB102 (solo fuente 5 V) | 1 | Laboratorio | Alimentación de la bobina del relé y del borne COM |
| Cable JST 4 pines a Dupont + jumpers | — | Propio / Lab | Conexión de periféricos al puerto IO |

La Figura 2 muestra el prototipo armado sobre la protoboard.

![Figura 2. Prototipo armado en la protoboard: placa ES3C35P, Módulo DHT11, etapa de potencia con relé y carga LED.](informe-assets/prototipo-prototboard.png)

### 4.3 Pinout y consideraciones eléctricas

**Pinout interno de la placa ES3C35P.**

| Subsistema | Controlador / bus | Pines ESP32-S3 |
|---|---|---|
| LCD 320×480 | ST77922 por QSPI (sin pin DC) | CS=10, SCK=12, D0=11, D1=13, D2=14, D3=9, BL=41 (PWM), RST=EN |
| Táctil capacitivo | I²C (0x55) | SDA=IO38, SCL=IO39, INT=47, RST=48 |
| Audio / speaker | Códec ES8311 (0x18) + amplificador FM8002E | I²C: SDA=IO38, SCL=IO39; I²S: MCLK=17, BCLK=18, LRCK=21, DOUT=15, DIN=16, PA_EN=1 (LOW habilita) |

**Pinout externo (puerto JST IO, lógica 3.3 V).**

| Señal | Pin | Conexión | Lógica |
|---|---|---|---|
| `PIN_RELE` | IO45 | 1 kΩ → base PN2222 → relé 5 V (COM–NC) + diodo 1N4007 | `LOW` = seguro (carga encendida vía NC); `HIGH` = corte de emergencia |
| `PIN_DHT` | IO46 | DHT11 KY-015 alimentado a 3.3 V | Lectura cada 2000 ms |
| `SPEAKER` | JST 2 pines | Altavoz integrado | Alarma intermitente no bloqueante por I²S |

**Decisión de pinout.** La especificación técnica inicial proponía usar el puerto JST I²C
(IO38/IO39) para el DHT11 y el relé. Al analizar la placa se comprobó que IO38 e IO39 son
el bus I²C interno compartido por el táctil ST7123 y el códec ES8311: conectar periféricos
externos allí inutilizaría el teclado táctil y el audio. El diseño final utiliza el puerto
JST IO (IO45 e IO46), que la propia documentación de la placa identifica como pines de
expansión libres a 3.3 V.

**Consideraciones de diseño eléctrico.**

- *Pines de strapping:* IO45 es el pin `VDD_SPI` y debe permanecer en `LOW` durante el
  reset para que la flash opere a 3.3 V; el firmware lo fuerza a `LOW` como primera
  instrucción y la base del PN2222 (a través de 1 kΩ) lo mantiene en ese nivel. IO46 es un
  pin de strapping benigno para este diseño.
- *Polarización de base:* con IO45 a 3.3 V, una `V_BE` de saturación de 0.7 V y
  `R_B = 1 kΩ`, la corriente de base es `I_B ≈ (3.3 − 0.7) / 1 kΩ = 2.6 mA`. Con una
  ganancia de saturación de ~100, el transistor admite hasta ~260 mA de colector, muy por
  encima de la corriente típica de la bobina del relé (~70–90 mA), por lo que conmuta
  saturado.
- *Tierra común obligatoria:* la fuente de 5 V del Mega o del MB102 alimenta únicamente la
  bobina del relé y el borne COM de la carga; su `GND` debe estar unido al `GND` del
  ESP32-S3. El ESP32-S3 se alimenta por USB-C a 5 V y regula a 3.3 V.
- *Protección de la carga:* el diodo 1N4007, en paralelo con la bobina, absorbe el pico
  inductivo inverso cuando el transistor se corta.
- *Regla de seguridad:* nunca aplicar 5 V a IO45, IO46 ni al pin de 3.3 V; el DHT11 debe
  alimentarse a 3.3 V (no a los 5 V del Mega) para no inyectar 5 V en IO46.

### 4.4 Firmware

El firmware se organiza en un sketch de Arduino modular con cinco responsabilidades
separadas y un script de flasheo:

| Archivo | Responsabilidad |
|---|---|
| `firmware/watchdog_cadena_frio/watchdog_cadena_frio.ino` | FSM, lectura del DHT11, detección, validación del PIN y trazas serie |
| `firmware/watchdog_cadena_frio/config.h` | Pines, umbrales, tiempos y constantes de seguridad centralizados |
| `firmware/watchdog_cadena_frio/display_ui.cpp/.h` | Driver QSPI ST77922, framebuffer `Arduino_Canvas` y dibujo de las dos vistas |
| `firmware/watchdog_cadena_frio/touch_driver.cpp/.h` | Táctil ST7123 (0x55), debounce de 120 ms, lectura de toque y soltado |
| `firmware/watchdog_cadena_frio/audio_alarm.cpp/.h` | Tono de alarma intermitente por I²S sobre ES8311, no bloqueante |
| `firmware/flash.sh` | Flasheo offline del binario precompilado y apertura del monitor serie |

**Máquina de estados.** La Figura 3 resume la FSM implementada.

![Figura 3. Máquina de estados finitos del watchdog: NORMAL, PRE_ALERTA, ALARMA BLOQUEADA y ventana de gracia de 30 s.](informe-assets/fsm.png)

| Estado / evento | Condición | Acción y resultado |
|---|---|---|
| NORMAL → PRE_ALERTA | T ≥ 28.0 °C | Se registra `inicioSobretemp`; comienza la cuenta de 5000 ms |
| PRE_ALERTA → NORMAL | T < 28.0 °C antes de 5 s | Se reinicia el contador (filtro anti-falsos positivos) |
| PRE_ALERTA → ALARMA BLOQUEADA | 5000 ms continuos sobre el umbral | IO45 = `HIGH` (NC abierto), alarma sonora intermitente, teclado PIN |
| ALARMA BLOQUEADA | T < 28.0 °C | El bloqueo y el corte persisten |
| ALARMA BLOQUEADA → PIN correcto | `1234` + OK | Alarma detenida, IO45 = `LOW`, estado NORMAL con gracia de 30 000 ms |
| Gracia de 30 s | Umbral ignorado durante la ventana | Al cumplirse, la vigilancia se reanuda; si T ≥ 28.0 °C, el ciclo vuelve a empezar |
| Fallo de lectura | `isnan(t)` o `isnan(h)` | No cambia el estado; tras 3 lecturas inválidas consecutivas se muestra aviso de error |

**Interfaz de usuario.** La pantalla se actualiza con un framebuffer en `Arduino_Canvas`
y volcado QSPI (comandos en 1 línea, píxeles por DMA en 4 líneas) para evitar parpadeo.
Solo existen dos vistas: la **Vista Normal** (fondo oscuro, temperatura grande en verde o
ámbar durante el conteo, humedad, umbral visible y estado `ACTIVO – NC`) y la **Vista de
Alerta y Bloqueo** (banner rojo `ALERTA: POSIBLE SABOTAJE`, temperatura crítica, aviso de
corte de emergencia activo y teclado táctil `0–9`, `BORRAR`, `OK` con PIN enmascarado).
Las Figuras 4 y 5 muestran ambas vistas en el prototipo real.

<div class="fig-row">
<figure>
<img src="informe-assets/vista-normal.png" alt="Vista Normal en la pantalla del prototipo">
<figcaption><strong>Figura 4.</strong> Vista Normal en el prototipo real (24.7 °C).</figcaption>
</figure>
<figure>
<img src="informe-assets/vista-alarma.png" alt="Vista de Alerta y Bloqueo en la pantalla del prototipo">
<figcaption><strong>Figura 5.</strong> Vista de Alerta y Bloqueo con teclado táctil (38.9 °C).</figcaption>
</figure>
</div>

**Desbloqueo por PIN.** En estado de alarma se atienden el teclado táctil y un *fallback*
por monitor serie (`1234` + Enter). El táctil exige soltado entre pulsaciones y aplica un
debounce de 120 ms. Un PIN incorrecto muestra el rechazo y limpia el buffer sin modificar
el estado ni el relé. El PIN correcto detiene la alarma, devuelve IO45 a `LOW` y abre la
ventana de gracia de 30 s, pensada para que el sensor enfríe sin re-disparar la alarma.

**Compilación y flasheo.** El proyecto se compila con Arduino CLI y el core
`esp32:esp32:esp32s3` (FQBN `esp32s3:CDCOnBoot=cdc,FlashSize=16M,PartitionScheme=huge_app,PSRAM=opi`).
El binario final se distribuye precompilado en `firmware/build/` y el script
`firmware/flash.sh` lo flashea sin conexión, detecta el puerto Espressif por VID `303a`
para no confundirlo con el Arduino Mega (VID `2341`) y abre el monitor serie a 115200
baudios; con `--rebuild` recompila offline. El procedimiento detallado y la solución de
problemas están en `LAB_RUNBOOK.md`.

### 4.5 Simulación en Wokwi

La simulación reproduce el mismo circuito sobre las piezas disponibles en Wokwi: placa
`board-esp32-s3-devkitc-1`, DHT22 en IO46 (en lugar del DHT11), módulo de relé en IO45
con `transistor: "pnp"` para replicar la lógica activo-en-`HIGH` del PN2222 real, LED de
carga en el contacto NC y buzzer pasivo en IO1 en lugar del altavoz I²S. El teclado táctil
se sustituye por el monitor serie (PIN `1234` + Enter). El sketch de simulación implementa
la misma FSM no bloqueante con umbral de 28.0 °C y ventana de 5 s. La Figura 6 muestra el
circuito en Wokwi; el proyecto guardado está en
<https://wokwi.com/projects/482960920509855745>.

![Figura 6. Circuito equivalente en Wokwi: ESP32-S3, DHT22 en IO46, relé con lógica PNP en IO45, LED de carga en NC y buzzer pasivo.](informe-assets/wokwi-circuito.png)

## 5. Metodología y validación

### 5.1 Metodología de desarrollo

El desarrollo siguió un ciclo iterativo con verificación temprana en hardware:

1. Análisis de la especificación y **resolución del pinout real** de la placa antes de
   escribir el driver de pantalla; se detectó y corrigió el conflicto del bus I²C interno.
2. Modelado de la FSM y del protocolo de pruebas a partir de los requisitos.
3. Implementación modular del firmware (UI, táctil, audio, FSM) con arranque seguro.
4. Construcción del gemelo de simulación en Wokwi para validar la lógica de seguridad
   antes de cada prueba de laboratorio.
5. Validación en banco con hardware real (placa, sensor, relé y carga), capturando trazas
   por el monitor serie.
6. Preparación de un flasheo offline reproducible (`arduino-cli` + `flash.sh`) para
   eliminar dependencias de red durante la demostración.

### 5.2 Protocolo de pruebas

| # | Prueba | Procedimiento | Resultado esperado | Estado |
|---|---|---|---|---|
| P1 | Arranque seguro | Encender el prototipo | IO45 = `LOW`, LED de carga encendido, UI `ACTIVO – NC` | OK |
| P2 | Rebote térmico | Superar 28.0 °C por menos de 5 s y enfriar | Sin alarma; contador reiniciado | OK |
| P3 | Disparo real | Mantener ≥ 28.0 °C durante 5 s continuos | ALARMA BLOQUEADA, IO45 = `HIGH`, LED apagado, sirena y teclado | OK |
| P4 | Persistencia | Enfriar el sensor en estado de alarma | El bloqueo y el corte continúan | OK |
| P5 | PIN incorrecto | Ingresar `0000` + OK | Rechazo visual y serie; alarma y relé sin cambios | OK |
| P6 | Desbloqueo | Ingresar `1234` + OK | Alarma detenida, IO45 = `LOW`, LED encendido, gracia de 30 s | OK |
| P7 | Fallo de sensor | Provocar 3 lecturas inválidas consecutivas | Aviso sin falso disparo; recuperación automática al volver la lectura | OK |
| P8 | Aislamiento de red | Inspeccionar firmware y binario | Sin Wi-Fi, Bluetooth, HTTP ni MQTT en la aplicación | OK |

### 5.3 Resultados en hardware real

El 9 de diciembre se validó el hardware completo en banco: pantalla QSPI ST77922, táctil
ST7123, audio ES8311, sensor DHT11 y etapa de relé respondieron según lo previsto, y se
aprobaron las pruebas P1–P8. El 16 de diciembre se repitió una captura en vivo desde el
monitor serie durante la demostración, registrando la evolución de temperatura de
23.5 °C a 32.9 °C, la transición `NORMAL → PRE_ALERTA → ALARMA BLOQUEADA`, el evento de
relé (`[FSM] Rele IO45=HIGH (NC abierto, carga cortada)`), el rechazo de un PIN incorrecto
y el desbloqueo con el PIN `1234`, además de eventos de teclado táctil (`[TOUCH]`, con
lectura de dígitos y detección de soltado).

En esa misma jornada se reinstaló el binario final compilado desde la rama `main` con la
mejora de la gracia de 30 s; el flasheo terminó con verificación de hash y la placa
arrancó correctamente con la versión nueva. También se observó que el DHT11 presentó
ráfagas de lecturas inválidas por contacto débil en los jumpers del módulo; el firmware las
trató como fallos de sensor (aviso y recuperación automática, sin falso disparo), lo que
confirmó en la práctica el comportamiento exigido por P7.

### 5.4 Resultados en simulación

En Wokwi se ejecutó el ciclo completo con el DHT22 configurado a 32.0 °C: la traza mostró
`PRE-ALERTA` al superar el umbral, `ESTADO_ALARMA_BLOQUEADA` a los 5 s con el relé en
corte, y el desbloqueo al enviar `1234` por el monitor serie. El anexo B reproduce el
extracto de la traza.

### 5.5 Discusión

- **Conflicto de pinout.** La suposición inicial de usar IO38/IO39 para los periféricos
  externos habría inutilizado el táctil y el audio. La verificación de la documentación de
  la placa antes de cablear evitó un retrabajo mayor y quedó documentada en el repositorio.
- **Polaridad del relé en simulación.** El módulo de relé de Wokwi tiene lógica activo-en-
  `LOW` por defecto, opuesta a la etapa PN2222 activo-en-`HIGH` del prototipo. Fue
  necesario configurar `transistor: "pnp"` en el diagrama para que la simulación
  representara fielmente el estado seguro y el corte.
- **Robustez de las conexiones.** Los conectores Dupont y los pines del módulo KY-015
  resultaron el punto más frágil del montaje; las lecturas inválidas del DHT11 se
  manifestaron como ráfagas intermitentes. El firmware las tolera sin disparar la alarma,
  pero conviene mejorar el contacto (cables cortos soldados o borneras).
- **Reproducibilidad offline.** El flasheo con `flash.sh` y el binario precompilado
  eliminaron la dependencia de Internet en el laboratorio; abrir el puerto serie USB-CDC
  reinicia la placa (comportamiento normal del periférico USB de la ESP32-S3), lo que se
  documentó en el runbook.

## 6. Conclusiones

Se construyó un prototipo funcional de watchdog fuera de banda que cumple los objetivos
planteados: mide temperatura y humedad con su propio sensor, detecta sobrecalentamiento
sostenido con un filtro temporal de 5 s, ejecuta un corte físico *fail-safe* mediante un
relé en configuración NC, mantiene el bloqueo aunque la temperatura descienda y exige un
desbloqueo físico por PIN en la pantalla táctil, sin ninguna superficie de red. Las ocho
pruebas del protocolo (P1–P8) se validaron en hardware real y el ciclo completo se
reprodujo en simulación.

El principal aprendizaje de ingeniería es que la independencia de la vigilancia no es solo
una decisión de software: exige aislamiento de red, una cadena de decisión propia y una
etapa de actuación que falle hacia el estado seguro. El diseño *fail-safe* con reposo
seguro, el arranque forzado del relé y la ausencia total de `delay()` en el bucle
principal hacen que el comportamiento sea determinista incluso ante reinicios, fallos de
sensor o reconexiones.

## 7. Trabajo futuro

1. **Redundancia de sensores** con votación por mayoría para reducir el riesgo de un
   sensor defectuoso o manipulado.
2. **Registro persistente** de eventos en la tarjeta microSD de la placa, manteniendo el
   dispositivo sin red.
3. **Watchdog de hardware externo** y respaldo de energía por batería para cubrir fallos
   de alimentación.
4. **Encapsulado** del prototipo y validación sobre una carga de refrigeración real.
5. **Mejora del cableado** del DHT11 con conexiones soldadas o borneras para eliminar los
   falsos contactos observados.

## 8. Referencias

1. LCDWiki. *3.5inch ESP32-S3 Display (ES3C35P)*. <https://www.lcdwiki.com/3.5inch_ESP32-S3_Display>
2. Espressif Systems. *ESP32-S3 Series Datasheet*. <https://www.espressif.com/sites/default/files/documentation/esp32-s3_datasheet_en.pdf>
3. Espressif Systems. *Arduino-ESP32 Core Documentation*. <https://docs.espressif.com/projects/arduino-esp32/en/latest/>
4. Moon On Our Nation. *Arduino_GFX Library*. <https://github.com/moononournation/Arduino_GFX>
5. Adafruit. *DHT11/DHT22 Sensor Tutorial*. <https://learn.adafruit.com/dht>
6. Wokwi. *Documentation*. <https://docs.wokwi.com>
7. Wokwi. *Relay Module Reference*. <https://docs.wokwi.com/parts/wokwi-relay-module>
8. Equipo del proyecto. *Especificación técnica y guía de armado — Watchdog de Cadena de Frío* (documento de trabajo, `docs/especificacion-tecnica.md`).
9. Equipo del proyecto. *Runbook offline de laboratorio* (`LAB_RUNBOOK.md`).

## Anexo A. Comandos de compilación y flasheo

```bash
# Flashear el binario precompilado y abrir el monitor serie a 115200 baudios
./firmware/flash.sh

# Recompilar offline (arduino-cli + core esp32) y flashear
./firmware/flash.sh --rebuild

# FQBN usado por el script
esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=16M,PartitionScheme=huge_app,PSRAM=opi
```

## Anexo B. Extractos de trazas de validación

**B.1 Simulación Wokwi (DHT22 a 32.0 °C).**

```text
[SENSOR] T=32.0 C  H=55 %  (umbral 28.0 C)
[FSM] PRE-ALERTA: 32.0 C >= 28.0 C; contando 5000 ms
[FSM] >>> ESTADO_ALARMA_BLOQUEADA
[FSM] Rele HIGH: contacto NC abierto, carga cortada
[PIN] Ingresado: ****
[PIN] Correcto: alarma detenida, rele LOW (NC cerrado), sistema NORMAL
```

**B.2 Hardware real (captura serie del 16 de diciembre; el binario final con gracia de 30 s se instaló al cierre de la jornada).**

```text
[SENSOR] T=27.9 C  H=93 % (umbral 28.0 C)
[SENSOR] T=30.4 C  H=99 % (umbral 28.0 C)
[FSM] PRE-ALERTA: 30.4 C >= 28.0 C; contando 5000 ms
[SENSOR] T=32.9 C  H=99 % (umbral 28.0 C)
[FSM] >>> ESTADO_ALARMA_BLOQUEADA
[FSM] Rele IO45=HIGH (NC abierto, carga cortada)
[FSM] Ingrese PIN en pantalla tactil (o 1234 + Enter por Serial)
[TOUCH] x=79 y=230 action=1 digit=1
[PIN] Verificando ****
[PIN] INCORRECTO: corte fisico y alarma permanecen activos
[PIN] Correcto: alarma detenida, rele IO45=LOW (NC cerrado), ESTADO_NORMAL
```

**B.3 Fallo de sensor tolerado (recuperación automática).**

```text
[SENSOR] Lectura invalida (1/3)
[SENSOR] Lectura invalida (2/3)
[SENSOR] Lectura invalida (3/3)
[SENSOR] Lectura DHT11 recuperada
```

## Anexo C. Enlaces y trazabilidad

- Repositorio: <https://github.com/Jrgil20/watchdog-cadena-frio>
- Simulación Wokwi: <https://wokwi.com/projects/482960920509855745>
- Documentos del repositorio: `docs/especificacion-tecnica.md`, `docs/diagrama_protoboard.html`,
  `docs/presentacion/GUION.md`, `LAB_RUNBOOK.md`
- Código fuente: `firmware/watchdog_cadena_frio/` y `wokwi/`

