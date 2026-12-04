# Créditos / Credits

**APRS LoRa+ iGate** — © 2026 Manuel - EA7JRS (código nuevo y ampliaciones). Repositorio: https://github.com/EA7JRS/APRS-LoRa-Plus-I-Gateway

## Cadena de autoría

```
APRS LoRa+ iGate (Manuel - EA7JRS)
  └─ LoRa APRS iGate/Digipeater — Ricardo Guzman, CA2RXU (https://github.com/richonguzman/LoRa_APRS_iGate)
       └─ y los autores y colaboradores que cita ese proyecto
```

Los archivos que vienen de la base conservan su aviso de copyright original; los cambios hechos en ellos están comentados. Los archivos nuevos llevan el copyright de Manuel - EA7JRS:

- `lib/aprs_gate/` (motor de digipeater e iGate, acceso a APRS-IS, Mic-E, PSK Reporter)
- `src/fw_update.cpp`, `src/psk_reporter.cpp`, `src/emergency_utils.cpp` y sus cabeceras; `include/aprs_tocall.h`, `include/radiolib_compat.h`
- `src/gnss_config.cpp`, `include/gnss_config.h`, `include/casic_pcas.h` (configuración del u-blox M10 y del Quectel L76K, traída del tracker APRS LoRa+)
- `nrf52/` (APRS LoRa+ Digi para la FakeTec), `lib/aprs_gate/digi_node.*` y `tools/hex2uf2.py`
- `data_embed/index.html` (WebUI) y `tools/tests/`
- `lib/aprs_formulas/` (fórmulas comunes del ecosistema APRS LoRa+, del núcleo del plotter: `wxcalc` para la presión al nivel del mar y `geo` para distancia y rumbo)

## Referencias seguidas

- **APRS Digipeater Algorithm** y **APRS 1.2** — John Langner, WB2OSZ (https://github.com/wb2osz/aprsspec).
- **aprsc**, notas para autores de iGates — Heikki Hannikainen, OH7LZB (https://github.com/hessu/aprsc).
- **aprx** (Matti Aarnio, OH2MQK) y **Dire Wolf** (WB2OSZ), como referencia del comportamiento del digipeater.
- **PSK Reporter** — Philip Gladstone, N1DQ (https://pskreporter.info/pskdev.html).

## Datos y componentes de terceros

- **FakeTec** (placa): gargomoma y colaboradores (https://github.com/gargomoma/fakeTec_pcb). La asignación de pines y la definición de placa `nrf52/boards/promicro-nrf52840.json` vienen de la variante `nrf52_promicro_diy` del firmware de **Meshtastic** (GPL-3.0, https://github.com/meshtastic/firmware). El firmware de la FakeTec usa el núcleo **Adafruit nRF52 Arduino**.

- **Símbolos APRS** de 24 px (`data_embed/aprs-symbols-24-*.png`): juego de símbolos de Heikki Hannikainen, OH7LZB (https://github.com/hessu/aprs-symbols), tal como venía en la base.
- **Bibliotecas** (descargadas por PlatformIO, cada una con su licencia): RadioLib, ArduinoJson, ESPAsyncWebServer / AsyncTCP, PubSubClient, TinyGPSPlus, APRSPacketLib, XPowersLib, Adafruit (BusIO, Unified Sensor, BME280, BMP280, BME680, AHTX0, INA219, Si7021, SHTC3, GFX, SSD1306, SH110X), TFT_eSPI y heltec-eink-modules.

## Licencia

GNU GPL v3 (ver `LICENSE`). Quien redistribuya o modifique este proyecto debe conservar los avisos de copyright de los autores anteriores y publicar los cambios bajo la misma licencia.

- **SGP4** (propagador de órbitas de David Vallado, licencia MIT; `lib/sat_core/SGP4_LICENSE.txt`) y el núcleo de satélites del tracker APRS LoRa+, para la recepción por satélite.
- **Datos de satélites**: elementos orbitales de CelesTrak y transmisores de la base de datos de SatNOGS (CC BY-SA 4.0), en el archivo que publica el tracker APRS LoRa+.
