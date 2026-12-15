# Anything to Braille Translator

**Sistemas Basados en Computador (SBC) · Grado en Ingeniería de Computadores**  
**ETSI Sistemas Informáticos · Universidad Politécnica de Madrid**

## 1. Grupo: SBC26T03

| Miembro | Nombre y apellidos |
| --- | --- |
| 1 | Rafael Iralde Domínguez |
| 2 | Wilfredo Enciso Ruiz |
| 3 | Andrea Estepa Robles |


## 2. Objetivo del proyecto

Desarrollar un sistema capaz de convertir texto en patrones Braille y mostrarlos sobre distintos dispositivos físicos. El proyecto combina:

- Traducción de texto a celdas Braille.
- Visualización mediante seis LEDs, dos servomotores y una pantalla OLED.
- Entrada por consola serie, monitor TCP por Wi-Fi y WebSocket.
- Reconocimiento óptico de caracteres (OCR) en el local de un PC.
- Configuración Wi-Fi mediante punto de acceso y portal cautivo.
- Recepción de frases desde ThingsBoard.
- Actualización OTA del firmware.
- Ahorro de energía mediante light sleep.

El objetivo final es que una persona pueda introducir texto por teclado, enviar una fotografía desde un teléfono o recibir una frase desde la plataforma IoT, y que el ESP32 muestre el resultado en Braille.

## 3. Prototipo final
**Montaje final**

![Fotografía del prototipo final](docs/project-photos/final-prototype-photo.jpg)

**Vista interior del mecanismo**

<img src="docs/project-photos/prototype-interior.jpg" width="300" height="300">

**Vista exterior del mecanismo**

<img src="docs/project-photos/prototype-exterior.jpg" alt="Descripción de la imagen" width="300" height="300">

## 4. Lista de componentes (Bill of materials, BOM)

| Componente / modelo | Fabricante | Ref. fabricante | Cantidad | Función | Proveedor |
| --- | --- | --- | ---: | --- | --- |
| ESP32-C | Espressif Systems | ESP32-C DevKit | 1 | Procesamiento, Wi-Fi, WebSocket, OTA y control de periféricos | Amazon |
| RS PRO Portapilas para 4 pilas 2xAAA, montaje con cable y resorte de bobina | RS PRO | 185-4772 | 1 | Alimentación portátil del prototipo mediante pilas | [RS Components](https://es.rs-online.com/web/p/portapilas/1854772) |
| RS PRO Pila AA recargables NiMH, 1.2 V, 2 Ah — pack de 4 | RS PRO | 905-3788 | 1 | Alimentación de la fuente a pilas | [RS Components](https://es.rs-online.com/web/p/pilas-recargables-aa/9053788) |
| Pmod OLEDrgb | Digilent | C-042 (a42) | 1 | Pantalla OLED para estado, texto e información de red | Petición Componentes HW - España |
| DFRobot 9 g, micro servo de 180°, 1.6 kg·cm | DFRobot | SER0006 | 2 | Movimiento de las ruedas para los puntos 1-3 y 4-6 | [RS Components](https://es.rs-online.com/web/p/kits-de-robots-educativos/2049891) |
| LED de 5 mm | Kingbright | WP7113ID | 6 | Representación de los seis puntos Braille | Amazon |
| Resistencia 3,3 kΩ | Vishay | CFR25J | 6 | Protección de los LEDs | Amazon |
| Protoboard de 830 puntos | Elegoo | MB-102 | 1 | Montaje y conexiones del prototipo | Amazon |
| Cables Dupont macho-macho | Elegoo | Dupont M-M 20 cm | 1 conjunto | Interconexión de componentes | Amazon |
| PC con Python | - | - | 1 | Ejecución del servicio FastAPI, OCR y WebSocket | Uso propio |


## 5. Arquitectura del sistema

### 5.1. Arquitectura lógica
**Arquitectura del firmware**
![Arquitectura del firmware](docs/diagrams/classes/firmware-architecture.png)

**Arquitectura del servicio OCR**
![Arquitectura del servicio OCR](docs/diagrams/classes/ocr-service-architecture.png)

**Arquitectura lógica del sistema**
![Arquitectura lógica del sistema](docs/diagrams/classes/logical-architecture.png)


El sistema se divide en dos aplicaciones conectadas por WebSocket:

- La interfaz web del PC recibe fotografías o texto.
- El servicio OCR reconoce la fotografía y envía el resultado al ESP32.
- El firmware recibe todas las entradas mediante una cola común.
- ThingsBoard puede enviar una frase o una URL de firmware.
- El resultado se presenta en LEDs, servos, OLED y consola.

El firmware se organiza en componentes independientes:

- `braille_core`: tipos básicos, como `BrailleCell`.
- `translator`: traducción de texto a patrones Braille.
- `braille_display`: salida mediante seis LEDs.
- `servo_display`: salida mediante dos servomotores.
- `oled_display`: pantalla SSD1306.
- `wifi_sta`: conexión a una red Wi-Fi.
- `access_point`: punto de acceso, portal cautivo y configuración.
- `storage`: almacenamiento SPIFFS de las credenciales Wi-Fi.
- `ota_handler`: actualización remota del firmware.

El código principal coordina las entradas, la cola de mensajes y la presentación.

### 5.2. Flujo de datos

1. El usuario introduce texto por consola serie, monitor TCP, WebSocket o ThingsBoard.
2. El texto se coloca en una cola común.
3. `BasicBrailleTranslator` transforma el texto en celdas Braille.
4. `BraillePresenter` muestra cada celda durante el intervalo configurado.
5. Los componentes de salida activan LEDs, servos y OLED.
6. El ESP32 responde `BUSY` mientras muestra el texto y `READY` al terminar.

### 5.3. Arquitectura del servicio OCR

El servicio `ocr_service/` se ejecuta en el PC:

- FastAPI recibe fotografías y texto.
- EasyOCR reconoce el texto.
- Pillow prepara y limita las imágenes.
- WebSocket envía el resultado al ESP32.
- mDNS anuncia el servidor en la red local.
- El dispositivo descubre el servidor sin depender de una IP fija.

### 5.4. Parámetros técnicos del firmware

| Parámetro | Valor configurado | Referencia |
| --- | --- | --- |
| ESP-IDF | 5.5.5 | [config.env](a2b/build/config.env) |
| Versión del firmware | 1.0 | [CMakeLists.txt](a2b/CMakeLists.txt) |
| Objetivo / arquitectura | ESP32 / Xtensa | [sdkconfig](a2b/sdkconfig) |
| Lenguaje de firmware | C++ 17 | [CMakeLists.txt](a2b/CMakeLists.txt) |
| Tamaño de flash | 4 MB | [sdkconfig](a2b/sdkconfig) |
| Tabla de particiones | Personalizada (`partitions.csv`) | [sdkconfig](a2b/sdkconfig) |
| Particiones OTA | `ota_0`, `ota_1` (1300 KiB cada una) | [partitions.csv](a2b/partitions.csv) |
| Partición SPIFFS | `storage` (800 KiB) | [partitions.csv](a2b/partitions.csv) |
| Componentes administrados | `espressif/esp_websocket_client`, `espressif/mdns` | [idf_component.yml](a2b/main/idf_component.yml) |
| Canal del punto de acceso Wi-Fi | 1 | [sdkconfig](a2b/sdkconfig) |
| Reintentos máximos de Wi-Fi | 5 | [sdkconfig](a2b/sdkconfig) |
| Máximo de clientes STA en el AP | 4 | [sdkconfig](a2b/sdkconfig) |
| Puerto del monitor remoto | 3333 | [Kconfig.projbuild](a2b/main/Kconfig.projbuild) |
| Tiempo por celda Braille | 2000 ms | [sdkconfig](a2b/sdkconfig) |
| Tiempo antes de light sleep | 30 s | [sdkconfig](a2b/sdkconfig) |
| OLED I²C | SDA GPIO21, SCL GPIO22, RESET desconectado | [sdkconfig](a2b/sdkconfig) |
| Servos | GPIO19 (izquierda), GPIO23 (derecha) | [Kconfig.projbuild](a2b/main/Kconfig.projbuild) |
| Pulso de servo | 500-2126 µs | [sdkconfig](a2b/sdkconfig) |
| OTA | HTTPS únicamente; versión comparada antes de descargar | [sdkconfig](a2b/sdkconfig), [CMakeLists.txt](a2b/CMakeLists.txt) |

## 6. Diseño electrónico y conexiones

### 6.1. Circuito esquemático

![Circuito electrónico del proyecto realizado con Cirkit Designer IDE](docs/project-photos/sbc-a2b-project.png)

**Herramienta:** Cirkit Designer IDE


### 6.2. Pinout de conexiones

| Pin ESP32 | Componente(s) | Pin periférico | Señal / función |
| --- | --- | --- | --- |
| GPIO25 | LED Braille | Punto 1 | Salida activa a nivel alto mediante resistencia de 3,3 kΩ |
| GPIO26 | LED Braille | Punto 2 | Salida activa a nivel alto mediante resistencia de 3,3 kΩ |
| GPIO27 | LED Braille | Punto 3 | Salida activa a nivel alto mediante resistencia de 3,3 kΩ |
| GPIO16 | LED Braille | Punto 4 | Salida activa a nivel alto mediante resistencia de 3,3 kΩ |
| GPIO17 | LED Braille | Punto 5 | Salida activa a nivel alto mediante resistencia de 3,3 kΩ |
| GPIO18 | LED Braille | Punto 6 | Salida activa a nivel alto mediante resistencia de 3,3 kΩ |
| GPIO19 | Servo izquierdo | Señal PWM | Puntos 1-2-3 |
| GPIO23 | Servo derecho | Señal PWM | Puntos 4-5-6 |
| GPIO21 | OLED SSD1306 | SDA | Datos I²C |
| GPIO22 | OLED SSD1306 | SCL | Reloj I²C |
| 3V3 | OLED SSD1306 | VCC | Alimentación de la pantalla |
| GND | OLED SSD1306 y ESP32 | GND | Masa común |
| 5 V | Servomotores | VCC | Alimentación externa de los servos |
| GND | Servomotores y ESP32 | GND | Masa común de la alimentación externa |

Los pines pueden cambiarse desde `idf.py menuconfig`, en **Anything to Braille**. Los GPIO 16 y 17 pueden estar reservados por PSRAM en módulos WROVER; en ese caso deben seleccionarse otros pines.

Cada punto del display LED se activa con una salida GPIO a nivel alto mediante una resistencia de **3,3 kΩ**.

El display mecánico utiliza dos servomotores:

| Columna | GPIO por defecto |
| --- | ---: |
| Izquierda: puntos 1-2-3 | 19 |
| Derecha: puntos 4-5-6 | 23 |

Cada columna utiliza ocho posiciones, correspondientes a las combinaciones de tres puntos:

- Punto superior: valor 1.
- Punto central: valor 2.
- Punto inferior: valor 4.
- Sector 0: ningún punto.
- Sector 7: los tres puntos.

Los sectores están separados 22°; el sector 4 (88°) tiene una marca de calibración. La rueda derecha está montada al revés y se mueve en sentido contrario.

La pantalla OLED SSD1306 usa I²C:

| Señal | GPIO por defecto |
| --- | ---: |
| SDA | 21 |
| SCL | 22 |


## 7. Modelado 3D
**Modelado engranajes braille**

<img src="docs/project-photos/3D-model-braille-gears.jpg" width="300">

**Modelado caja braille**

<img src="docs/project-photos/3D-model-braille-box.jpg" width="300">

## 8. Casos de uso y vídeos demostrativos

**Vídeo**
https://github.com/AndreaEstepa/anything-to-braille-translator/tree/main/docs/project-video/project-final-prototype-video.mp4


| ID | Caso de uso | Acción del usuario o evento | Resultado esperado | Vídeo (MM:SS) | Evidencia visual |
| --- | --- | --- | --- | --- | --- |
| CU-01 | Configurar Wi-Fi | Conectarse al AP y abrir el portal cautivo | Guardar credenciales en SPIFFS y reiniciar | 2:08| Captura del portal de configuración Wi-Fi |
| CU-02 | Introducir texto | Mandar un texto desde terminal | Traducir y mostrar cada celda | Demostración en vivo | Fotografía del prototipo final |
| CU-03 | Enviar texto desde el PC | Abrir la interfaz web y enviar texto | El ESP32 recibe el texto por WebSocket |4:24 | Captura de la interfaz web OCR |
| CU-04 | Reconocer una fotografía | Subir una imagen al servicio OCR | Reconocer texto y enviarlo al ESP32 | 4:06 | Captura de la interfaz web OCR |
| CU-05 | Monitorizar por Wi-Fi | Conectarse a `a2b.local:3333` | Ver logs y escribir comandos sin USB | 2:21 | Captura del portal Wi-Fi y la consola |
| CU-06 | Recibir frase de ThingsBoard | Cambiar el atributo compartido `frase` | Mostrar la nueva frase | 3:17 | Captura del panel de ThingsBoard |
| CU-07 | Actualizar firmware con OTA| Cambiar el atributo `fw_url` | Descargar, instalar y reiniciar con la nueva versión |1:00| Captura del panel de ThingsBoard |
| CU-08 | Ahorrar energía | No recibir entrada durante el tiempo configurado | Apagar pantallas y entrar en light sleep | Demostración en vivo | No disponible |

## 9. Evidencias sobre la implementación de los retos de la asignatura

**Sí** significa que la funcionalidad se describe como implementada; **No** indica que no consta su implementación.

| Funcionalidad | ¿Implementado? | Descripción / evidencia |
| --- | --- | --- |
| Traducción Braille | Sí | `BasicBrailleTranslator` transforma UTF-8 en celdas Braille; evidencia en CU-02 |
| Actuadores | Sí | LEDs, servos y OLED muestran las celdas; fotos del prototipo en 3 |
| Plataforma IoT | Sí | ThingsBoard mediante HTTPS para atributos compartidos `frase` y `fw_url` |
| Paneles de monitorización de datos | No* | No se aporta una configuración exportada de paneles de telemetría |
| Alarmas y reglas | No* | No se aporta una configuración exportada de reglas o alarmas |
| Punto de acceso para configurar Wi-Fi y/u otros parámetros | Sí | Portal cautivo, credenciales en SPIFFS y configuración de red; CU-01 |
| OCR y entrada por fotografía | Sí | FastAPI + EasyOCR; captura de la interfaz web y pruebas en `ocr_service/tests/` |
| Telegram | No* | No consta integración con Telegram en el código fuente |
| Bluetooth | No* | No consta utilización de Bluetooth; la comunicación usa Wi-Fi y WebSocket |
| Actualización remota de firmware (OTA) | Sí | ThingsBoard entrega `fw_url`; el firmware compara versiones, descarga por HTTPS y reinicia |
| Estrategias de ahorro de consumo | Sí | Light sleep después de 30 s; apaga OLED, LEDs y servos |
| Monitor remoto por Wi-Fi | Sí | Servidor TCP en el puerto 3333; CU-05 |
| Descubrimiento de servicios | Sí | mDNS `_a2b._tcp` y `_a2b-monitor._tcp` |

### 9.0. Trazabilidad de los retos en el código fuente

| Funcionalidad | Implementación documentada | Evidencia |
| --- | --- | --- |
| Traducción Braille | [Translator](a2b/components/translator/), [TextToBraillePipeline](a2b/main/BrailleOutput.cpp) | CU-02 |
| Actuadores | [braille_display](a2b/components/braille_display/), [servo_display](a2b/components/servo_display/), [oled_display](a2b/components/oled_display/), [Displays.cpp](a2b/main/Displays.cpp) | Fotografías del prototipo |
| Plataforma IoT | [ThingsBoardLink.cpp](a2b/main/ThingsBoardLink.cpp), [app_main.cpp](a2b/main/app_main.cpp) | Captura de ThingsBoard; CU-06 y CU-07 |
| Punto de acceso y persistencia | [access_point](a2b/components/access_point/), [wifi_sta](a2b/components/wifi_sta/), [storage](a2b/components/storage/) | Captura del portal Wi-Fi; CU-01 |
| OCR y WebSocket | [main.py](ocr_service/main.py), [ocr_engine.py](ocr_service/ocr_engine.py), [device_hub.py](ocr_service/device_hub.py), [static/index.html](ocr_service/static/index.html) | Captura de la interfaz web; pruebas OCR |
| Descubrimiento mDNS | [discovery.py](ocr_service/discovery.py), [PcLink.cpp](a2b/main/PcLink.cpp), [ServerDiscovery.cpp](a2b/main/ServerDiscovery.cpp) | CU-03 |
| Monitor remoto | [RemoteConsole.cpp](a2b/main/RemoteConsole.cpp), [app_main.cpp](a2b/main/app_main.cpp) | CU-05 |
| OTA | [ota_handler.cpp](a2b/components/ota_handler/ota_handler.cpp), [ThingsBoardLink.cpp](a2b/main/ThingsBoardLink.cpp), [partitions.csv](a2b/partitions.csv) | 8.6 |
| Bajo consumo | [PowerSaver.cpp](a2b/main/PowerSaver.cpp), [app_main.cpp](a2b/main/app_main.cpp), [Displays.cpp](a2b/main/Displays.cpp) | 8.7 |

### 9.1. Capturas de las entradas del sistema

**ThingsBoard: atributo `frase` y URL de OTA**

![Captura de ThingsBoard con los atributos frase y URL de OTA](docs/project-photos/input-thingsboard.jpg)

Panel de ThingsBoard desde el que se introduce la frase que debe mostrar el ESP32 y la URL utilizada para la actualización OTA.

**Interfaz web: subida de foto y entrada de texto**

<img src="docs/project-photos/input-ocr-web.jpg"  width="200" height="200">

Interfaz que permite hacer una fotografía, esta extrae el texto reconocido, lo escribe en la interfaz y lo envía al ESP32. También permite escribir texto directamente.

### 9.2. Configuración Wi-Fi

![Captura del portal de configuración Wi-Fi](docs/project-photos/wifi-configuration-page.jpg)

Desde la página se selecciona la red Wi-Fi y se introducen las credenciales necesarias para conectar el ESP32.


### 9.3. Traducción

`BasicBrailleTranslator` admite:

- Letras ASCII `a-z` y `A-Z`, con indicador de mayúscula.
- Dígitos `0-9`, con indicador de número.
- Letras españolas `á é í ó ú ü ñ` y sus mayúsculas.
- Espacio y puntuación: `, ; : . ! ? ' - ( ) " /`.
- Saltos de línea como celda vacía.
- Patrones Braille Unicode desde `U+2800` hasta `U+28FF`.

La arquitectura separa la decodificación UTF-8, la traducción, la serialización y la presentación. `TextToBraillePipeline` conecta la codificación con el traductor; `BraillePresenter` entrega las celdas a las vistas de consola, OLED, LEDs y servos.

### 9.4. OCR

El servidor puede:

- Recibir una imagen mediante `POST /ocr`.
- Reconocer y devolver texto y líneas con confianza.
- Enviar el texto reconocido mediante `POST /ocr/send`.
- Enviar texto directo mediante `POST /send`.
- Mostrar los dispositivos conectados mediante `GET /devices`.
- Comprobar el estado mediante `GET /health`.
- Conectar ESP32 mediante `WS /ws`.

Las imágenes se reducen a un máximo de 1600 px antes del OCR. El límite de subida es 10 MiB y 25 megapíxeles.

### 9.5. Pruebas

El servicio OCR incluye pruebas en `ocr_service/tests/`:

```powershell
cd ocr_service
py -3.13 -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements-dev.txt
.\.venv\Scripts\python.exe -m pytest -q tests
```

Para ejecutar solo las pruebas rápidas:

```powershell
.\.venv\Scripts\python.exe -m pytest -q tests -k "not real_image"
```

El firmware se valida compilándolo con ESP-IDF y, opcionalmente, ejecutándolo en Wokwi.

### 9.6. Actualización remota del firmware (OTA)

| Característica | Implementación |
| --- | --- |
| Plataforma de alojamiento del binario | GitHub, mediante URL `raw` del archivo `.bin`, o cualquier servidor HTTPS |
| URL o repositorio del firmware | Repositorio `https://github.com/AndreaEstepa/anything-to-braille-translator` y URL `raw` del `.bin` publicado |
| Protocolo de descarga | HTTPS |
| Actualización automática periódica | No |
| Frecuencia u horario de comprobación | No aplica; la URL se lee al arrancar y se espera cambios por long polling |
| Actualización automática por evento | Sí; cuando cambia el atributo compartido `fw_url` de ThingsBoard |
| Actualización manual por el usuario | Sí |
| Mecanismo de activación manual | Modificar el atributo compartido `fw_url` desde ThingsBoard |
| Control de versiones | `PROJECT_VER` en `a2b/CMakeLists.txt` y versión incluida en la cabecera del `.bin` |

**Política de actualización**

La placa lee el valor actual de `fw_url` al arrancar y mantiene una conexión de long polling con ThingsBoard para detectar cambios. Cuando recibe una URL nueva:

1. Descarga la cabecera del `.bin` por HTTPS.
2. Compara la versión remota con la versión instalada.
3. Si las versiones coinciden, aborta la descarga.
4. Si son distintas, descarga el resto del binario, valida la imagen y la escribe en la otra partición OTA.
5. Reinicia automáticamente en la nueva versión.

La actualización necesita conexión Wi-Fi y HTTPS; no requiere conexión USB física. El servidor debe entregar el archivo `.bin` directamente, no una página HTML de GitHub.

- [Implementación de la actualización OTA](a2b/components/ota_handler/ota_handler.cpp)
- [Recepción de `fw_url` desde ThingsBoard](a2b/main/ThingsBoardLink.cpp)
- [Activación desde el punto de entrada](a2b/main/app_main.cpp)

### 9.7. Política de ahorro energético

| Característica | Implementación |
| --- | --- |
| Estrategia | Light sleep de ESP-IDF |
| Tiempo de inactividad | 30 s por defecto |
| Acción antes de dormir | Apagar OLED, LEDs y servos |
| Wi-Fi durante el sueño | Permanece conectado |
| Despertadores | Texto recibido, monitor TCP, tecla del monitor serie y cambio de atributo ThingsBoard |
| Reanudación | Se vuelve a activar la pantalla OLED y se reinicia el contador de inactividad |

- [Implementación del ahorro energético](a2b/main/PowerSaver.cpp)

## 10. Limitaciones y aspectos de mejora

| Limitación | Impacto | Mejora propuesta |
| --- | --- | --- |
| El OCR depende de un PC | El sistema no funciona sin el servicio externo | Evaluar OCR en el propio dispositivo o una nube privada |
| Las ruedas mecánicas requieren calibración | Puede variar la posición de los servos | Documentar calibración y fabricar una guía mecánica |
| El mDNS puede estar bloqueado en redes educativas | El descubrimiento automático puede fallar | Usar un hotspot o configurar una URI fija |

## 11. Coste y dedicación reales

### 11.1. Coste en materiales

La factura `#FA000125`, fechada el 17/11/2026, registra un pedido gratuito con total de 0,00 €. Los productos de esa factura se muestran con coste pagado 0,00 €. Para los componentes adquiridos por otras vías o sin precio documentado se mantiene `ND`.

| Componente | Cantidad | Coste unitario real (€) | Importe pagado (€) | Reposición estimada (€) |
| --- | ---: | ---: | ---: | ---: |
| ESP32-C | 1 | 7,99 | 7,99 | 7,99 |
| RS PRO Portapilas para 4 pilas 2xAAA | 1 | 0,00 | 0,00 | ND |
| RS PRO Pilas AA recargables NiMH, 1.2 V, 2 Ah — pack de 4 | 1 | 0,00 | 0,00 | ND |
| Pmod OLEDrgb | 1 | 0,00 | 0,00 | 15,85 |
| DFRobot micro servo 9 g, 180°, 1.6 kg·cm | 2 | 0,00 | 0,00 | ND |
| LEDs de 5 mm | 6 | 0,20 | 1,20 | 1,20 |
| Resistencias 3,3 kΩ | 6 | 0,05 | 0,30 | 0,30 |
| Protoboard de 830 puntos | 1 | 14,99 | 14,99 | 14,99 |
| Cables Dupont macho-macho | 1 conjunto | 3,39 | 3,39 | 3,39 |
| PC con Python | 1 | ND | ND | ND |
| **Total** | | | **27,87** | **43,72** |

### 11.2. Horas de trabajo

| Actividad | Andrea | Rafael | Wilfredo | Total |
| --- | ---: | ---: | ---: | ---: |
| Selección de hardware | 1 | 3 | 2 | 6 |
| Flujo del traductor | 16 | ND | ND | 16 |
| Servicio OCR | 8 | ND | 2 | 10 |
| Interfaz input | ND | ND | 3 | 3 |
| Thingsboard | ND | ND | 2 | 2 |
| OTA | 3 | 6 | 6 | 15 |
| WiFi | ND | 3 | 3 | 6 |
| AccessPoint | ND | 3 | 3 | 6 |
| Pruebas OCR | 2 | ND | 4 | 6 |
| Documentación | 6 | ND | ND | 6 |
| Diagramas | 5 | ND | ND | 5 |
| Display | ND | 8 | 8 | 16 |
| Modelado 3D | ND | 10 | ND | 10 |
| Controlador servo | 2 | 6 | 2 | 10 |
| Integración y pruebas | 4 | 5 | 12 | 21 |
| Web-Socket | ND | 4 | ND | 4 |
| **Total** | 47 | 48 | 47 | 142 | 

## 12. Versiones de software y librerías

| Herramienta / librería | Versión |
| --- | --- |
| ESP-IDF | 5.5.5 |
| Objetivo ESP-IDF | ESP32 / Xtensa |
| C++ | 17 |
| CMake | mínimo 3.16 |
| Python | 3.13 |
| EasyOCR | 1.7.2 |
| FastAPI | `>=0.115,<1` |
| Uvicorn | `>=0.30,<1` |
| Pillow | `>=10.3` |
| NumPy | `>=1.26,<3` |
| zeroconf | `>=0.132` |
| segno | `>=1.6` |
| Wokwi | configuración incluida en `a2b/diagram.json` |

El firmware usa los componentes administrados `espressif/esp_websocket_client` y `espressif/mdns`.

## 13. Ejecución del proyecto

### 13.1. Compilar y cargar el firmware

Desde `a2b/`:

```powershell
idf.py -p COM3 build flash monitor
```

En Linux:

```bash
idf.py -p /dev/ttyUSB0 build flash monitor
```

Después del primer arranque, el ESP32 crea un punto de acceso abierto llamado `espXXXX`. Habrá que conectarse a él y abrir después `http://192.168.4.1` para configurar la red Wi-Fi.

Para actualizar solo el firmware y conservar las credenciales:

```powershell
idf.py -p COM3 app-flash monitor
```

### 13.2. Iniciar el servicio OCR

Desde `ocr_service/` en Windows:

```powershell
py -3.13 -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\.venv\Scripts\python.exe -m uvicorn main:app --host 0.0.0.0 --port 8000
```

En Linux:

```bash
python3 -m venv .venv
.venv/bin/pip install --index-url https://download.pytorch.org/whl/cpu torch torchvision
.venv/bin/pip install -r requirements.txt
.venv/bin/python -m uvicorn main:app --host 0.0.0.0 --port 8000
```

La primera ejecución descarga los modelos de EasyOCR. El servidor imprime la dirección de acceso y un QR. Hay que abrir esa dirección desde el teléfono o el PC. Desde allí se hará una foto o se escribirá.

### 13.3. Simular sin placa física

1. Compilar con `idf.py build`.
2. Abrir la carpeta `a2b` en VS Code.
3. Instalar la extensión Wokwi.
4. Ejecutar **Wokwi: Start Simulator**.
5. Escribir `hola` en el monitor serie.

La configuración usa `build/flasher_args.json` para asociar el binario, bootloader y tabla de particiones.

## 14. Configuración adicional

### 14.1. Wi-Fi y descubrimiento

El ESP32 guarda las credenciales en `/spiffs/wifi.conf`. Si no puede conectarse, crea el AP y el portal cautivo.

El servidor anuncia `_a2b._tcp` mediante mDNS. El ESP32 busca ese servicio y, si no lo encuentra, usa `CONFIG_A2B_WS_URI`. El valor por defecto es `ws://192.168.1.176:8000/ws`.

### 14.2. Monitor remoto

El firmware publica un servidor TCP en el puerto 3333:

```powershell
idf.py -p socket://a2b.local:3333 monitor
```

También puede usarse:

```powershell
nc a2b.local 3333
```

### 14.3. ThingsBoard

El ESP32 puede recibir el atributo compartido `frase` desde ThingsBoard. El servidor, token y nombre del atributo se configuran en `menuconfig`, dentro de **Anything to Braille > ThingsBoard**.

### 14.4. OTA

La versión está en `a2b/CMakeLists.txt` mediante `PROJECT_VER`. Para publicar una actualización:

1. Incrementar `PROJECT_VER`.
2. Compilar el firmware.
3. Publicar `build/anything_to_braille.bin` en una URL HTTPS.
4. Asignar esa URL al atributo compartido `fw_url`.

El ESP32 compara la versión, descarga el binario, instala la otra partición OTA y reinicia.

