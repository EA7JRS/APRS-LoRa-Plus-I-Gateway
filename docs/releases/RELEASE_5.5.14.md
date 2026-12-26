# APRS LoRa+ iGate / digipeater 5.5.14

Copyright (C) 2026 Manuel - EA7JRS · GPL-3.0-or-later

Mismo número que el tracker (su 5.5.14 es de telegrafía y no cambia nada del iGate). Compila en la CI para las 54 placas
y la FakeTec y pasa las pruebas del PC; **sin probar en el aire**.

## APRS FSK a 4800 bd, como debe ser

- La sección de la WebUI se llama *APRS FSK (G3RUH)* (decía «9600» aunque ya admitía 4800). Mismo nombre que en el
  tracker.
- La *Velocidad* ofrece las del perfil FSK del tracker: 9600 y 4800 (el mismo G3RUH a media velocidad: trackers,
  T-TWR Plus, DM-32 con WAVE-X+). Al cambiarla pone su desviación y su ancho de recepción: 3 kHz / 39 kHz a 9600 y
  3 kHz / 23,4 kHz a 4800.
- 1200 bd ya no sale en la lista (no lo emite ningún equipo del ecosistema). Si estaba guardado, se sigue mostrando.
- El *Ancho RX* es una lista con los anchos que admite el SX126x en FSK. Antes se escribía a mano, y un valor que el
  chip no acepta dejaba el modo FSK sin arrancar; ahora el firmware lleva al más cercano el que venga en la
  configuración.

Sin probar en el aire a 4800.

## Actualizar

Instalador web por USB u OTA desde la WebUI. La configuración se conserva.
