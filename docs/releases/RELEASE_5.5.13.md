# APRS LoRa+ iGate / digipeater 5.5.13

Copyright (C) 2026 Manuel - EA7JRS · GPL-3.0-or-later

Mismo número que el tracker. Compila en la CI para las 54 placas y la FakeTec, y pasa en el PC las pruebas comunes del
ecosistema (`aprs.tsv`, `locator.csv`, `rules.tsv` de `EA7JRS/aprs-core`); **sin probar en el aire**.

## IL2P con la corrección de errores al máximo

IL2P se emite en el nivel 1 («max FEC»), el que Dire Wolf usa de fábrica y el mismo que el tracker 5.5.13: 16 bytes de
control por bloque, que corrigen 8 bytes erróneos, en lugar de 2 a 8 según el tamaño.

- Medido en el PC con 200 tramas y ruido, leyendo con el decodificador de la RT-880G: en FSK 9600 llegan 174 donde con
  el nivel anterior llegan 82.
- Son de 8 a 14 bytes más por trama.
- **Lo leen todos los equipos sin actualizar**: la cabecera dice el nivel, y la recepción ya leía los dos.

## Lectura de tramas y localizador comunes

Lo que se recibe se lee con el lector común del ecosistema (`lib/aprs_core`, copia de `EA7JRS/aprs-core`; `aprs_rx`, el
mismo archivo que el tracker) en lugar de APRSPacketLib, y pasa los mismos casos que el resto de equipos
(`vectors/aprs.tsv`).

- Se leen como en el tracker, WAVE-X+, la app y S.A.T.-APRS+ el hemisferio en minúsculas, los formatos de APRS 1.1 / 1.2
  y el GPS en crudo.
- Una baliza meteorológica sin posición o un objeto ya no ponen a la estación en el mapa.
- Acuses, como en el tracker 5.5.12: `{12}34` se confirma con «ack12» (antes «ack12}34»), y unas llaves dentro del texto
  son texto (antes daban un acuse falso).
- **Localizador común** (`locator.h`, el mismo del tracker y la Display; `vectors/locator.csv`): el anterior daba vacío
  en los polos, en 0° / 0° y en 180° E. Lo usa el informe a PSK Reporter.

## Reglas de configuración comunes

El passcode de APRS-IS, si un indicativo vale y qué pide una ruta se deciden igual que en los demás equipos (copia de
`EA7JRS/aprs-core`, con su mismo archivo de casos).

- `N0CALL` es de fábrica igual que `NOCALL`: ni entra en APRS-IS ni vale como indicativo del nodo.
- **Nodo digipeater (nRF52)**: la ruta de la baliza ya no admite lo que ningún digipeater repite (`RELAY`, `WIDE`,
  `TRACE`, `WIDE2` sin saltos) ni elementos de APRS-IS (`TCPIP`, `qAR`). Una ruta de más de 2 saltos se acepta y
  `status` lo avisa.
- El passcode da el mismo valor que antes; ya no cuentan los espacios alrededor ni antes del guion.
- Se unieron a `main` después de generar la 5.5.12, así que no iban en sus archivos aunque el CHANGELOG lo dijera.

## FakeTec

El digipeater autónomo lleva también el número 5.5.13 (se había quedado en 5.5.6).

## Atención al actualizar

- Un nodo digipeater nRF52 con `N0CALL` o con una ruta de las que ya no se admiten pedirá corregirla.
- La etiqueta de la release tiene que ser `v5.5.13`: el flujo de publicación la compara con la versión del código.

## Sin incluir

- La comprobación de la configuración de la WebUI sigue en JavaScript, con sus propias reglas.
- La rama `heltec-v4-trackerv2` (Heltec V4 de 16 MB y Wireless Tracker V2) sigue sin unir.

## Instalación

Desde el [instalador web](https://ea7jrs.github.io/APRS-LoRa-Plus/install/#gateway). Después, la
[guía rápida](../QUICK_GUIDE_EN.md) y el [manual](../MANUAL_ES.md).
