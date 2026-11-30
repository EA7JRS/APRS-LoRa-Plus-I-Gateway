# APRS LoRa+ iGate 5.5.3 (versión preliminar)

Primera versión publicada del iGate y digipeater del ecosistema APRS LoRa+.

> **Sin probar en hardware.** Compila para las 54 placas y el motor de reglas pasa sus pruebas en PC. Puede tener fallos: si encuentras alguno, abre una incidencia.

## Instalar

https://ea7jrs.github.io/APRS-LoRa-Plus/install/#gateway (Chrome o Edge, placa por USB). Guía rápida: [`docs/GUIA_RAPIDA.md`](../GUIA_RAPIDA.md). Manual: [`docs/MANUAL_ES.md`](../MANUAL_ES.md).

## Qué trae

- **Digipeater** con las reglas WIDEn-N: relleno, alias, corte de rutas abusivas, duplicados, retardo viscoso y límites.
- **iGate** en los dos sentidos, con los paquetes sin modificar hacia Internet y, hacia radio, solo mensajes para estaciones oídas, en formato de terceros y con límite por minuto.
- **Acceso a APRS-IS** según las notas de aprsc: una conexión, reintentos espaciados, respuesta de acceso comprobada, vigilancia del enlace y servidor regional por posición.
- **Validación del indicativo** con DMR ID / CCS7: sin validar, el equipo solo recibe.
- **Símbolo según el SSID**, con su icono en la WebUI.
- **Emergencias Mic-E** en el Panel, la pantalla y MQTT.
- **Región IARU y calibración de frecuencia** (ppm y portadora de prueba), como en los trackers.
- **Receptor GNSS configurable** en la T-Beam S3 Supreme (u-blox M10 / L76K), como en los trackers.
- **Baliza horaria** opcional: hora UTC del GPS o de NTP en la baliza, también a una hora fija.
- **Señal y distancia** en los últimos paquetes: S-meter como en los trackers, distancia y rumbo de cada estación y récord de distancia por modo (solo recepción directa).
- **WebUI propia** en español e inglés, con comprobación de la configuración, aviso de versión nueva e instalación desde el navegador.
- **Dependencias al día**: espressif32 8.0.0 y RadioLib 8.0.0.

## Qué falta

Modos de recepción FSK 9600, AIS LoRa / MAPRS, SSDV y CW; actualización automática; consultas dirigidas.

---

# APRS LoRa+ iGate 5.5.3 (preliminary version)

First published version of the iGate and digipeater of the APRS LoRa+ ecosystem.

> **Not tested on hardware.** It builds for all 54 boards and the rules engine passes its PC tests. It may have bugs: please open an issue if you find one.

## Installing

https://ea7jrs.github.io/APRS-LoRa-Plus/install/#gateway (Chrome or Edge, board over USB). Quick guide: [`docs/QUICK_GUIDE_EN.md`](../QUICK_GUIDE_EN.md). Manual: [`docs/MANUAL_EN.md`](../MANUAL_EN.md).

## What it brings

- **Digipeater** with the WIDEn-N rules: fill-in, aliases, trapping of abusive paths, duplicates, viscous delay and limits.
- **iGate** both ways, with packets unmodified towards the Internet and, towards RF, only messages for heard stations, in third-party format and with a per-minute limit.
- **APRS-IS access** per the aprsc notes: single connection, back-off, checked login response, link watchdog and regional server from the position.
- **Callsign validation** with DMR ID / CCS7: until validated, the device only receives.
- **Symbol from the SSID**, with its icon in the Web UI.
- **Mic-E emergencies** on the Dashboard, the display and MQTT.
- **IARU region and frequency calibration** (ppm and test carrier), as on the trackers.
- **GNSS receiver settings** on the T-Beam S3 Supreme (u-blox M10 / L76K), as on the trackers.
- **Time beacon** (optional): UTC time from GPS or NTP in the beacon, also at a set time.
- **Signal and distance** in the last packets: S-meter as on the trackers, distance and bearing of each station and the distance record per mode (direct reception only).
- **Own Web UI** in Spanish and English, with a configuration check, new-version notice and installation from the browser.
- **Up-to-date dependencies**: espressif32 8.0.0 and RadioLib 8.0.0.

## Still to come

FSK 9600, AIS LoRa / MAPRS, SSDV and CW receive modes; automatic update; directed queries.
