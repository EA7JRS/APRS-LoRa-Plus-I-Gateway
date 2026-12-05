# APRS LoRa+ iGate 5.5.5 (versión preliminar)

Mismo número que el tracker, la caja del rotor, APRS LoRa+ Display y la app Android 5.5.5.

> **Sin probar en hardware.** Compila para las placas y las reglas pasan sus pruebas en PC, pero nada de lo nuevo está probado en el aire. Puede tener fallos: si encuentras alguno, abre una incidencia.

## Instalar

https://ea7jrs.github.io/APRS-LoRa-Plus/install/#gateway (Chrome o Edge, placa por USB). Guía rápida: [`docs/GUIA_RAPIDA.md`](../GUIA_RAPIDA.md). Manual: [`docs/MANUAL_ES.md`](../MANUAL_ES.md).

Las 17 placas con 8 MB de flash o más estrenan tabla de particiones: las ya instaladas siguen con la suya y se actualizan por la WebUI mientras el firmware quepa; la tabla nueva se graba al instalar por USB.

## Qué trae de nuevo

- **Más modos de recepción**: segundo perfil APRS LoRa, AIS LoRa / MAPRS y **APRS FSK 9600** (G3RUH, con FX.25 e IL2P; radios SX1262 / SX1268).
- **Balizas CW con locator** (SX1262 / SX1268): al Panel, al mapa, a PSK Reporter y, si se quiere, a APRS-IS como objeto.
- **Balizas de los trackers por WSJT-X**: el equipo escucha por UDP lo que decodifica un WSJT-X de la red y enseña las balizas FT8, FT4, WSPR y FST4W de los trackers.
- **Satélites en 70 cm** (placas con 8 MB o más y SX1262 / SX1268): datos orbitales, pasos y escucha de los digipeaters AX.25 a 9600 bd.
- **Mapa de verdad** en la WebUI, sobre OpenStreetMap.
- **Validación del indicativo como en la app Android** (DMR ID / CCS7 en radioid.net), permanente y también desde el propio equipo.
- **Actualización automática** opcional, dentro de una franja horaria.
- **Restaurar la configuración** desde un archivo.
- **APRS LoRa+ Digi para la FakeTec** (nRF52840): digipeater autónomo, sin WiFi. Ver [`docs/FAKETEC_DIGI.md`](../FAKETEC_DIGI.md).
- Librerías al día y plataforma espressif32 9.0.0.

## Se retira

- La recepción de SSDV: un iGate / digipeater desatendido no la necesita.

## Relanzada el 2026-12-05

Los ficheros de esta release se han vuelto a generar con estas correcciones; el número de versión no cambia.

- **Identificador APRS propio**: `APLJRG` (antes el del tracker, `APLJRT`).
- **Comentario predefinido** de la baliza: «APRS LoRa+ iGate v5.5.5»; sigue a la versión instalada mientras no se cambie.
- **WebUI**: tema *Automático (día / noche)*; engranaje en la cabecera que despliega *Estación* y *Sistema*; sección **GPS** dentro de *Sistema*; *Formatos recibidos* y *Récord de distancia por modo* en la misma fila.
- **FakeTec**: vigilancia (watchdog), reinicio de la radio y ahorro de energía.

El detalle de cada punto está en el [CHANGELOG](../../CHANGELOG.md).

---

# APRS LoRa+ iGate 5.5.5 (preliminary version)

Same number as tracker, rotor box, APRS LoRa+ Display and Android app 5.5.5.

> **Not tested on hardware.** It builds for the boards and the rules pass their tests on a PC, but nothing new has been tested on the air. It may have bugs: if you find one, please open an issue.

## Install

https://ea7jrs.github.io/APRS-LoRa-Plus/install/#gateway (Chrome or Edge, board over USB). Quick guide: [`docs/QUICK_GUIDE_EN.md`](../QUICK_GUIDE_EN.md). Manual: [`docs/MANUAL_EN.md`](../MANUAL_EN.md).

The 17 boards with 8 MB of flash or more get a new partition table: boards already installed keep theirs and update from the Web UI while the firmware fits; the new table is written when installing over USB.

## What is new

- **More receive modes**: second APRS LoRa profile, AIS LoRa / MAPRS and **APRS FSK 9600** (G3RUH, with FX.25 and IL2P; SX1262 / SX1268 radios).
- **CW beacons with locator** (SX1262 / SX1268): to the Panel, the map, PSK Reporter and, optionally, APRS-IS as an object.
- **Tracker beacons through WSJT-X**: the device listens over UDP to what a WSJT-X on the network decodes and shows the trackers' FT8, FT4, WSPR and FST4W beacons.
- **70 cm satellites** (boards with 8 MB or more and SX1262 / SX1268): orbital data, passes and listening to the 9600 bd AX.25 digipeaters.
- **A real map** in the Web UI, on OpenStreetMap.
- **Callsign validation as in the Android app** (DMR ID / CCS7 at radioid.net), permanent and also from the device itself.
- Optional **automatic update**, within a time window.
- **Restore the configuration** from a file.
- **APRS LoRa+ Digi for the FakeTec** (nRF52840): standalone digipeater, no WiFi. See [`docs/FAKETEC_DIGI.md`](../FAKETEC_DIGI.md).
- Libraries up to date and platform espressif32 9.0.0.

## Removed

- SSDV reception: an unattended iGate / digipeater does not need it.

## Re-released on 2026-12-05

The files of this release were generated again with these fixes; the version number does not change.

- **Own APRS identifier**: `APLJRG` (the tracker's `APLJRT` before).
- **Default beacon comment**: "APRS LoRa+ iGate v5.5.5"; it follows the installed version while it is left unchanged.
- **Web UI**: *Automatic (day / night)* theme; a gear in the header that shows *Station* and *System*; a **GPS** section inside *System*; *Formats received* and *Distance record by mode* on the same row.
- **FakeTec**: watchdog, radio restart and power saving.

Details of each item are in the [CHANGELOG](../../CHANGELOG.md).
