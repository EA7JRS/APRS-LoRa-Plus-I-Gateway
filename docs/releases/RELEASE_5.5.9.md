# APRS LoRa+ iGate 5.5.9

Mismo número que el tracker APRS LoRa+ 5.5.9: alineación de versión con el ecosistema. **No trae cambios de código**
respecto a la 5.5.6.

## Qué es

El tracker subió a la 5.5.7–5.5.9 por tres arreglos de su lado (vuelta a la plataforma espressif32 8.0.0, la versión
del firmware en el estado APRS y, sobre todo, el Bluetooth: vuelta de NimBLE-Arduino a la 2.5.2). El iGate **no usa
Bluetooth**, así que nada de eso le aplica; esta versión solo pone el número a la par del resto del ecosistema
(tracker, app, rotor, Display, plotter).

## Instalar o actualizar

https://ea7jrs.github.io/APRS-LoRa-Plus/install/#gateway (Chrome o Edge, placa por USB), o desde la tarjeta de
actualización de la WebUI.

## Comprobado

- Igual que la 5.5.6: compila en la CI para las 54 placas y la FakeTec; pruebas en PC del motor de reglas y de la cola
  de emisión. Las mejoras de estabilidad de la 5.5.6 siguen **pendientes de probar en el aire**.
