# APRS LoRa+ iGate / digipeater 5.5.13

Copyright (C) 2026 Manuel - EA7JRS · GPL-3.0-or-later

Mismo número que el tracker. Compila en la CI para las 54 placas y la FakeTec, y pasa en PC las pruebas comunes del
ecosistema (`aprs.tsv`, `locator.csv`, `rules.tsv` de `EA7JRS/aprs-core`); **sin probar en el aire**.

## Nuevo en la 5.5.13

- **IL2P con la corrección de errores al máximo** (nivel 1, «max FEC», el que Dire Wolf usa de fábrica): 16 bytes de
  control por bloque, que corrigen 8 bytes erróneos. Con ruido, en el PC, en FSK 9600 se leen 174 tramas de 200 donde
  con el nivel anterior se leían 82. Son de 8 a 14 bytes más por trama. Los equipos sin actualizar lo leen: la
  cabecera dice el nivel. Es el mismo cambio que el tracker 5.5.13.
- **Lectura de tramas común con `aprs-core`.** Lo que se recibe se lee con el lector común del ecosistema
  (`lib/aprs_core`; `aprs_rx`, el mismo archivo que el tracker) en lugar de APRSPacketLib, con los mismos casos que
  el resto de equipos. Se leen como en ellos el hemisferio en minúsculas, los formatos de APRS 1.1 / 1.2 y el GPS en
  crudo. Una baliza meteorológica sin posición o un objeto ya no ponen a la estación en el mapa. Los acuses, como en el
  tracker 5.5.12: `{12}34` se confirma con «ack12» (antes «ack12}34») y unas llaves dentro del texto son texto.
- **Localizador común** (`locator.h`, el mismo del tracker y la Display). El anterior daba vacío en los polos, en
  0° / 0° y en 180° E.
- **Reglas de configuración comunes** con `aprs-core`: passcode de APRS-IS, validez del indicativo y rutas, iguales en
  todos los equipos. `N0CALL` cuenta como `NOCALL`; el nodo FakeTec no admite en su ruta lo que ningún digipeater
  repite (`RELAY`, `WIDE`, `TRACE`) ni elementos de APRS-IS. *Se unieron a `main` después de generar la 5.5.12, así que
  no iban en sus archivos aunque el CHANGELOG lo dijera.*
- **FakeTec**: lleva también el número 5.5.13 (se había quedado en 5.5.6).

## Atención al actualizar

- La etiqueta de la release tiene que ser `v5.5.13`: el flujo de publicación la compara con la versión del código.
- La configuración se conserva.

## Sin incluir

- La comprobación de la configuración de la WebUI sigue en JavaScript, con sus propias reglas.
- La rama `heltec-v4-trackerv2` (Heltec V4 de 16 MB y Wireless Tracker V2) sigue sin unir.

## Instalación

Desde el [instalador web](https://ea7jrs.github.io/APRS-LoRa-Plus/install/#gateway) o desde la tarjeta de actualización de la WebUI.
Después, la [guía rápida](../GUIA_RAPIDA.md) y el [manual](../MANUAL_ES.md).
