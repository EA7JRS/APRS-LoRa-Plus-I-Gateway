# Changelog

## 5.5.16 — 2026-12-27

Mismo número que el tracker. Notas en [docs/releases/RELEASE_5.5.16.md](docs/releases/RELEASE_5.5.16.md). Compila en la CI y pasa las pruebas del PC; **sin probar en el aire**.

- **APRS FSK a 4800 con los ajustes de la DM-32**: al elegir 4800 la WebUI pone **1,2 kHz de desviación y 14,6 kHz de ancho de recepción** (antes 3 kHz y 23,4 kHz). Es lo que emite y espera la DM-32 con WAVE-X+, y lo que pone ahora el tracker al elegir 4800. Un iGate ya configurado a 4800 no cambia solo: vuelve a elegir la velocidad o pon los dos valores. **Sin probar en el aire.**

## 5.5.15 — 2026-12-27

Mismo número que el tracker. Alinea el plan de bandas IARU con el plan oficial de 70 cm de R1 y con el tracker. Notas en [docs/releases/RELEASE_5.5.15.md](docs/releases/RELEASE_5.5.15.md). Compila en la CI y pasa las pruebas del PC; **sin probar en el aire**.

- **432,500 MHz es la frecuencia APRS FSK de IARU R1**: verificado contra el plan de bandas IARU R1 de 70 cm (432,500 «New APRS frequency», balizas exclusivas en 432,400–432,490). El aviso del plan de bandas ya no marca 432,500 como balizas, y la frecuencia APRS FSK por defecto de R1 (`defaultHz`) es 432,500 (antes caía al canal LoRa común por no tener un caso propio; el canal FSK del iGate ya era 432,500).
- **Baliza CW de R3 en 432,100**: R3 no define segmento de balizas en 70 cm; el iGate usaba 432,050, que es la frecuencia de llamada CW. Se alinea con el tracker (432,100). Cambios en `lib/aprs_gate/iaru_plan.cpp` con tres comprobaciones más en `test_iaru_plan`.
- **Documentación: radio y normas** (`docs/CUMPLIMIENTO.md`, `docs/COMPLIANCE_EN.md`): qué norma toca a cada radio de la placa, límites con licencia y como dispositivo de corto alcance (ETSI EN 301 783 y EN 300 220-2) y cómo comprobar la emisión con un SDR. Orientación técnica, no asesoramiento legal. No cambia el firmware.

## 5.5.14 — 2026-12-26

Mismo número que el tracker. Notas en [docs/releases/RELEASE_5.5.14.md](docs/releases/RELEASE_5.5.14.md). Compila en la CI y pasa las pruebas del PC; **sin probar en el aire**.

- **APRS FSK a 4800 bd, como debe ser**: la sección de la WebUI pasa a llamarse *APRS FSK (G3RUH)* (decía «9600» aunque ya admitía 4800). La *Velocidad* ofrece las del perfil FSK del tracker, 9600 y 4800 (el mismo G3RUH a media velocidad: trackers, T-TWR Plus, DM-32 con WAVE-X+), y al cambiarla pone su desviación y su ancho de recepción (3 kHz / 39 kHz a 9600, 3 kHz / 23,4 kHz a 4800). 1200 bd ya no sale en la lista (no lo emite ningún equipo del ecosistema; si estaba guardado se sigue mostrando). El *Ancho RX* es una lista con los anchos que admite el SX126x en FSK: antes se escribía a mano y un valor que el chip no acepta dejaba el modo FSK sin arrancar; el firmware lleva al más cercano el que venga en el JSON (`lib/aprs_gate/fsk_params.h`, pruebas `test_fsk_params` y `test_webui_fsk`, mismas tablas en firmware y WebUI). Sin probar en el aire a 4800.

## 5.5.13 — 2026-12-26

Mismo número que el tracker. Notas en [docs/releases/RELEASE_5.5.13.md](docs/releases/RELEASE_5.5.13.md). Compila en la CI para las 54 placas y la FakeTec y pasa en PC las pruebas comunes del ecosistema (`aprs.tsv`, `locator.csv`, `rules.tsv`); **sin probar en el aire**.

- **Lectura de tramas común con `aprs-core`**: lo que se recibe se lee con el lector común del ecosistema (`lib/aprs_core`, copia de `EA7JRS/aprs-core`; `aprs_rx`, el mismo archivo que el tracker) en lugar de APRSPacketLib, y pasa los mismos casos (`tools/tests/vectors/aprs.tsv`, 243 comprobaciones con las del iGate). Una trama se lee ya igual que en el tracker, WAVE-X+, la app y S.A.T.-APRS+: hemisferio en minúsculas, formatos de APRS 1.1 / 1.2, GPS en crudo. Lo que el resto del iGate espera se conserva (tramas de terceros, acuse de las consultas); una baliza meteorológica sin posición o un objeto ya no ponen a la estación en el mapa.
  - Acuses, como el tracker 5.5.12: un mensaje con acuse incluido (`{12}34`) se confirma con «ack12» (antes «ack12}34»), y unas llaves dentro del texto («llaves {raras} aquí») son texto: antes se tomaban por un número y se confirmaba con uno falso. Un boletín o un mensaje a un grupo (`ALL`, `QST`, `CQ`) no se confirma.
- **Localizador común** (`lib/aprs_gate/locator.h`, el mismo del tracker y la Display; `vectors/locator.csv`): el anterior daba vacío en los dos polos, en 0° / 0° y en 180° E. Lo usa el informe a PSK Reporter; sin posición de la estación sigue sin informar.
- **IL2P se emite con la corrección de errores al máximo** (nivel 1 de IL2P, «max FEC», el que Dire Wolf usa de fábrica), como el tracker: 16 bytes de control por bloque, que corrigen 8 bytes erróneos, en lugar de 2 a 8 según el tamaño. Medido en el PC con 200 tramas y ruido, leyendo con el decodificador de la RT-880G: en FSK 9600 llegan 174 donde con el nivel anterior llegan 82 (leyendo con Dire Wolf, 101 en lugar de 11). Son de 8 a 14 bytes más por trama. **Lo leen todos los equipos sin actualizar**: la cabecera dice el nivel, y la recepción ya leía los dos. Las 12 tramas de prueba salen idénticas byte a byte a las de Dire Wolf en ese nivel (`tools/tests/il2p/vectors.txt`); las del nivel anterior se siguen leyendo (`vectors_fec0.txt`). Es un cambio común a todo el ecosistema (`aprs-core`). **Sin probar en el aire.**
- **Reglas de configuración comunes** (`lib/aprs_gate/aprs_rules.c`, copia de `EA7JRS/aprs-core`; `tools/tests/vectors/rules.tsv` es su mismo archivo de casos): el passcode de APRS-IS, si un indicativo vale y qué pide una ruta se deciden igual que en los demás equipos.
  - El passcode sale de esa función (el mismo valor; ya no cuentan los espacios alrededor ni antes del guion).
  - `N0CALL` es de fábrica igual que `NOCALL`: ni entra en APRS-IS ni vale como indicativo del nodo (antes, un nodo con `N0CALL-1` pasaba la comprobación de formato).
  - Nodo digipeater (nRF52): la ruta de la baliza ya no admite lo que ningún digipeater repite (`RELAY`, `WIDE`, `TRACE`, `WIDE2` sin saltos) ni elementos de APRS-IS (`TCPIP`, `qAR`); una ruta de más de 2 saltos se acepta y `status` lo avisa.
- **FakeTec**: el digipeater autónomo lleva también el número 5.5.13 (se había quedado en 5.5.6).

## 5.5.12 — 2026-12-25

Mismo número que el tracker. Notas en [docs/releases/RELEASE_5.5.12.md](docs/releases/RELEASE_5.5.12.md). La 5.5.11 no llegó a publicarse (su release no tenía archivos), así que esta es la primera versión instalable con todo lo de la 5.5.11. Compila en la CI para las 54 placas; **sin probar en el aire**. Las reglas de configuración comunes (PR #9) se unieron a `main` después de generar esta release, así que no van en sus archivos: están en la 5.5.13.

- **PHGR**: la baliza lleva la barra tras la tasa (`PHG51324/`), como pide aprs.org/aprs12/probes.txt; sin ella, los demás equipos leían la tasa como la primera letra del comentario.

## 5.5.11 — 2026-12-24 (sin publicar; va en la 5.5.12)

Sube de la 5.5.10. Notas en [docs/releases/RELEASE_5.5.11.md](docs/releases/RELEASE_5.5.11.md). Compila en la CI para las 54 placas y el motor de reglas pasa sus pruebas en PC; **sin probar en el aire** salvo lo ya indicado como probado en placa.

- **Selector de todos los símbolos APRS en la WebUI**: tablas primaria «/» y alternativa «\» con superposición, iconos en 64 colores.
- **Presets de FSK 9600 y de baliza CW** en la WebUI, con los datos de la Región 2.
- **Auditoría APRS** (`docs/APRS_AUDIT.md`): revisión del código frente a la especificación APRS, las reglas de iGate de APRS-IS y el digipeater New-N; 18 puntos cumplen, 3 corregidos, 1 anotado y 4 sin comprobar. No es una prueba en el aire.
- **Digipeater de frecuencia cruzada con el motor New-N**: usa las mismas reglas que en la misma frecuencia (`WIDEn-N`, alias, rutas abusivas). Lo que esas reglas no repiten por la ruta pasa igualmente a la otra frecuencia, pero con la ruta gastada: quedan los saltos usados y el indicativo propio; los que no se usaron se quitan (antes se firmaba al final y quedaban como visitados). Probado en el PC, no en el aire.
- **PHG / PHGR / DFS**: se enviaba detrás de la posición comprimida de la baliza, donde no es una extensión de datos sino texto del comentario, y los mapas no dibujaban el alcance. Con PHG / DFS activo la baliza va ahora **sin comprimir**, por radio y por APRS-IS, con la ambigüedad elegida. Sin PHG, o con sensor meteorológico, nada cambia.
- **Altura del PHG**: en las placas con GPS ya no se toma la altitud del GPS cuando la altura está a 0 (el PHG pide la altura de la antena sobre el terreno medio). Con 0 se anuncian 10 pies: **quien use PHG con la altura a 0 debe escribir la suya**.
- **IL2P con CRC (IL2P+CRC, IL2P 0.6)**: las tramas IL2P del perfil FSK 9600 terminan con el CRC que Dire Wolf 1.8 exige por defecto (`IL2PRXCRC 1`): el FCS de AX.25 en 4 bytes Hamming(7,4). Sin él, Dire Wolf descartaba nuestras tramas IL2P. En recepción, una trama sin correcciones Reed-Solomon entra como antes (también las de equipos sin CRC); una corregida solo si su CRC coincide. Mismo código que el tracker. Verificado en PC con el ejemplo 2B de Dire Wolf; sin probar en placa.

## 5.5.10 — 2026-12-11

Mismo número que el tracker 5.5.10. Notas en [docs/releases/RELEASE_5.5.10.md](docs/releases/RELEASE_5.5.10.md). Compila en la CI; **sin probar en placa**, salvo el aviso de versión nueva y la actualización automática con franja horaria, **probados en placa** el 2026-12-11.

- **Intervalo de baliza mínimo de 20 minutos** (etiqueta del canal): el valor de fábrica pasa a 20, uno menor se sube a 20 al leer la configuración y al guardar, y *Comprobar* lo marca como error.
- **PHG / PHGR / DFS**: la baliza puede llevar la extensión de datos APRS con potencia, altura, ganancia y directividad de la antena (PHG), la misma con las balizas por hora (PHGR), o la intensidad de señal para radiogoniometría (DFS). Tarjeta «PHG / DFS» en la WebUI. Con altura 0 y GPS, se usa la altitud del GPS. No se añade si hay sensor meteorológico (la baliza ya lleva los datos del tiempo).
- **Símbolo de fábrica «L&»** (iGate LoRa, rombo con la L), el estándar; antes «a».
- **Logo de APRS LoRa+** en la cabecera de la WebUI.
- **WebUI: todos los símbolos APRS** *(añadido al rehacer la 5.5.10 el 2026-12-11)*: bajo el selector de símbolo, «Todos los símbolos» abre las tablas primaria «/» y alternativa «\\» completas, con superposición opcional (por ejemplo «D#»). Antes solo se ofrecía la lista corta según el SSID.
- **Iconos APRS de la WebUI en 64 colores** *(ídem)*: 23 kB en lugar de 109 kB de flash, sin cambio visible.

## 5.5.9 — 2026-12-08

Mismo número que el tracker 5.5.9: alineación de versión con el ecosistema. **Sin cambios de código** desde la 5.5.6. El iGate no usa Bluetooth, así que el arreglo de BLE del tracker (5.5.7 / 5.5.9) y la versión en el estado APRS (5.5.8) no le aplican; solo suben el número de versión y la documentación. Notas en [docs/releases/RELEASE_5.5.9.md](docs/releases/RELEASE_5.5.9.md).

## 5.5.6 — 2026-12-07

Mismo número que el tracker 5.5.6. Mejoras de estabilidad para la estación desatendida. Notas en [docs/releases/RELEASE_5.5.6.md](docs/releases/RELEASE_5.5.6.md).

- **Vigilancia (watchdog) del bucle principal**: 60 s. Si el programa se cuelga, el equipo se reinicia solo. Apagada en Ultra Eco, que duerme entre paquetes.
- **Cola de emisión con tope, caducidad y prioridad**: 16 paquetes como mucho; un repetido caduca a los 30 s, el resto a los 2 min y las balizas propias a los 10 min; primero mensajes y acuses, luego el resto y al final las balizas. Antes no tenía límite y un repetido podía salir con más de medio minuto de retraso.
- **APRS-IS y MQTT sin parar la radio**: la resolución del nombre y la conexión TCP las hace una tarea aparte. Antes el bucle principal se paraba hasta 4 s (APRS-IS) u 8 s (MQTT) en cada intento y se perdían los paquetes de radio que llegaban mientras tanto.
- **Lectura de APRS-IS sin atascos**: se vacía lo recibido por bloques (hasta 4 KB o 50 ms por vuelta) en lugar de 4 líneas por vuelta.
- **WebUI, Sistema → Estado del equipo**: causa del último reinicio, vigilancia, memoria libre / mínima / mayor bloque y cola de emisión.
- **Digipeater con indicativo táctico**: lo emitido con el indicativo real tampoco se repite.
- Compila para las 54 placas y la FakeTec; **sin probar en el aire**.

## 5.5.5, relanzada el 2026-12-05

La release v5.5.5 se ha vuelto a generar con estos cambios; el número de versión no cambia.

- **WebUI, tema automático**: opción nueva *Automático (día / noche)*, de serie para quien no haya elegido tema: claro mientras el sol está sobre el horizonte en la posición de la estación y oscuro de noche (sin posición, claro de 7 a 19 h). Se revisa cada minuto. *Sistema* sigue disponible.
- **WebUI, ajustes**: botón de engranaje en la cabecera que despliega y recoge los bloques *Estación* y *Sistema* de la columna izquierda. Recogidos, la columna enseña solo *Monitor*; el navegador recuerda cómo se dejó.
- **WebUI, GPS**: las tarjetas *Receptor GNSS de la placa* y *GNSS: navegación y pulso (M10)* salen de *Estación* y forman la sección **GPS** del bloque *Sistema* de la columna izquierda (solo en las placas con receptor GNSS).
- **Identificador APRS propio**: el iGate / digipeater y la FakeTec emiten con el destino `APLJRG` (antes el del tracker, `APLJRT`). Lo que se repite o se sube de otras estaciones no cambia.
- **Comentario de la baliza**: el predefinido es «APRS LoRa+ iGate vX.X.X», con la versión instalada. Mientras no se cambie, el número se pone al día solo tras cada actualización (también el «LoRa APRS» de origen y el que no llevaba número); un comentario escrito por el usuario no se toca.
- **WebUI, Panel**: *Formatos recibidos* y *Récord de distancia por modo* en la misma fila (una debajo de otra en pantallas estrechas).
- **FakeTec, desatendida**: vigilancia por hardware (`wdt`, 60 s), reinicio de la radio si lleva mucho sin oír nada o deja de contestar (`rxwd`, 60 min) y ahorro de energía (`sleep`: el procesador duerme entre paquetes y lo despierta la radio, que sigue siempre a la escucha). Los tres activados de serie. `status` enseña el tiempo en marcha y el motivo del último reinicio. Sin probar en hardware.

## 5.5.5 — 2026-12-04 (versión preliminar)

Mismo número que el tracker, la caja del rotor, la Display y la app Android 5.5.5. Notas en [docs/releases/RELEASE_5.5.5.md](docs/releases/RELEASE_5.5.5.md).

- **Satélites en 70 cm** (17 placas con 8 MB de flash o más y radio SX1262 / SX1268): el equipo descarga los datos orbitales, calcula los pasos y, mientras un satélite con digipeater AX.25 a 9600 bd está sobre la elevación elegida, escucha su bajada corrigiendo el Doppler. Núcleo de órbitas (SGP4, pasos, Doppler) copiado del tracker. Solo recibe; la ISS en 145,825 MHz queda fuera.
- **Partición de 8 MB** para esas 17 placas: dos copias de firmware de 3,19 MB. Las placas ya instaladas siguen con su tabla y se actualizan por la WebUI mientras el firmware quepa; la tabla nueva se graba al instalar por USB.
- **Restaurar la configuración** desde un archivo: el botón de *Equipo* ya funciona.
- **Balizas de los trackers por WSJT-X**: el equipo escucha por UDP (puerto 2237, o una dirección multicast) lo que decodifica un WSJT-X de la red y muestra en el Panel y el mapa las balizas FT8, FT4, WSPR y FST4W de los trackers, con distancia y rumbo. Solo las del indicativo de la estación y las de la lista de indicativos; el resto se descarta. Solo escucha.
- **Sin recepción de SSDV**: un iGate / digipeater desatendido no la necesita y ocupa memoria; se retira.
- **Validación permanente y desde el equipo**: si el navegador no tiene Internet, el propio iGate consulta radioid.net (HTTPS con certificado comprobado) y guarda el resultado. La validación no caduca ni se vuelve a consultar.
- **Actualización automática**: el equipo mira cada 6 h si hay versión nueva para su placa y, si se elige, la descarga e instala dentro de la franja horaria (hora local, con el reloj en hora). La imagen pasa las mismas comprobaciones que la subida desde la WebUI. También sirve para instalar a mano cuando el navegador no tiene Internet.
- **Balizas CW con locator** (radios SX1262 / SX1268): decodificador Morse del tracker, baliza con indicativo y locator al Panel, al mapa, a PSK Reporter y, opcionalmente, a APRS-IS como objeto.
- **APRS FSK 9600**: los bloques los lee una tarea despertada por la interrupción de la radio en lugar de `loop()`, para no perder bits entre bloques; con respaldo automático si la radio no enlaza los bloques sola.
- Si el único modo activo es CW, la estación es de solo escucha.
- Todo lo anterior compila; **nada está probado en el aire**.
- **Modos de recepción**: además de APRS LoRa, el segundo perfil APRS LoRa (434.855 SF9 CR 4/7), el perfil **AIS LoRa / MAPRS** (SF9) y **APRS FSK 9600** (AX.25 sobre G3RUH, con FX.25 e IL2P; solo radios SX1262 / SX1268), en escucha fija o con **escaneo** entre los activos. Se emite siempre en el modo principal; lo recibido en los demás se sube a APRS-IS pero no se repite. El código de paquetes (AX.25, G3RUH, FX.25, IL2P) es el del tracker, con sus pruebas. Sin probar en hardware.
- **Librerías revisadas** contra su última versión: suben Adafruit GFX a 2.0.0, Adafruit SSD1306 a 2.5.18 y heltec-eink-modules a 4.6.0; el resto ya estaba al día (RadioLib 8.0.0, ArduinoJson 7.4.3, ESPAsyncWebServer 3.12.1, AsyncTCP 3.6.1...). Adafruit INA219 se queda en 1.2.3: la 2.1.0 aún no está en el registro de PlatformIO.
- Plataforma **espressif32 9.0.0** (ESP-IDF 6): corregido el despertar por GPIO de las placas ESP32-C3, que no compilaba.
- **Mapa de verdad** en la WebUI: fondo de OpenStreetMap con tu estación y las estaciones oídas, zoom, encuadre y arrastre (antes era un esquema de posiciones relativas sin mapa). El navegador necesita Internet para el fondo.
- **Validación del indicativo como en la app Android**: casilla para el DMR ID / CCS7 (7 cifras) en *Estación*; solo vale si radioid.net tiene ese identificador para ese indicativo exacto, y el indicativo ha de tener forma de radioaficionado. Antes bastaba con pulsar un botón, sin escribir el identificador.
- **APRS LoRa+ Digi para la FakeTec** (nRF52840 + SX1262 / SX1268): digipeater autónomo, sin WiFi ni Internet, con las mismas reglas de digipeater del iGate, baliza propia y configuración por el puerto serie USB. Proyecto aparte en `nrf52/`; se instala con un `.uf2`. Ver [`docs/FAKETEC_DIGI.md`](docs/FAKETEC_DIGI.md). Sin probar en hardware.

## 5.5.4 — 2026-11-30 (versión preliminar)

Versión alineada con el tracker 5.5.4 y la app Android 5.5.4. Compila para las 54 placas; sin probar en hardware.

- Latitud y longitud de la estación con **hasta 8 decimales** (al guardar se perdía el octavo en longitudes de tres cifras).
- **Calibración de frecuencia** como en los trackers: corrección del oscilador en ppm (recepción y emisión de todos los modos; es el ajuste fino que piden APRS FSK 9600 y las balizas CW, a menos de 1 Hz en las radios SX126x), calculadora «medido en / error» y portadora de 10 s para medir con un SDR (familia SX126x; indicativo validado y emisión activa).
- **Región IARU**: automática de serie, según la posición de la estación (los mismos límites de región que el tracker), o elegida a mano. Los canales que se ofrecen salen del plan de banda de esa región (los mismos que en el tracker), con frecuencia a mano si hace falta; *Comprobar* avisa de una emisión fuera de banda, en el segmento de satélites o de balizas, o fuera de los canales digitales de la Región 1.
- **Receptor GNSS configurable** en la T-Beam S3 Supreme (u-blox M10 o Quectel L76K), con los ajustes del tracker: constelaciones, SBAS, AssistNow Autonomous, modelo dinámico, cadencia, elevación mínima, retención en estático y pulso (PPS) en el M10; constelaciones y salida NMEA en el L76K. La WebUI muestra el receptor detectado y el estado de la antena.
- **Baliza horaria** (apagada de serie): la baliza de posición lleva la hora UTC (`@HHMMSSh`), del GPS de la placa o, sin él, de NTP. Opción de **baliza a una hora fija**: cada hora en el minuto elegido o cada día a la hora elegida (UTC), emitida en el segundo 0.

## 5.5.3 — 2026-11-30 (versión preliminar)

Primera versión publicada, a partir de LoRa APRS iGate de CA2RXU (2026-11-23). Compila para las 54 placas; sin probar en hardware.

- Panel > Últimos paquetes: **distancia y rumbo** de cada estación desde la del iGate, y tarjeta **Récord de distancia por modo** con la más lejana oída en directo en cada modo (las que llegan por digipeater llevan «via» y no cuentan; los récords se guardan en el navegador).
- Panel > Últimos paquetes: columna **S** con el S-meter de cada señal, como en los trackers (S9 = −93 dBm, 6 dB por punto, por encima S9+dB).
- **Dependencias al día**: plataforma espressif32 8.0.0 (Arduino core 3.x), RadioLib 8.0.0 (frecuencia y ancho de banda en Hz, TCXO antes de `begin()`), AsyncTCP 3.6.1, XPowersLib 0.3.3 y Adafruit GFX 1.13.0. Las T-Deck siguen en la plataforma 6.3.1, como en el tracker.
- **Solo placas ESP32**: fuera las variantes RP2350 y con módem A7670.
- **Digipeater** con las reglas New-N (`lib/aprs_gate`): WIDEn-N, relleno, alias, indicativo propio, corte de rutas abusivas, duplicados sin contar la ruta ni el SSID del destino, retardo viscoso y límites. NOGATE / RFONLY ya no impiden digipetear. El digipeater de frecuencia cruzada conserva la lógica de la base.
- **iGate**: radio → Internet sin modificar el paquete (lectura de la trama en bytes); Internet → radio solo a estaciones oídas, en formato de terceros, con límite por minuto y posición de cortesía.
- **APRS-IS** según aprsc: un intento por vez con esperas crecientes, respuesta de acceso comprobada, vigilancia del enlace, líneas de hasta 510 bytes, servidor regional por posición.
- **Validación del indicativo con DMR ID / CCS7** desde la WebUI (radioid.net): sin validar, el equipo no transmite por radio ni entra en APRS-IS.
- **Presión al nivel del mar** con la fórmula común del ecosistema (`lib/aprs_formulas`, la misma del tracker), que cuenta con la altitud y la temperatura; antes era una corrección lineal.
- **Emergencias Mic-E** en el Panel, la pantalla y MQTT.
- **PSK Reporter**: codificador IPFIX y cola (a falta del receptor CW).
- **Respuesta a `?IGATE?`** con las capacidades del iGate.
- **Actualización propia** desde un `.bin` (sustituye a ElegantOTA), con comprobación de la placa.
- **WebUI propia** en español e inglés; se retiran Bootstrap y Leaflet.
- **Instalador web**: respuesta a `APRS-INFO?` por USB (`device=gateway`), `web-site-gateway.zip` en la release y aviso de versión nueva en la WebUI, con instalación desde el navegador.
- **Identificador APRS** provisional `APLJRT`.
