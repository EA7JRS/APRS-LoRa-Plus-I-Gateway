# APRS LoRa+ iGate / digipeater 5.5.16

Copyright (C) 2026 Manuel - EA7JRS · GPL-3.0-or-later

Mismo número que el tracker. Compila en la CI y pasa las pruebas del PC; **sin probar en el aire**.

## APRS FSK a 4800 con los ajustes de la DM-32

Al elegir 4800 en la WebUI, la sección *APRS FSK (G3RUH)* pone **1,2 kHz de desviación y 14,6 kHz de ancho de
recepción**. Antes ponía 3 kHz y 23,4 kHz.

| Velocidad | Desviación | Ancho de recepción |
|---|---|---|
| 9600 (G3RUH) | 3 kHz | 39 kHz |
| 4800 (DM-32, T-TWR Plus) | 1,2 kHz | 14,6 kHz |

- 1,2 kHz es lo que emite y espera la DM-32 con WAVE-X+; con 3 kHz no decodifica al iGate.
- Son los mismos valores que pone el tracker 5.5.16 al elegir la velocidad.
- Un iGate ya configurado a 4800 no cambia solo: vuelve a elegir la velocidad o pon los dos valores a mano.
- Los 14,6 kHz son un cálculo (el ancho de la señal más margen para un portátil FM sin TCXO), sin probar en el aire.

## Actualizar

Instalador web por USB u OTA desde la WebUI. La configuración se conserva.
