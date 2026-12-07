# APRS LoRa+ iGate 5.5.6

Mismo número que el tracker APRS LoRa+ 5.5.6. Mejoras de estabilidad para que la estación aguante semanas desatendida.

## Instalar o actualizar

https://ea7jrs.github.io/APRS-LoRa-Plus/install/#gateway (Chrome o Edge, placa por USB), o desde la tarjeta de
actualización de la WebUI. Guía rápida: [`docs/GUIA_RAPIDA.md`](../GUIA_RAPIDA.md). Manual: [`docs/MANUAL_ES.md`](../MANUAL_ES.md).

## Qué trae de nuevo

- **Watchdog del bucle principal** (60 s): si el programa se cuelga, el equipo se reinicia solo. Apagado en Ultra Eco,
  que duerme entre paquetes.
- **Cola de emisión con tope, caducidad y prioridad**: 16 paquetes como mucho. Un repetido caduca a los 30 s, el resto a
  los 2 min y las balizas propias a los 10 min. Salen primero mensajes y acuses, luego el resto y al final las balizas.
- **APRS-IS y MQTT sin parar la radio**: la resolución del nombre y la conexión TCP las hace una tarea aparte, y mientras
  tanto se sigue recibiendo por radio.
- **Lectura de APRS-IS por bloques** (hasta 4 KB o 50 ms por vuelta), para no quedarse atrás con filtros amplios.
- **WebUI, Sistema → Estado del equipo**: causa del último reinicio, watchdog, memoria libre / mínima / mayor bloque y
  cola de emisión.
- **Digipeater con indicativo táctico**: lo emitido con el indicativo real tampoco se repite.
- **FakeTec**: el digipeater autónomo sube también a la 5.5.6 (vigilancia, reinicio de la radio y ahorro de energía,
  que llegaron con la 5.5.5 relanzada).

## Comprobado

- Compila en la CI para las 54 placas y la FakeTec; pruebas en PC del motor de reglas y de la cola de emisión.
- **Sin probar en el aire**. Conviene comprobar en una placa: arranque con APRS-IS y MQTT, corte y vuelta del WiFi,
  un servidor APRS-IS inexistente (la radio tiene que seguir recibiendo) y la tarjeta *Estado del equipo*.
