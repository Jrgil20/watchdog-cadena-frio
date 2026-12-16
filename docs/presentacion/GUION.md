# Guion Dialogado — Watchdog Independiente de Cadena de Frío

**Reparto:** **A = Gabriel Castellano** · **B = Jesús Gil**[cite: 1]  
**Duración objetivo:** 14:25 (límite 15:00)

---

### 1 · Portada — 0:20 · A · [0:00 → 0:20]
**Gabriel (A):**  
"Buenos días a todos. Mi nombre es Gabriel Castellano y junto a mi compañero Jesús Gil les vamos a presentar nuestro proyecto final para Arquitectura del Computador Aplicada: el *Watchdog Independiente de Cadena de Frío*[cite: 1]. En una frase, lo que construimos es un vigilante autónomo para cámaras frigoríficas: mide la temperatura por su cuenta y corta la carga con un relé físico, completamente fuera de la red[cite: 1]."

---

### 2 · El problema — 0:50 · A · [0:20 → 1:10]
**Gabriel (A):**  
"¿De dónde nace esta idea? Entre octubre y noviembre de 2026, en Europa, varios atacantes lograron entrar a controladores IoT de refrigeración que estaban expuestos a Internet[cite: 2]. Una vez adentro, no apagaron el equipo de golpe: forzaron ciclos de descongelado prolongados hasta llevar las cámaras a unos 50 grados sostenidos, haciendo pasar el ataque como una anomalía térmica normal[cite: 2].  
Pero lo realmente grave no fue solo perder el frío; fue que el mismo equipo que controlaba la refrigeración era el encargado de avisar si algo salía mal[cite: 2]. Así que los atacantes silenciaron las alarmas y el daño quedó invisible, arruinando perecederos y suministros médicos[cite: 2]. La lección de diseño es clara: si vigilar y operar viven en el mismo equipo, quien controla a uno, controla a los dos[cite: 2]."

---

### 3 · La propuesta — 0:45 · A · [1:10 → 1:55]
**Gabriel (A):**  
"Nuestra propuesta es poner un testigo que no le crea al controlador principal[cite: 3]. Es un segundo equipo, totalmente aislado, que funciona en tres verbos:  
Primero, **percibe** con su propio sensor DHT11 a 3.3 voltios dentro de la cámara[cite: 3]. Nadie lo configura desde afuera[cite: 3].  
Segundo, **decide** con su propia máquina de estados: si detecta 28 grados sostenidos durante 5 segundos, actúa[cite: 3]. Sin red, sin nube, sin comandos entrantes[cite: 3].  
Y tercero, **corta** mediante un contacto físico normalmente cerrado en serie con la carga[cite: 3]. Con esto, apagar la alarma ya no es mandar un comando remoto: es tener que agarrar un destornillador[cite: 3]. Y para volver atrás, alguien tiene que estar ahí físicamente y tocar la pantalla para meter el PIN 1234[cite: 3]. Ahora Jesús les explica los requisitos y el hardware."

---

### 4 · Requisitos — 0:40 · B · [1:55 → 2:35]
**Jesús (B):**  
"Gracias, Gabriel. Para aterrizar esa propuesta definimos cuatro requisitos funcionales y uno no funcional clave[cite: 4].  
En lo funcional: el sistema mide temperatura y humedad cada 2 segundos; detecta sobrecalentamiento si supera los 28 grados por 5 segundos continuos; responde abriendo el contacto NC del relé y disparando una alarma sonora; y solo se restablece con el PIN 1234 en la pantalla táctil, dando 30 segundos de gracia[cite: 4].  
El requisito no funcional más estricto es el aislamiento: el binario compilado no incluye Wi-Fi, Bluetooth, HTTP ni MQTT[cite: 4]. Además, nos impusimos dos reglas de arquitectura: cero `delay()` en el `loop()` para no bloquear el sistema, y forzar el relé a `LOW` en el arranque antes que cualquier otra cosa[cite: 4]."

---

### 5 · La placa — 0:50 · B · [2:35 → 3:25]
**Jesús (B):**  
"El cerebro del proyecto es esta placa que ven encendida en la foto: una Hoseyond ES3C35P, basada en un ESP32-S3 con 16 megas de flash y 8 de PSRAM[cite: 5, 6].  
Ya trae integrada una pantalla IPS de 320 por 480 conectada por QSPI, un panel táctil capacitivo por I²C y un códec de audio ES8311 con su amplificador[cite: 5].  
¿Por qué elegimos esta placa y no un Arduino clásico con una pantalla aparte? Porque aquí la interfaz gráfica, el audio de alarma y la lógica de control viven en el mismo chip, sin necesitar una PC al lado y sin cableados que saturen un bus compartido[cite: 5]."

---

### 6 · Lista de materiales — 0:40 · B · [3:25 → 4:05]
**Jesús (B):**  
"El resto de los materiales son seis piezas puntuales, nada de relleno[cite: 6].  
La placa es el cerebro y la cara del sistema[cite: 6]. El sentido es un sensor DHT11 módulo KY-015[cite: 6]. La mano que ejecuta el corte es un relé de 5 voltios manejado por un transistor PN2222, un diodo 1N4007 de protección y dos resistencias: una de 1 kiloohmio y otra de 330 ohmios[cite: 6].  
Como testigos usamos un LED rojo que simula la carga de refrigeración y uno verde[cite: 6]. Para la energía, una fuente de 5 voltios —puede ser un Arduino Mega o un módulo MB102— que alimenta solo la bobina y el común del relé, siempre compartiendo tierra común[cite: 6]. Todo conectado con un cable JST de 4 pines a Dupont, sin necesidad de soldar[cite: 6]."

---

### 7 · Pinout — 0:55 · B · [4:05 → 5:00]
**Jesús (B):**  
"Aquí hay un detalle técnico importante en el pinout[cite: 7]. La placa tiene dos puertos JST, pero el puerto I²C —pines IO38 y IO39— **no lo tocamos**[cite: 7]. Ese es el bus interno que comparten el táctil y el códec de audio; colgar cualquier cosa ahí rompe la pantalla o nos deja sin sonido[cite: 7].  
Por eso usamos el puerto JST de expansión IO, que nos da los pines IO45 y IO46 libres a 3.3 voltios[cite: 7].  
El IO46 va al DHT11; es un pin de *strapping* benigno, así que no da problemas al arrancar[cite: 7]. El IO45 va al relé: como es el pin `VDD_SPI`, necesita estar en cero durante el reset, y por eso el firmware lo fuerza a `LOW` en la primera línea[cite: 7]. Como dato, la especificación original decía usar IO38 y IO39, pero lo corregimos al analizar el bus del táctil antes de cablear[cite: 7]."

---

### 8 · Conexiones I — 0:45 · B · [5:00 → 5:45]
**Jesús (B):**  
"Veamos el cableado en orden, empezando por la placa, el sensor y la etapa de potencia[cite: 8].  
Del puerto JST IO sacamos el pin 1 de 3.3 voltios al VCC del DHT11, el pin 3 que es IO46 a la señal de datos, y el pin 2 que es GND sale por este cable verde: nuestra única referencia de tierra[cite: 8].  
Para manejar el relé, el pin IO45 pasa por una resistencia de 1 kiloohmio hacia la base del transistor PN2222, que es la pata central[cite: 8]. El emisor, a la izquierda, va directo a la tierra común[cite: 8]. Y el colector, a la derecha, se conecta a la bobina 2 del relé y al ánodo del diodo 1N4007, el lado negro[cite: 8]. El cátodo, el de la franja plateada, sube a la bobina 1 y a los 5 voltios[cite: 8]."

---

### 9 · Conexiones II — 0:45 · B · [5:45 → 6:30]
**Jesús (B):**  
"En la segunda mitad tenemos la fuente, el relé y la carga[cite: 9].  
El riel de 5 voltios alimenta tanto la bobina 1 como el borne común del relé[cite: 9]. De la salida normalmente cerrada, NC, pasamos por una resistencia de 330 ohmios al LED rojo y de ahí a tierra[cite: 9]. El contacto normalmente abierto queda libre[cite: 9].  
La fuente de 5 voltios —ya sea el Mega 2560 usado solo como fuente o el módulo MB102— alimenta únicamente esta etapa[cite: 9]. Dos reglas de oro aquí: primero, el cable verde une obligatoriamente la tierra de la placa con la tierra de la protoboard; sin esa tierra común, el relé conmutaría solo. Y segundo, jamás meter 5 voltios en IO45, IO46 ni en el pin de 3.3 voltios, porque quemaríamos la ESP32-S3."

---

### 10 · Conexiones III · el circuito en Wokwi — 0:35 · B · [6:30 → 7:05]
**Jesús (B):**  
"Y este es exactamente el mismo circuito armado en el simulador Wokwi[cite: 10].  
Mantenemos los mismos GPIO de la placa real: IO46 para el sensor e IO45 para el relé, así que el firmware corre igual[cite: 10]. Lo único que cambian son las piezas, porque Wokwi no tiene la pantalla CYD: un DHT22 hace las veces del DHT11, el módulo de relé usa un transistor PNP para replicar la lógica del PN2222, y un buzzer reemplaza al altavoz I²S[cite: 10]. Aquí arriba ven el LED rojo como carga en NC, y el ingreso del PIN se hace por el monitor serie[cite: 10, 16]."

---

### 11 · Fail-safe — 0:50 · B · [7:05 → 7:55]
**Jesús (B):**  
"Antes de pasar al código, quiero detenerme un segundo en el argumento principal de ingeniería: el diseño *fail-safe*, o a prueba de fallos[cite: 11].  
En nuestro sistema, **reposo es igual a estado seguro**[cite: 11]. Cuando IO45 está en `LOW`, la bobina está apagada, el contacto NC permanece cerrado, la cámara enfría y el LED está encendido[cite: 11].  
Cuando hay alarma, IO45 pasa a `HIGH`, la bobina se energiza, el contacto NC se abre, se escucha el clic y el LED se apaga[cite: 11].  
¿Por qué hacerlo así? Porque si el firmware se cuelga, la placa se resetea o falla el sensor, el sistema se queda en estado seguro y no apaga la cámara por error[cite: 11]. Además, el diodo 1N4007 en paralelo con la bobina actúa como rueda libre para absorber el pico inductivo al desconectar[cite: 11]. Con el hardware claro, te devuelvo la palabra, Gabriel, para ver el firmware."

---

### 12 · Firmware · módulos — 0:35 · A · [7:55 → 8:30]
**Gabriel (A):**  
"Perfecto, Jesús. Del lado del software organizamos el proyecto bajo una idea simple: un solo sketch, cinco responsabilidades bien separadas[cite: 12].  
`watchdog_cadena_frio.ino` lleva la máquina de estados y la validación del PIN[cite: 12]. `config.h` centraliza pines, umbrales y tiempos[cite: 12]. `display_ui` maneja la pantalla QSPI con un framebuffer en `Arduino_Canvas` y dibuja las dos vistas[cite: 12]. `touch_driver` lee el táctil con un *debounce* de 120 milisegundos[cite: 12]. `audio_alarm` genera el tono por I²S sin bloquear[cite: 12]. Y tenemos un script `flash.sh` para flashear offline y abrir el monitor serie[cite: 12]. Así, el módulo que lee el sensor nunca se mete a dibujar la pantalla."

---

### 13 · FSM — 0:55 · A · [8:30 → 9:25]
**Gabriel (A):**  
"La lógica central es esta máquina de tres estados[cite: 13].  
Arrancamos en **NORMAL**, vigilando cada 2 segundos[cite: 13]. Si la temperatura llega o supera los 28 grados, pasamos a **PRE_ALERTA** y empieza una cuenta de 5 segundos[cite: 13]. Si la temperatura baja antes de esos 5 segundos, volvemos a NORMAL y se reinicia el contador: así filtramos falsos positivos, como alguien abriendo la puerta de la cámara[cite: 13].  
Si pasan los 5 segundos continuos, entramos en **ALARMA BLOQUEADA**: se abre el relé, suena la sirena y sale el teclado[cite: 13]. Y ojo: aunque la temperatura baje después, el bloqueo persiste; la única salida es ingresar el PIN 1234 y pulsar OK, lo que abre una ventana de 30 segundos de gracia[cite: 13].  
Si el sensor devuelve un error `isnan`, no cambia de estado; tras 3 lecturas inválidas seguidas avisa en pantalla sin disparar falsamente[cite: 13]. Y todo corre con `millis()`, sin un solo `delay()` en el `loop()`[cite: 13]."

---

### 14 · UI táctil — 0:35 · A · [9:25 → 10:00]
**Gabriel (A):**  
"La interfaz táctil tiene solo dos vistas, diseñadas para leerse de un vistazo[cite: 14].  
A la izquierda ven la foto real de la **vista normal**, marcando 24.7 grados: temperatura en grande, humedad, umbral y el estado `ACTIVO – NC` en verde[cite: 14].  
A la derecha, la **vista de alarma** a 30.9 grados: banner rojo de *POSIBLE SABOTAJE*, aviso de corte activo y el teclado numérico con el PIN enmascarado[cite: 14]. Como detalle de optimización, el framebuffer solo se redibuja cuando cambia un estado o un valor, evitando parpadeos[cite: 14]."

---

### 15 · Demo en vivo — 2:30 · A · [10:00 → 12:30]
**Gabriel (A):**  
*(Nota: prototipo encendido y estable en ambiente; link de Wokwi listo por si acaso).*  
1. **Arranque seguro (10 s):** "Vamos a verlo funcionar. Aquí tenemos el arranque seguro: LED rojo encendido simulando la cámara enfriando, pantalla en verde y estado `ACTIVO – NC`[cite: 15]."  
2. **Rebote térmico (25 s):** "Primera prueba: rebote térmico. Acerco calor al sensor por menos de 5 segundos y lo retiro[cite: 15]. Como ven, no dispara la alarma; el filtro anti-falsos-positivos hace su trabajo[cite: 15]."  
3. **Disparo (35 s):** "Ahora sí, calor sostenido por encima de 28 grados[cite: 15]. Contamos cinco segundos... ¡ahí está! Banner rojo, suena la sirena, escucharon el clic del relé y fíjense en el LED rojo: está completamente apagado[cite: 15]."  
4. **Persistencia (20 s):** "Retiro el calor y dejo que el sensor se enfríe[cite: 15]. Podría bajar a 20 grados y el equipo seguiría bloqueado y cortado[cite: 15]."  
5. **PIN incorrecto (15 s):** "Si alguien intenta desbloquearlo sin autorización —marco `0000` y OK— el sistema lo rechaza y nada cambia[cite: 15]."  
6. **Desbloqueo (25 s):** "Ahora metemos el PIN correcto: `1234` y OK[cite: 15]. La sirena se calla, el relé vuelve a cerrar, el LED se enciende y arrancan los 30 segundos de gracia[cite: 15]."  
7. **Cierre de demo (10 s):** "Lo importante de lo que acaban de ver es que ese corte no fue una línea de código: fue un contacto físico que se abrió[cite: 11]."  

*(Si el hardware falla: "Para estos casos tenemos el gemelo en simulación; pasamos a la lámina 16 y corremos exactamente el mismo flujo en Wokwi"[cite: 15].)*

---

### 16 · Entorno de simulación · Wokwi — 0:20 · A · [12:30 → 12:50]
**Gabriel (A):**  
"Por si quieren probarlo después, aquí queda el entorno en Wokwi[cite: 16]. Simula la ESP32-S3, el DHT22 en IO46, el relé con transistor PNP en IO45, el LED rojo en NC y un buzzer pasivo[cite: 16]. Como no simula la pantalla QSPI, el táctil ni el códec I²S, el teclado pasa al monitor serie[cite: 16]. Ahí abajo ven la traza verificada de la corrida de 24 a 30.6 grados y el código QR del proyecto[cite: 16]. Jesús cierra con la validación."

---

### 17 · Validación — 0:40 · B · [12:50 → 13:30]
**Jesús (B):**  
"Para validar el sistema definimos ocho pruebas, de P1 a P8, y todas pasaron[cite: 17]. Las seis primeras son las que Gabriel acaba de mostrarles en vivo: arranque, rebote, disparo, persistencia, PIN incorrecto y desbloqueo[cite: 17].  
Quiero destacar P7 y P8, que son las que más peso tienen en el diseño: P7 valida que ante un fallo del sensor con 3 lecturas inválidas, el equipo avisa sin hacer un falso disparo; y P8 confirma el aislamiento total de red en el binario[cite: 17]. Todo esto se verificó en el hardware real el 9 de diciembre —pantalla, táctil, audio, sensor y relé en banco— y se replicó el ciclo completo en Wokwi[cite: 17]."

---

### 18 · Conclusiones — 0:40 · A · [13:30 → 14:10]
**Gabriel (A):**  
"Para cerrar: cumplimos los tres objetivos centrales[cite: 18]. Logramos un watchdog fuera de banda, con diseño *fail-safe* donde reposo es seguro, y un desbloqueo estrictamente físico[cite: 18].  
También tenemos claras las limitaciones del prototipo: el DHT11 tiene una precisión de más o menos 2 grados, usamos un solo sensor, la carga está simulada con un LED y Wokwi no emula los periféricos de la CYD[cite: 18].  
Como trabajo futuro, el siguiente paso sería añadir redundancia de sensores con votación por mayoría, registro de eventos en la microSD, un watchdog de hardware con respaldo de batería, y encapsularlo para probarlo sobre una carga real[cite: 18]."

---

### 19 · Cierre — 0:15 · A · [14:10 → 14:25]
**Gabriel (A):**  
"Eso es todo de nuestra parte. Muchas gracias por su atención[cite: 19]. En pantalla quedan el repositorio de GitHub y el enlace de Wokwi[cite: 19]. Quedamos atentos a cualquier pregunta que tengan sobre el pinout, el código o el circuito[cite: 19]."
