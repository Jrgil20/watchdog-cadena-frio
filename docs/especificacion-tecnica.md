ESPECIFICACIÓN TÉCNICA DE PROYECTO EMBEBIDO • HANDOFF DE DESARROLLO Watchdog Independiente de Cadena de Frío 

Sistema embebido fuera de banda con corte físico de seguridad (ESP32-S3 3.5" Táctil \+ DHT11 \+ Relé 5V) 

1\. Planteamiento del Problema y Justificación 

En los ciberataques registrados en Europa durante octubre y noviembre de 2026 contra infraestructuras de refrigeración industrial, los atacantes explotaron controladores IoT expuestos a Internet para forzar ciclos de descongelado prolongados (elevando la temperatura interna hasta los 50 °C) mientras silenciaban las alarmas digitales del propio equipo. La pérdida de productos perecederos y suministros médicos demostró un fallo crítico: depender exclusivamente del mismo controlador conectado a la red para operar y vigilar el sistema. 

La solución propuesta implementa un monitor independiente fuera de banda (Watchdog) basado en un ESP32-S3 con pantalla táctil capacitiva de 3.5". El dispositivo vigila la temperatura real de la cámara de forma autónoma, no acepta comandos entrantes por Internet y ejecuta un corte físico de emergencia mediante un relé cuando detecta un sobrecalentamiento sostenido. El restablecimiento exige la presencia física de un técnico para ingresar un PIN en la pantalla táctil. 

Requisitos Funcionales y No Funcionales 

RF-01 (Monitoreo continuo): Leer la temperatura y humedad ambiente cada 2 segundos mediante el sensor DHT11 conectado al pin IO38 . 

RF-02 (Detección de sabotaje): Activar el estado de alerta si la temperatura supera el umbral configurado (por defecto 28.0 °C para demostración en laboratorio) durante un tiempo continuo de 5 segundos. 

RF-03 (Corte físico Fail-Safe): Al dispararse la alerta, accionar el relé en IO39 para abrir el circuito Normalmente Cerrado (NC) de la carga simulada y activar la alarma sonora en el puerto SPEAKER integrado. 

RF-04 (Desbloqueo físico por PIN): Mantener la carga desconectada y la alarma activa hasta que el operador ingrese el PIN correcto ( 1234 ) en el teclado numérico de la pantalla táctil. RNF-01 (Aislamiento de red): El firmware no debe exponer servidores web, APIs de control ni suscripciones MQTT entrantes que permitan desactivar la alarma remotamente. 

2\. Lista de Materiales (BOM) 

El diseño minimiza el cableado aprovechando los componentes disponibles en el kit del laboratorio junto con la placa ESP32-S3 de 3.5" del estudiante. 

Watchdog Independiente de Cadena de Frío — ESP32-S3 3.5" Page 1 of 6

| Componente  | Cant.  | Origen  | Función en el Prototipo |
| :---- | ----- | ----- | :---- |
| ESP32-S3 3.5" LCD Capacitive Touch (320×480) \+ Speaker | 1  | Propio  | Microcontrolador principal, interfaz táctil, lógica de seguridad y alarma sonora integrada. |
| Cable JST 4 pines a Dupont hembra | 1  | Propio  | Conexión sin soldadura desde el puerto I2C ( IO38 , IO39 , GND , 3.3V ). |
| Sensor DHT11  | 1  | Laboratorio  | Medición independiente de temperatura y humedad de la cámara. |
| Relé 5V \+ Transistor PN2222 \+ Diodo 1N4007 | 1 kit  | Laboratorio  | Interruptor físico de corte de emergencia (kill switch en bornes COM-NC) y etapa de potencia. |
| LED Rojo y LED Verde \+  Resistencias (330 Ω, 1 kΩ) | 1 kit  | Laboratorio  | Simulación visual de la carga de refrigeración activa/cortada y resistencia de base. |
| Módulo de alimentación MB102 \+ Adaptador 9V 1A \+ Jumpers | 1 kit  | Laboratorio  | Alimentación dedicada de 5V para la bobina del relé y distribución de tierra común. |

3\. Arquitectura de Hardware y Armado Físico 

La placa ESP32-S3 dispone de tres conectores JST inferiores: UART ( RXD, TXD, GND, 5V ), I2C ( IO38, IO39, GND, 3.3V ) y IO ( IO45, IO46, GND, 3.3V ). Se prioriza el puerto I2C porque IO38 e IO39 son pines seguros que además cuentan con resistencias pull-up de 4.7 kΩ integradas en la PCB, ideales para la línea de datos del DHT11. Al usar el puerto SPEAKER integrado para la alarma acústica, solo se requiere un único cable JST y los pines IO45 / IO46 quedan libres. 

![][image1]Diagrama de conexión física del Watchdog de Cadena de Frío con Speaker integrado 

Figura 1\. Diagrama de armado físico con un único cable JST en el puerto I2C: sensor DHT11 en IO38, relé 5V en IO39 con carga en COM-NC, altavoz en el puerto SPEAKER integrado y fuente MB102 con tierra común. 

| Componente | Pin del  Módulo | Pin ESP32-S3  | Alimentación / Notas |
| :---- | :---- | ----- | :---- |
| Sensor DHT11  | DATA  | IO38 (Puerto I2C) | VCC a 3.3V del puerto I2C; GND a tierra común. |
| Relé 5V  | IN (o base  PN2222) | IO39 (Puerto I2C) | VCC a 5V del módulo MB102; GND a tierra común. |
| Altavoz /  Speaker | Conector JST  2 pines | Puerto  SPEAKER | Conectado directamente al amplificador de audio integrado en la placa. |
| Carga (LED \+  330 Ω) | Ánodo /  Cátodo | Bornes COM y NC | Alimentado desde 5V del MB102 a través de COM → NC para operar encendido por defecto. |

Watchdog Independiente de Cadena de Frío — ESP32-S3 3.5" Page 2 of 6  
ADVERTENCIA DE SEGURIDAD ELÉCTRICA: El ESP32-S3 opera estrictamente a 3.3V. Nunca conecte la línea de 5V del módulo MB102 a los pines 3.3V , IO38 , IO39 , IO45 o IO46 . Es obligatorio unir el riel GND de la protoboard (MB102) con el pin GND del ESP32-S3 para compartir referencia de tierra. 

![][image2]Vista posterior del ESP32-S3 3.5 pulgadas 

Figura 2\. Placa real ESP32-S3 3.5" (vista posterior) con conectores JST inferiores y cable adaptador a Dupont.   
![][image3]Detalle del conector I2C IO38 e IO39 

Figura 3\. Detalle del conector I2C: SDA (IO38) , SCL (IO39) , GND y 3.3V con resistencias pull up 472 (4.7 kΩ). 

4\. Diseño de la Interfaz de Usuario (UI/UX) 

La pantalla táctil de 320×480 píxeles se organiza en dos vistas mutuamente excluyentes controladas por una máquina de estados finitos: 

Vista Normal (Operación Segura): Fondo oscuro de alto contraste, lectura grande de temperatura y humedad, indicador de umbral de alerta (ajustable o fijo en 28.0 °C para pruebas) y estado del relé ( ACTIVO \- NC ). 

Vista de Alerta y Bloqueo: Banner superior rojo ( ALERTA: POSIBLE SABOTAJE ), temperatura crítica en rojo, aviso de corte de emergencia activo y teclado numérico táctil ( 0–9 , BORRAR , OK ) para introducir el PIN de desbloqueo físico. 

![][image4]Diseño de interfaz táctil Normal vs Alerta de Sabotaje 

Figura 4\. Maqueta de referencia para la interfaz gráfica en la pantalla de 3.5" (320×480): estado normal a la izquierda y pantalla de bloqueo con teclado PIN a la derecha. 

5\. Configuración de Flasheo (Arduino IDE) 

Para compilar y cargar el firmware correctamente en el ESP32-S3 3.5" sin errores de pantalla blanca ni reinicios, configure el entorno con los siguientes parámetros: 

| Parámetro en Arduino IDE  | Valor Recomendado |
| :---- | :---- |
| Gestor de placas  | esp32 por Espressif Systems (versión 3.x o 2.0.17) |
| Placa (Board)  | ESP32S3 Dev Module |
| USB CDC On Boot  | Enabled (necesario para ver el Monitor Serie por USB-C) |
| Flash Size / Partition Scheme  | 16MB (128Mb) / Huge APP (3MB No OTA) |
| PSRAM  | OPI PSRAM (o QSPI PSRAM según revisión exacta del módulo) |

Watchdog Independiente de Cadena de Frío — ESP32-S3 3.5" Page 3 of 6

| Parámetro en  Arduino IDE | Valor Recomendado |
| :---- | :---- |
| Librerías  requeridas | DHT sensor library (Adafruit), Adafruit Unified Sensor , y driver gráfico Arduino\_GFX o LovyanGFX (pantalla ST7796 / ILI9488 \+ táctil capacitivo FT6236 / GT911). |

6\. Código Base del Firmware (Lógica Core \+ Interfaz) 

El siguiente código implementa la máquina de estados completa (lectura de sensor, temporizador anti-falsos positivos, disparo del relé/buzzer y validación del PIN). Las llamadas de dibujo y lectura táctil están encapsuladas en funciones claras para que cualquier agente o desarrollador pueda vincularlas rápidamente a la configuración exacta de pines internos de la pantalla ( LovyanGFX o TFT\_eSPI ). 

Watchdog Independiente de Cadena de Frío — ESP32-S3 3.5" Page 4 of 6  
\#include \<Arduino.h\> 

\#include \<DHT.h\> 

// \--- DEFINICIÓN DE PINES EXTERNOS (ÚNICO CABLE JST EN PUERTO I2C) \--- \#define PIN\_DHT 38 // Puerto I2C (SDA) con pull-up integrado \#define PIN\_RELE 39 // Puerto I2C (SCL) \-\> Señal IN del Relé 5V \#define DHTTYPE DHT11 

// \--- PARÁMETROS DE SEGURIDAD (AJUSTABLES PARA DEMO) \--- 

const float UMBRAL\_TEMP\_C \= 28.0; // Temperatura de disparo en laboratorio const unsigned long TIEMPO\_ANOMALIA\_MS \= 5000; // 5 seg continuos sobre umbral const String PIN\_CORRECTO \= "1234"; // PIN físico de restablecimiento 

// \--- ESTADOS DEL SISTEMA \--- 

enum EstadoSistema { ESTADO\_NORMAL, ESTADO\_ALARMA\_BLOQUEADA }; 

EstadoSistema estadoActual \= ESTADO\_NORMAL; 

DHT dht(PIN\_DHT, DHTTYPE); 

float tempActual \= 0.0; 

float humActual \= 0.0; 

unsigned long ultimaLectura \= 0; 

unsigned long inicioSobretemp \= 0; 

bool enSobretemp \= false; 

String pinIngresado \= ""; 

// Prototipos de interfaz y audio (vincular a LovyanGFX / driver I2S del SPEAKER) void dibujarPantallaNormal(float temp, float hum); 

void dibujarPantallaAlarma(float temp, const String& pinMask); 

void leerTecladoTactil(); 

void iniciarAlarmaSonora(); 

void detenerAlarmaSonora(); 

void setup() { 

Serial.begin(115200); 

dht.begin(); 

pinMode(PIN\_RELE, OUTPUT); 

// Estado inicial seguro: relé desenergizado (carga encendida vía NC) digitalWrite(PIN\_RELE, LOW); 

// TODO: Inicializar pantalla 320x480, táctil capacitivo y audio I2S (SPEAKER) Serial.println("Watchdog de Cadena de Frio iniciado.");   
} 

void loop() { 

unsigned long ahora \= millis(); 

// 1\. Lectura periódica del sensor DHT11 cada 2 segundos 

if (ahora \- ultimaLectura \>= 2000\) { 

ultimaLectura \= ahora; 

float t \= dht.readTemperature(); 

float h \= dht.readHumidity(); 

Watchdog Independiente de Cadena de Frío — ESP32-S3 3.5" Page 5 of 6  
7\. Protocolo de Demostración y Handoff para Otro Agente Guion de Prueba en Vivo (Evaluación)   
1\. Encender el prototipo: la pantalla muestra la temperatura ambiente (\~22–25 °C) en verde y el LED rojo (carga conectada en COM-NC ) permanece encendido. 

2\. Simular ataque de descongelado: acercar los dedos o una fuente de calor suave al sensor DHT11 hasta superar los 28.0 °C durante 5 segundos. 

3\. Verificar respuesta autónoma: la pantalla cambia a rojo, el speaker integrado emite la alarma sonora y el relé hace clic apagando el LED rojo. 

4\. Verificar bloqueo físico: aunque el sensor vuelva a enfriarse, el sistema sigue bloqueado hasta ingresar 1234 \+ OK en el teclado táctil. 

Resumen de Contexto para Agente de Desarrollo 

Si compartes este documento con otro agente para completar el driver gráfico o agregar funciones, indícale lo siguiente: «El hardware es un ESP32-S3 con pantalla LCD 3.5" 320×480 táctil capacitiva y puerto SPEAKER integrado. Los pines externos ya están definidos usando un único cable JST en 

el puerto I2C: DHT11 en IO38 y Relé 5V en IO39 (lógica activa en HIGH abriendo contacto NC), dejando IO45/IO46 libres. Mantén la arquitectura fuera de banda sin comandos entrantes por red y completa únicamente las funciones dibujarPantallaNormal , dibujarPantallaAlarma , 

leerTecladoTactil y el tono de alerta en el puerto SPEAKER usando LovyanGFX o Arduino\_GFX respetando la Figura 4.» 

Watchdog Independiente de Cadena de Frío — ESP32-S3 3.5" Page 6 of 6

[image1]: <data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAYAAAAf8/9hAAACCklEQVR4Xq3O3U+SYRgG8OcfcKPWOuCk2RHHHbQ66aA8aLTWYV+jj9VRtLa22pp9rMba6yzLhFDQQPJF0IQiC8f8eJFlYM5SRDN0gQIJRopKE1+pq/d5yjKa60Dv7Xfy3Luu5yY8z8Pd5vkvm90OpVJ5VaFQbKJkMhlh02izY3ruGxIz+TVNzS6j1e2BIAhQq9Umqrh4+1a5XL4BBby1EePJPAajS8zYJxFfc9+R+LL8+214MgeHy4NoNIp0Os1wHPdmizTE8phHeCqPiWmRWT20hBr4uAh3Rw9sTU9g/6WpuQUmkxmk3tLALoinxX+8j+WYvrGsdMUiIqkl6ZOfUpk8LFJ2/QUmswUjcRGvR7Nr8ksCH7LoDf8xmhBBs6S2ziy1i3g1vLDKPHyhWXhDnxlfKFOwX0AwmgsEhuJFxGB8hJBU0B2cYzoGUmjwd6Ks6x5ud3HMfa8Rzr53EAZn4BuaN1Ltgcjml529ZP0F1TW1CE6IaOufZCoEA864DuKwYxeOOHczx5x7cK71KHRe62VvKFlEOV50E51O7yIP9Qb4x5O41a5hVkIFwpKSk0/3E22PYQfVH8nEaJZUaqtQHahjv1AFQYFS2fbtPFt/iJxoLjl++tmBGGV9+xyVOu0GFHBlHG4+uI4rFRf/ckF/qkVl37uNOl+jIje4a6Wldy6lV/aaKg3K75bjB8Zv8w/1b0MzAAAAAElFTkSuQmCC>

[image2]: <data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAYAAAAf8/9hAAACCklEQVR4Xq3O3U+SYRgG8OcfcKPWOuCk2RHHHbQ66aA8aLTWYV+jj9VRtLa22pp9rMba6yzLhFDQQPJF0IQiC8f8eJFlYM5SRDN0gQIJRopKE1+pq/d5yjKa60Dv7Xfy3Luu5yY8z8Pd5vkvm90OpVJ5VaFQbKJkMhlh02izY3ruGxIz+TVNzS6j1e2BIAhQq9Umqrh4+1a5XL4BBby1EePJPAajS8zYJxFfc9+R+LL8+214MgeHy4NoNIp0Os1wHPdmizTE8phHeCqPiWmRWT20hBr4uAh3Rw9sTU9g/6WpuQUmkxmk3tLALoinxX+8j+WYvrGsdMUiIqkl6ZOfUpk8LFJ2/QUmswUjcRGvR7Nr8ksCH7LoDf8xmhBBs6S2ziy1i3g1vLDKPHyhWXhDnxlfKFOwX0AwmgsEhuJFxGB8hJBU0B2cYzoGUmjwd6Ks6x5ud3HMfa8Rzr53EAZn4BuaN1Ltgcjml529ZP0F1TW1CE6IaOufZCoEA864DuKwYxeOOHczx5x7cK71KHRe62VvKFlEOV50E51O7yIP9Qb4x5O41a5hVkIFwpKSk0/3E22PYQfVH8nEaJZUaqtQHahjv1AFQYFS2fbtPFt/iJxoLjl++tmBGGV9+xyVOu0GFHBlHG4+uI4rFRf/ckF/qkVl37uNOl+jIje4a6Wldy6lV/aaKg3K75bjB8Zv8w/1b0MzAAAAAElFTkSuQmCC>

[image3]: <data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAYAAAAf8/9hAAACCklEQVR4Xq3O3U+SYRgG8OcfcKPWOuCk2RHHHbQ66aA8aLTWYV+jj9VRtLa22pp9rMba6yzLhFDQQPJF0IQiC8f8eJFlYM5SRDN0gQIJRopKE1+pq/d5yjKa60Dv7Xfy3Luu5yY8z8Pd5vkvm90OpVJ5VaFQbKJkMhlh02izY3ruGxIz+TVNzS6j1e2BIAhQq9Umqrh4+1a5XL4BBby1EePJPAajS8zYJxFfc9+R+LL8+214MgeHy4NoNIp0Os1wHPdmizTE8phHeCqPiWmRWT20hBr4uAh3Rw9sTU9g/6WpuQUmkxmk3tLALoinxX+8j+WYvrGsdMUiIqkl6ZOfUpk8LFJ2/QUmswUjcRGvR7Nr8ksCH7LoDf8xmhBBs6S2ziy1i3g1vLDKPHyhWXhDnxlfKFOwX0AwmgsEhuJFxGB8hJBU0B2cYzoGUmjwd6Ks6x5ud3HMfa8Rzr53EAZn4BuaN1Ltgcjml529ZP0F1TW1CE6IaOufZCoEA864DuKwYxeOOHczx5x7cK71KHRe62VvKFlEOV50E51O7yIP9Qb4x5O41a5hVkIFwpKSk0/3E22PYQfVH8nEaJZUaqtQHahjv1AFQYFS2fbtPFt/iJxoLjl++tmBGGV9+xyVOu0GFHBlHG4+uI4rFRf/ckF/qkVl37uNOl+jIje4a6Wldy6lV/aaKg3K75bjB8Zv8w/1b0MzAAAAAElFTkSuQmCC>

[image4]: <data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAYAAAAf8/9hAAACCklEQVR4Xq3O3U+SYRgG8OcfcKPWOuCk2RHHHbQ66aA8aLTWYV+jj9VRtLa22pp9rMba6yzLhFDQQPJF0IQiC8f8eJFlYM5SRDN0gQIJRopKE1+pq/d5yjKa60Dv7Xfy3Luu5yY8z8Pd5vkvm90OpVJ5VaFQbKJkMhlh02izY3ruGxIz+TVNzS6j1e2BIAhQq9Umqrh4+1a5XL4BBby1EePJPAajS8zYJxFfc9+R+LL8+214MgeHy4NoNIp0Os1wHPdmizTE8phHeCqPiWmRWT20hBr4uAh3Rw9sTU9g/6WpuQUmkxmk3tLALoinxX+8j+WYvrGsdMUiIqkl6ZOfUpk8LFJ2/QUmswUjcRGvR7Nr8ksCH7LoDf8xmhBBs6S2ziy1i3g1vLDKPHyhWXhDnxlfKFOwX0AwmgsEhuJFxGB8hJBU0B2cYzoGUmjwd6Ks6x5ud3HMfa8Rzr53EAZn4BuaN1Ltgcjml529ZP0F1TW1CE6IaOufZCoEA864DuKwYxeOOHczx5x7cK71KHRe62VvKFlEOV50E51O7yIP9Qb4x5O41a5hVkIFwpKSk0/3E22PYQfVH8nEaJZUaqtQHahjv1AFQYFS2fbtPFt/iJxoLjl++tmBGGV9+xyVOu0GFHBlHG4+uI4rFRf/ckF/qkVl37uNOl+jIje4a6Wldy6lV/aaKg3K75bjB8Zv8w/1b0MzAAAAAElFTkSuQmCC>