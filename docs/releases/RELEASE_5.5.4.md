# APRS LoRa+ iGate 5.5.4 (versión preliminar)

Versión alineada con el tracker 5.5.4 y la app Android 5.5.4. Añade a la 5.5.3 lo que el iGate tenía pendiente respecto a los trackers APRS LoRa+.

> **Sin probar en hardware.** Compila para las 54 placas y las reglas pasan sus pruebas en PC. Puede tener fallos: si encuentras alguno, abre una incidencia.

## Instalar

https://ea7jrs.github.io/APRS-LoRa-Plus/install/#gateway (Chrome o Edge, placa por USB). Guía rápida: [`docs/GUIA_RAPIDA.md`](../GUIA_RAPIDA.md). Manual: [`docs/MANUAL_ES.md`](../MANUAL_ES.md). Desde la 5.5.3 también se puede actualizar desde la WebUI (Sistema).

## Qué trae de nuevo

- **Región IARU.** Automática de serie, según la posición de la estación, o elegida a mano. Las frecuencias que se ofrecen son los canales del plan de banda de esa región; *Comprobar* avisa de una emisión fuera de banda, en el segmento de satélites o de balizas, o fuera de los canales digitales de la Región 1.
- **Calibración de frecuencia.** Corrección del oscilador en ppm para toda la radio (recepción y emisión de todos los modos), con calculadora y portadora de prueba de 10 s para medir con un SDR (radios SX1262 / SX1268 / LLCC68; indicativo validado).
- **Receptor GNSS configurable** en la T-Beam S3 Supreme (u-blox M10 o Quectel L76K): constelaciones, SBAS, AssistNow Autonomous, modelo dinámico, cadencia, elevación mínima, retención en estático y pulso (PPS).
- **Baliza horaria** (apagada de serie): hora UTC del GPS o de NTP en la baliza de posición, y baliza a una hora fija (cada hora o cada día).
- **Coordenadas con 8 decimales.**

## Qué falta

Modos de recepción FSK 9600, AIS LoRa / MAPRS, SSDV y CW; actualización automática; consultas dirigidas.

---

# APRS LoRa+ iGate 5.5.4 (preliminary version)

Aligned with tracker 5.5.4 and Android app 5.5.4. It adds to 5.5.3 what the iGate was still missing compared with the APRS LoRa+ trackers.

> **Not tested on hardware.** It builds for the 54 boards and the rules pass their tests on a PC. It may have bugs: if you find one, please open an issue.

## Install

https://ea7jrs.github.io/APRS-LoRa-Plus/install/#gateway (Chrome or Edge, board over USB). Quick guide: [`docs/QUICK_GUIDE_EN.md`](../QUICK_GUIDE_EN.md). Manual: [`docs/MANUAL_EN.md`](../MANUAL_EN.md). From 5.5.3 it can also be updated from the WebUI (System).

## What is new

- **IARU region.** Automatic by default, from the station position, or set by hand. The frequencies offered are the band-plan channels of that region; *Check* warns about transmitting out of band, in the satellite or beacon segment, or outside the Region 1 digital channels.
- **Frequency calibration.** Oscillator correction in ppm for the whole radio (receive and transmit in every mode), with a calculator and a 10 s test carrier to measure with an SDR (SX1262 / SX1268 / LLCC68 radios; validated callsign).
- **GNSS receiver settings** on the T-Beam S3 Supreme (u-blox M10 or Quectel L76K): constellations, SBAS, AssistNow Autonomous, dynamic model, rate, minimum elevation, static hold and pulse (PPS).
- **Time beacon** (off by default): UTC time from GPS or NTP in the position beacon, and a beacon at a set time (every hour or every day).
- **Coordinates with 8 decimals.**

## Still to come

FSK 9600, AIS LoRa / MAPRS, SSDV and CW receive modes; automatic update; directed queries.
