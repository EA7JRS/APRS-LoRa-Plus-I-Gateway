# Changelog

## 5.5.3 — en desarrollo (sin publicar)

Primera versión del repositorio, a partir de LoRa APRS iGate de CA2RXU (2026-11-23). Compila; sin probar en hardware.

- **Dependencias al día**: plataforma espressif32 8.0.0 (Arduino core 3.x), RadioLib 8.0.0 (frecuencia y ancho de banda en Hz, TCXO antes de `begin()`), AsyncTCP 3.6.1, XPowersLib 0.3.3 y Adafruit GFX 1.13.0. Las T-Deck siguen en la plataforma 6.3.1, como en el tracker.
- **Solo placas ESP32**: fuera las variantes RP2350 y con módem A7670.
- **Digipeater** con las reglas New-N (`lib/aprs_gate`): WIDEn-N, relleno, alias, indicativo propio, corte de rutas abusivas, duplicados sin contar la ruta ni el SSID del destino, retardo viscoso y límites. NOGATE / RFONLY ya no impiden digipetear. El digipeater de frecuencia cruzada conserva la lógica de la base.
- **iGate**: radio → Internet sin modificar el paquete (lectura de la trama en bytes); Internet → radio solo a estaciones oídas, en formato de terceros, con límite por minuto y posición de cortesía.
- **APRS-IS** según aprsc: un intento por vez con esperas crecientes, respuesta de acceso comprobada, vigilancia del enlace, líneas de hasta 510 bytes, servidor regional por posición.
- **Validación del indicativo con DMR ID / CCS7** desde la WebUI (radioid.net): sin validar, el equipo no transmite por radio ni entra en APRS-IS.
- **Emergencias Mic-E** en el Panel, la pantalla y MQTT.
- **PSK Reporter**: codificador IPFIX y cola (a falta del receptor CW).
- **Respuesta a `?IGATE?`** con las capacidades del iGate.
- **Actualización propia** desde un `.bin` (sustituye a ElegantOTA), con comprobación de la placa.
- **WebUI propia** en español e inglés; se retiran Bootstrap y Leaflet.
- **Identificador APRS** provisional `APLJRT`.
