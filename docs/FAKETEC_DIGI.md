# APRS LoRa+ Digi para FakeTec (nRF52840)

© 2026 Manuel - EA7JRS · GPL-3.0 · *English below*

Digipeater APRS LoRa **autónomo** para la [FakeTec](https://github.com/gargomoma/fakeTec_pcb) y otras placas «ProMicro DIY» de la comunidad Meshtastic: un ProMicro / SuperMini / nice!nano con nRF52840 y un módulo LoRa SX1262 o SX1268. No tiene WiFi ni Internet: **solo digipeater y baliza propia**, sin iGate ni WebUI. A cambio gasta muy poco, lo que la hace buena para un digipeater solar.

> **Sin probar en hardware.** Compila y las reglas pasan sus pruebas en PC, pero no se ha visto funcionar en una placa.

## Antes de montar: la frecuencia del módulo

Los módulos habituales de la FakeTec, **HT-RA62** y **RA-01SH**, son de **868 / 915 MHz**. APRS LoRa en Europa va en **433,775 MHz**, y ahí esos módulos no funcionan. Para 433 MHz hace falta un módulo de esa banda con la misma huella, por ejemplo el **RA-01S** (SX1268) o un **E22-400M22S**. En la Región 2 de la IARU, un módulo de 915 MHz sirve para la banda de 33 cm.

Módulos de 433 MHz comprobados sobre el papel (los dos llevan un SX1268):

| Módulo | Oscilador | Conmutador de antena | Ajuste |
|---|---|---|---|
| **RA-01S** | Cristal | Interno | Ninguno: el firmware pasa a cristal él solo (`tcxo 0` ahorra el intento) |
| **E22-400M22S** | TCXO | Externo | `tcxo 1.8`. La placa tiene que llevar **DIO2 unido a TXEN** y RXEN en P0.17; sin ese puente el módulo recibe pero no emite |

El firmware detecta solo si el chip es SX1262 o SX1268 y, si el módulo no lleva TCXO, pasa a cristal.

## Instalar

1. Descarga `aprs-lora-plus-digi-faketec.uf2` (artefacto de la compilación *nRF52 digipeater* en GitHub Actions).
2. Conecta la placa por USB y pulsa **reset dos veces seguidas**: aparece una unidad USB (`NICENANO` o parecida).
3. Arrastra el `.uf2` a esa unidad. La placa se reinicia sola con el firmware nuevo.

Si la placa trae un bootloader antiguo, actualízalo antes como explica la documentación de la FakeTec.

## Configurar

Por el puerto serie USB, a 115200 baudios, con cualquier terminal. Escribe `help`.

```
set callsign EA7XXX-1
set validated EA7XXX
set dmrid 2140000
set lat 36.52981234
set lon -6.29271234
set comment Digi de mi monte
save
```

| Orden | Qué hace |
|---|---|
| `show` | Ajustes y lo que hay que revisar |
| `set <nombre> <valor>` | Cambia un ajuste (no se guarda hasta `save`) |
| `save` | Guarda y reinicia la radio |
| `status` | Contadores y estado |
| `beacon` | Emite la baliza ahora |
| `carrier [s]` | Portadora sin modular para calibrar la frecuencia (1 a 30 s) |
| `factory` | Ajustes de fábrica |
| `reboot` | Reinicia |

| Ajuste | Valor |
|---|---|
| `callsign` | Indicativo con SSID. Un digipeater usa de -1 a -4. `NOCALL` y `N0CALL` no valen |
| `validated`, `dmrid` | Indicativo validado con DMR ID / CCS7 y su identificador. **Sin validar, el equipo solo recibe** |
| `lat`, `lon` | Posición en grados decimales (sur y oeste, negativos) |
| `comment`, `path`, `beacon` | Comentario, ruta (vacía o `WIDE2-1`) e intervalo de la baliza en minutos (0 = sin baliza). No se admite una ruta que ningún digipeater repite (`RELAY`, `WIDE`, `TRACE`, `WIDE2` sin saltos) ni elementos de APRS-IS; con más de 2 saltos, `status` avisa |
| `symbol` | `auto` (el que corresponde al modo de digipeater) o tabla + símbolo, por ejemplo `L#` |
| `freq`, `sf`, `cr`, `bw`, `power` | Radio: 433,775 MHz, SF12, 4/5, 125 kHz y 20 dBm de serie. La frecuencia admite Hz o MHz |
| `ppm` | Corrección del oscilador, de −50 a 50 |
| `tcxo` | 1.8 con TCXO (HT-RA62) o 0 con cristal (RA-01S / RA-01SH) |
| `region` | Región IARU: 0 automática por la posición, o 1, 2, 3 |
| `mode` | 0 apagado, 1 relleno WIDE1-1, 2 WIDEn-N, 3 solo indicativo propio y alias |
| `maxn`, `direct`, `trap`, `aliases` | N máximo, relleno solo de lo oído en directo, corte de rutas abusivas, alias propios |
| `dupe`, `limit`, `cad` | Ventana de duplicados (s), repeticiones por minuto, escuchar antes de emitir |
| `wdt` | Vigilancia: 1 (de serie) o 0. El cambio vale tras `save` y `reboot` |
| `rxwd` | Minutos sin oír nada tras los que se reinicia la radio: 60 de serie, de 10 a 1440, 0 = nunca |
| `sleep` | Ahorro de energía: 1 (de serie) o 0 |

Las reglas del digipeater son las mismas del iGate APRS LoRa+ (WIDEn-N, duplicados, límite por minuto). `show` y `status` avisan si la frecuencia queda fuera de la banda de tu región o en un segmento de satélites o balizas.

## Desatendido: vigilancia y ahorro de energía

Los dos vienen activados de serie; no hay que tocar nada. *Sin probar en hardware ni medir el consumo.*

- **Vigilancia** (`wdt`): el temporizador de vigilancia del nRF52 reinicia el equipo si el programa pasa 60 s colgado. Una vez en marcha no se puede parar: `set wdt 0`, `save` y `reboot` para quitarla.
- **Radio** (`rxwd`): si pasan 60 minutos sin oír nada, la radio se vuelve a configurar (son unos milisegundos). Si la radio deja de contestar, se reintenta cada 30 s y a los 10 minutos se reinicia el equipo. En un sitio con muy poco tráfico puedes subirlo (`set rxwd 240`) o quitarlo (`set rxwd 0`).
- **Ahorro** (`sleep`): el procesador duerme y lo despierta la radio al llegar un paquete; el LED no parpadea al recibir. **La radio sigue siempre a la escucha**, así que no se pierde nada, y es ella la que marca el consumo: unos 5 mA en recepción. Los receptores LoRa necesitan 8 símbolos de preámbulo y los trackers APRS mandan justo 8, así que no se puede apagar la radio a ratos sin perder paquetes.
- **Con el USB conectado** el equipo no duerme, para que la consola responda. El ahorro se nota alimentado por batería o placa solar.

`status` enseña el tiempo en marcha, el motivo del último reinicio (`watchdog`, `software`, `reset button`, `power on`), si la vigilancia está activa y cuántas veces se ha reiniciado la radio.

Para actualizar el firmware usa el **doble reset**: ese reinicio para la vigilancia mientras copias el `.uf2`.

## Lo que no tiene todavía

Configurador web por USB (validaría el indicativo él solo), pantalla OLED y lectura de batería.

---

# APRS LoRa+ Digi for FakeTec (nRF52840)

A **standalone** APRS LoRa digipeater for the [FakeTec](https://github.com/gargomoma/fakeTec_pcb) and other "ProMicro DIY" boards of the Meshtastic community: an nRF52840 ProMicro / SuperMini / nice!nano with an SX1262 or SX1268 LoRa module. It has no WiFi and no Internet: **digipeater and own beacon only**, no iGate and no WebUI. In exchange it draws very little power, which makes it a good fit for a solar digipeater.

> **Not tested on hardware.** It builds and the rules pass their tests on a PC, but it has not been seen running on a board.

## Before you build: the module's frequency

The usual FakeTec modules, **HT-RA62** and **RA-01SH**, are **868 / 915 MHz** parts. APRS LoRa in Europe is on **433.775 MHz**, where those modules do not work. For 433 MHz you need a module for that band with the same footprint, for instance the **RA-01S** (SX1268) or an **E22-400M22S**. In IARU Region 2, a 915 MHz module works for the 33 cm band.

433 MHz modules checked on paper (both carry an SX1268):

| Module | Oscillator | Antenna switch | Setting |
|---|---|---|---|
| **RA-01S** | Crystal | Internal | None: the firmware falls back to crystal by itself (`tcxo 0` saves the attempt) |
| **E22-400M22S** | TCXO | External | `tcxo 1.8`. The board must have **DIO2 tied to TXEN** and RXEN on P0.17; without that bridge the module receives but does not transmit |

The firmware detects by itself whether the chip is an SX1262 or an SX1268 and, if the module has no TCXO, falls back to crystal.

## Install

1. Download `aprs-lora-plus-digi-faketec.uf2` (artifact of the *nRF52 digipeater* build in GitHub Actions).
2. Plug the board in over USB and press **reset twice quickly**: a USB drive shows up (`NICENANO` or similar).
3. Drag the `.uf2` onto that drive. The board restarts with the new firmware.

If the board has an old bootloader, update it first as the FakeTec documentation explains.

## Configure

Over the USB serial port, at 115200 baud, with any terminal. Type `help`. The commands and settings are the ones in the tables above: `show`, `set <name> <value>`, `save`, `status`, `beacon`, `carrier`, `factory`, `reboot`.

**Without a validated callsign (`validated` and `dmrid`) the device only receives.** `NOCALL` and `N0CALL` are not accepted as a callsign, and `set path` refuses a path no digipeater repeats (`RELAY`, `WIDE`, `TRACE`, `WIDE2` with no hops) or one with APRS-IS elements; with more than 2 hops, `status` warns. The digipeater rules are the same as in the APRS LoRa+ iGate (WIDEn-N, duplicates, per-minute limit). `show` and `status` warn when the frequency is outside your region's band or inside a satellite or beacon segment.

## Unattended: watchdog and power saving

Both are on by default; nothing to set. *Not tested on hardware and the current draw has not been measured.*

| Setting | Value |
|---|---|
| `wdt` | Watchdog: 1 (default) or 0. Takes effect after `save` and `reboot` |
| `rxwd` | Minutes of silence before the radio is restarted: 60 by default, 10 to 1440, 0 = never |
| `sleep` | Power saving: 1 (default) or 0 |

- **Watchdog** (`wdt`): the nRF52 watchdog timer restarts the device if the program hangs for 60 s. Once started it cannot be stopped: `set wdt 0`, `save` and `reboot` to remove it.
- **Radio** (`rxwd`): after 60 minutes without hearing anything the radio is set up again (a few milliseconds). If the radio stops answering it is retried every 30 s and after 10 minutes the device restarts.
- **Saving** (`sleep`): the CPU sleeps and the radio wakes it when a packet arrives; the LED does not blink on reception. **The radio keeps listening all the time**, so nothing is missed, and it sets the consumption: about 5 mA in receive. LoRa receivers need 8 preamble symbols and APRS trackers send exactly 8, so the radio cannot be switched off part of the time without losing packets.
- **With USB connected** the device stays awake so the console answers. The saving shows on battery or solar power.

`status` shows the uptime, the reason of the last reset (`watchdog`, `software`, `reset button`, `power on`), whether the watchdog is running and how many times the radio was restarted.

Update the firmware with the **double reset**: that reset stops the watchdog while you copy the `.uf2`.

## Not there yet

A web configurator over USB (it would validate the callsign by itself), OLED display and battery reading.
