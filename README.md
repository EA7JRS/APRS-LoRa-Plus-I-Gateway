# APRS LoRa+ iGate

![license](https://img.shields.io/badge/license-GPL--3.0-blue) ![platform](https://img.shields.io/badge/platform-ESP32%20%7C%20ESP32--S2%20%7C%20ESP32--S3%20%7C%20ESP32--C3-lightgrey) [![Donate · PayPal.me](https://img.shields.io/badge/Donate-paypal.me%2Fea7jrs-0070E0?logo=paypal&logoColor=white)](https://paypal.me/ea7jrs)

**APRS LoRa+ iGate** es el iGate y digipeater del ecosistema [APRS LoRa+](https://github.com/EA7JRS/APRS-LoRa-Plus), para placas ESP32 con radio LoRa. © 2026 Manuel - EA7JRS.

Parte del firmware [LoRa APRS iGate](https://github.com/richonguzman/LoRa_APRS_iGate) de Ricardo Guzmán (CA2RXU), GPL-3.0, y le añade las reglas de un iGate y un digipeater APRS completos, una WebUI propia en español e inglés y las dependencias al día.

> **English:** APRS LoRa+ iGate is the iGate and digipeater of the APRS LoRa+ ecosystem, for ESP32 boards with a LoRa radio. It is based on Ricardo Guzman's (CA2RXU) LoRa APRS iGate firmware (GPL-3.0) and adds full APRS iGate and digipeater rules, its own Web UI in Spanish and English and up-to-date dependencies. See [English summary](#english).

> **Versión 5.5.16** (mismo número que el tracker): APRS FSK a 4800 con los ajustes de la DM-32 (1,2 kHz de desviación y 14,6 kHz de ancho de recepción), los mismos que el tracker. De la 5.5.15: plan de bandas IARU alineado con el plan oficial de 70 cm de R1 (432,500 «New APRS frequency», balizas exclusivas 432,400–432,490) y baliza CW de R3 en 432,100, igual que el tracker. De la 5.5.14: APRS FSK (G3RUH) a 9600 o 4800 bd con sus anchos por velocidad y el ancho de recepción en lista. De la 5.5.13: IL2P con la corrección de errores al máximo (nivel 1, como Dire Wolf de fábrica), lectura de tramas y localizador comunes con `aprs-core` (los mismos que el tracker y WAVE-X+) y reglas de configuración comunes (passcode, indicativo y ruta). De la 5.5.12: PHGR con la barra tras la tasa, IL2P+CRC (como exige Dire Wolf 1.8), digipeater de frecuencia cruzada con el motor New-N, selector de todos los símbolos APRS en la WebUI, presets de FSK 9600 y baliza CW, y mejoras de PHG / PHGR / DFS (baliza sin comprimir). Compila para las 54 placas y pasa en PC las pruebas comunes del ecosistema. Ya probada en hardware (LoRa32 v2.1) en lo básico; **el resto, pendiente de probar en el aire**.

## Instalar

**https://ea7jrs.github.io/APRS-LoRa-Plus/install/#gateway** — instalador web del ecosistema (Chrome o Edge, placa por USB, dispositivo *Gateway*). Después: [guía rápida](docs/GUIA_RAPIDA.md) y [manual](docs/MANUAL_ES.md) · [quick guide](docs/QUICK_GUIDE_EN.md) and [manual](docs/MANUAL_EN.md).

## Qué hace

| Área | Qué aporta |
|---|---|
| **Digipeater** | Paradigma WIDEn-N como aprx y Dire Wolf: relleno WIDE1-1, WIDEn-N con N máximo, indicativo propio y alias, corte de rutas abusivas, duplicados (origen, destino sin SSID e información, 30 s), retardo viscoso y límites por minuto y por estación. Los ejemplos del algoritmo de WB2OSZ son pruebas del proyecto. |
| **iGate, radio → Internet** | Los paquetes se suben sin modificar (byte a byte), con qAR / qAO. Nunca con NOGATE, RFONLY o TCPIP en la ruta; de un paquete de terceros se sube el interior. Sin filtro de duplicados hacia el servidor. |
| **iGate, Internet → radio** | Solo mensajes para estaciones oídas por radio hace poco y a pocos saltos, cuyo remitente no esté en radio; formato de terceros, límite por minuto y posición de cortesía del remitente. Es lo que necesitan los servicios por mensaje (Winlink APRSLink, SMSGTE, WXBOT…). |
| **Acceso a APRS-IS** | Según las notas de aprsc para autores de iGates: una sola conexión, DNS en cada intento, reintentos de 5 s a 5 min, respuesta de acceso comprobada, vigilancia del enlace (90 s) y servidor regional de aprs2.net elegido por la posición. |
| **Validación del indicativo** | La WebUI comprueba el indicativo en la base de DMR ID / CCS7 (radioid.net). Sin validar, el equipo solo recibe: no transmite por radio ni se conecta a APRS-IS. |
| **Símbolo y SSID** | El símbolo sale del SSID y de las funciones activas según las tablas de APRS (`L&`, `R&`, `1#`, `L#`, `V#`, `I#`, `/_`…). |
| **Emergencias** | Un Mic-E «Emergency» se destaca en el Panel, en la pantalla y por MQTT (`<tema>/emergency`). |
| **Señal y distancia** | En los últimos paquetes: S-meter como en los trackers (S9 = −93 dBm, 6 dB por punto), distancia y rumbo de cada estación, y tarjeta con el récord de distancia por modo (solo recepción directa). |
| **Frecuencia** | Canales del plan de banda según la región IARU, avisos de emisión fuera de banda o en segmentos de satélites y balizas, y calibración del oscilador en ppm con portadora de prueba. |
| **Receptor GNSS** | En la T-Beam S3 Supreme (u-blox M10 o Quectel L76K), los mismos ajustes que en los trackers: constelaciones, SBAS, modelo dinámico, cadencia, PPS… |
| **Baliza horaria** | Opcional: la baliza lleva la hora UTC del GPS de la placa o de NTP, y puede salir además a una hora fija (cada hora o cada día, en el segundo 0). |
| **FakeTec (nRF52840)** *(desde la 5.5.5)* | Firmware aparte de **digipeater autónomo** para la FakeTec y otras ProMicro DIY, sin WiFi: [`docs/FAKETEC_DIGI.md`](docs/FAKETEC_DIGI.md). |
| **PSK Reporter** | Pasarela preparada para enviar las balizas CW recibidas (a falta del receptor CW). |
| **WebUI** | Propia, en español e inglés, con temas claro / oscuro / nocturno, iconos APRS, comprobación de la configuración antes de guardar, aviso de versión nueva, actualización automática dentro de una franja horaria (las dos **probadas en placa**) e instalación del firmware desde el navegador o desde un archivo `.bin`. |
| **Consultas** | Respuesta a `?IGATE?` con `<IGATE,MSG_CNT=n,LOC_CNT=n`. |
| **Dependencias** | Plataforma espressif32 9.0.0 (Arduino core 3.x), RadioLib 8.0.0 y el resto de librerías al nivel del tracker APRS LoRa+. |

## Pendiente

- Probar en el aire los modos de recepción nuevos. Ya están, sin probar en hardware: APRS FSK 9600 (G3RUH, FX.25, IL2P; radios SX1262 / SX1268), AIS LoRa / MAPRS, segundo perfil APRS LoRa, balizas CW con locator (a PSK Reporter y APRS-IS), escaneo entre modos, balizas FT8 / FT4 / WSPR / FST4W de los trackers recibidas de WSJT-X por UDP y digipeaters de satélite en 70 cm a 9600 bd (placas de 8 MB o más).
- Consultas dirigidas `?APRSD`, `?APRSS`, `?APRST` / `?PING?`.
- Un paquete digipeteado que lleve un byte nulo todavía se corta al emitirlo.
- Manuales en PDF.

## Placas

Las 54 variantes ESP32 de la base (LilyGO T-Beam, T-Beam Supreme, LoRa32, T3S3, T-Deck; Heltec V2 / V3 / V4, Wireless Stick, Wireless Tracker, Wireless Paper; RAK3112 / RAK3312; QRP Labs LightGateway; XIAO ESP32-S3 + Wio SX1262; DIY con SX1278 o Ebyte E22 / E32 / E220…). Las variantes RP2350 y con módem 4G de la base no están incluidas.

La CI compila las 54 en cada cambio.

## Compilar y probar

```sh
pio run -e heltec_wifi_lora_32_V3          # firmware
g++ -std=c++17 -I lib/aprs_gate tools/tests/test_gate.cpp lib/aprs_gate/aprs_gate.cpp -o /tmp/test_gate && /tmp/test_gate
gcc -std=c99 -c lib/aprs_gate/aprs_rules.c -o /tmp/aprs_rules.o                 # las reglas comunes (copia de aprs-core)
g++ -std=c++17 -I lib/aprs_gate tools/tests/test_is.cpp lib/aprs_gate/aprs_is.cpp lib/aprs_gate/aprs_gate.cpp /tmp/aprs_rules.o -o /tmp/test_is && /tmp/test_is
g++ -std=c++17 -I lib/aprs_gate tools/tests/test_rules.cpp lib/aprs_gate/aprs_is.cpp /tmp/aprs_rules.o -o /tmp/test_rules && /tmp/test_rules tools/tests/vectors/rules.tsv
g++ -std=c++17 -I lib/aprs_gate tools/tests/test_psk.cpp lib/aprs_gate/psk_report.cpp -o /tmp/test_psk && /tmp/test_psk
```

El motor de reglas (`lib/aprs_gate`) no depende de Arduino: digipeater, iGate, acceso a APRS-IS, Mic-E y PSK Reporter se prueban en un PC.

## Documentación

- [Manual de usuario](docs/MANUAL_ES.md) · [User manual](docs/MANUAL_EN.md)
- [Guía rápida](docs/GUIA_RAPIDA.md) · [Quick guide](docs/QUICK_GUIDE_EN.md)
- [Notas de la versión 5.5.16 / Release notes](docs/releases/RELEASE_5.5.16.md) · [5.5.15](docs/releases/RELEASE_5.5.15.md) · [5.5.14](docs/releases/RELEASE_5.5.14.md) · [5.5.13](docs/releases/RELEASE_5.5.13.md) · [5.5.12](docs/releases/RELEASE_5.5.12.md) · [5.5.11](docs/releases/RELEASE_5.5.11.md) · [5.5.10](docs/releases/RELEASE_5.5.10.md) · [5.5.9](docs/releases/RELEASE_5.5.9.md) · [5.5.6](docs/releases/RELEASE_5.5.6.md) · [5.5.5](docs/releases/RELEASE_5.5.5.md) · [5.5.4](docs/releases/RELEASE_5.5.4.md) · [5.5.3](docs/releases/RELEASE_5.5.3.md)
- [Servicios por mensaje APRS a través del iGate y órdenes de Winlink APRSLink](docs/SERVICIOS_APRS.md) · [English](docs/APRS_SERVICES_EN.md)
- [Radio y normas: qué aplica con licencia y sin ella (ETSI), límites y cómo comprobar la emisión](docs/CUMPLIMIENTO.md) · [English](docs/COMPLIANCE_EN.md)

## Referencias

- [APRS Digipeater Algorithm](https://github.com/wb2osz/aprsspec) y APRS 1.2 (WB2OSZ).
- [Notas de aprsc para autores de iGates](https://github.com/hessu/aprsc/blob/main/doc/IGATE-HINTS.md).
- [SSID recomendados](http://www.aprs.org/aprs11/SSIDs.txt) y [tablas de símbolos](http://www.aprs.org/symbols/symbolsX.txt) de APRS.
- [PSK Reporter, información para desarrolladores](https://pskreporter.info/pskdev.html).

## Créditos y licencia

GNU GPL v3 (ver [`LICENSE`](LICENSE)). Cadena de autoría y componentes de terceros en [`CREDITS.md`](CREDITS.md). Cambios en [`CHANGELOG.md`](CHANGELOG.md).

<a name="english"></a>
## English

**Version 5.5.16** (same number as the tracker): APRS FSK at 4800 with the DM-32 settings (1.2 kHz deviation and 14.6 kHz receive bandwidth), same as the tracker. From 5.5.15: IARU band plan aligned with the official R1 70 cm plan (432.500 “New APRS frequency”, beacons exclusive 432.400–432.490) and the R3 CW beacon at 432.100, same as the tracker. From 5.5.14: APRS FSK (G3RUH) at 9600 or 4800 bd with per-rate widths and the RX bandwidth as a list. From 5.5.13: IL2P sent with maximum error correction (level 1, Dire Wolf's default), received frames and locators read with the ecosystem's common code from `aprs-core` (the same as the tracker and WAVE-X+) and common configuration rules (passcode, callsign and path). From 5.5.12: PHGR with the slash after the rate, IL2P+CRC (as Dire Wolf 1.8 requires), cross-frequency digipeater with the New-N engine, a full APRS symbol selector in the WebUI, FSK 9600 and CW beacon presets, and PHG / PHGR / DFS fixes (uncompressed beacon). It builds for all 54 boards and passes the ecosystem's common tests on the PC. The basics are tested on hardware (LoRa32 v2.1); **the rest is still to be tested on air**. Install it from the [web installer](https://ea7jrs.github.io/APRS-LoRa-Plus/install/#gateway), then see the [quick guide](docs/QUICK_GUIDE_EN.md) and the [manual](docs/MANUAL_EN.md).

What it adds to the base firmware:

- **Digipeater** following the WIDEn-N paradigm like aprx and Dire Wolf: WIDE1-1 fill-in, WIDEn-N with a maximum N, own callsign and aliases, trapping of abusive paths, duplicate suppression (source, destination without SSID and information, 30 s), viscous delay and per-minute / per-station limits.
- **iGate RF → Internet**: packets are gated unmodified, byte for byte, with qAR / qAO; never with NOGATE, RFONLY or TCPIP in the path; the inner packet of a third-party frame is gated.
- **iGate Internet → RF**: only messages to stations recently heard on RF within a few hops, whose sender is not on RF; third-party format, a per-minute limit and the sender's courtesy position. This is what message services (Winlink APRSLink, SMSGTE, WXBOT…) need.
- **APRS-IS access** following the aprsc notes for iGate authors: single connection, DNS on every attempt, 5 s to 5 min back-off, checked login response, link watchdog and regional aprs2.net server chosen from the station position.
- **Callsign validation** against the DMR ID / CCS7 database (radioid.net) from the Web UI. Until validated the device only receives: no RF transmission and no APRS-IS connection.
- **Symbol from SSID** and enabled functions, per the APRS tables.
- **Mic-E emergency** alerts on the dashboard, the display and MQTT.
- **Frequency**: band-plan channels by IARU region, warnings for out-of-band, satellite-segment or beacon-segment transmission, and oscillator calibration in ppm with a test carrier.
- **GNSS receiver settings** on the T-Beam S3 Supreme (u-blox M10 or Quectel L76K), the same as on the trackers: constellations, SBAS, dynamic model, rate, PPS…
- **Time beacon** (optional): the beacon carries the UTC time from the board GPS or NTP, and can also go out at a set time (every hour or every day, at second 0).
- **FakeTec (nRF52840)** *(since 5.5.5)*: a separate **standalone digipeater** firmware for the FakeTec and other ProMicro DIY boards, no WiFi: [`docs/FAKETEC_DIGI.md`](docs/FAKETEC_DIGI.md).
- **Signal and distance** in the last packets: S-meter as on the trackers (S9 = −93 dBm, 6 dB per S unit), distance and bearing of each station, and a card with the distance record per mode (direct reception only).
- **Own Web UI** in Spanish and English, with APRS icons, a configuration check before saving and firmware update from a `.bin` file.
- **Up-to-date dependencies**: espressif32 9.0.0 (Arduino core 3.x) and RadioLib 8.0.0.

Receive modes (untested on hardware): APRS FSK 9600 and CW beacons with locator on SX1262 / SX1268 radios, AIS LoRa / MAPRS, a second APRS LoRa profile and scanning between them; plus the trackers' FT8 / FT4 / WSPR / FST4W beacons taken from WSJT-X over UDP, and satellite digipeaters on 70 cm at 9600 bd (boards with 8 MB or more). The device validates the callsign and updates its firmware (manually or automatically inside a time window; the new-version notice and the automatic update are tested on a board) with its own Internet connection. Still to do: on-air testing of the receive modes and directed queries.
