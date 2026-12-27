# APRS LoRa+ iGate · User manual

Version 5.5.16 · © 2026 Manuel - EA7JRS · GPL-3.0 · *Español: [MANUAL_ES.md](MANUAL_ES.md)*

> **Preliminary version.** The firmware builds for every board and its rules engine passes the PC tests, but it has not been tested on hardware yet. Use it knowing it may have bugs, and report them in the repository.

## 1. What it is

An APRS iGate and digipeater for ESP32 boards with a LoRa radio. It does three things:

- **Digipeater:** repeats on RF the APRS packets it hears, following the WIDEn-N rules.
- **iGate, RF to Internet:** gates what it hears on RF to the APRS-IS network.
- **iGate, Internet to RF:** transmits Internet messages addressed to stations it heard recently.

It is configured from its own web page (Web UI), in Spanish or English.

## 2. Installing

1. Open **https://ea7jrs.github.io/APRS-LoRa-Plus/install/#gateway** with Chrome or Edge on a computer.
2. Connect the board over USB, choose **Gateway**, press *Detect board* (or pick your board from the list) and install.
3. Any configuration already stored in the board is kept.

The boards are the project's 54 ESP32 variants (LilyGO T-Beam, T-Beam Supreme, LoRa32, T3S3 and T-Deck; Heltec V2, V3, V4, Wireless Stick, Wireless Tracker and Wireless Paper; RAK3112 and RAK3312; QRP Labs LightGateway; XIAO ESP32-S3 with Wio SX1262; home-built boards with SX1278 or Ebyte E22 / E32 / E220).

## 3. First start

1. When it boots with no WiFi configured, the board creates its own access point: **`NOCALL-10-AP`**, password **`1234567890`**.
2. Join it with a phone or computer and open **http://192.168.4.1**.
3. In **Station**, enter your callsign with SSID (see section 5) and your position.
4. In **Connectivity**, add your WiFi network.
5. In **iGate (APRS-IS)**, enter the passcode of your callsign.
6. Press **Save**. The board reboots and joins your WiFi.
7. Open it again at the IP your network gave it (shown on the board's display) and **validate the callsign** (section 4). Until then the board only receives.

## 4. Callsign validation (DMR ID / CCS7)

In **Station**, type the **DMR ID / CCS7** (7 digits) of your callsign and press *Validate*: it is accepted only if radioid.net has that ID for that exact callsign, the same check as the Android app. The browser asks and, if it has no Internet (phone joined only to the device's own WiFi), the device itself asks with its own connection and stores the result. **Validation is permanent**: it is stored and neither expires nor is asked again; it is lost only if you change the callsign.

- **Until validated, the device only receives:** no RF transmission and no APRS-IS connection.
- Validation goes with the callsign, ignoring the SSID. Changing the callsign requires validating again.
- The browser needs Internet access for the lookup: do it with the board on your WiFi, not from its access point.
- If your callsign has no DMR ID, you can request one for free at radioid.net.

## 5. Station: callsign, SSID and symbol

The SSID tells what kind of station it is, per the APRS recommendation:

| SSID | Use |
|---|---|
| -10 | iGates and Internet stations |
| -1 to -4, -15 | additional station: digipeater, weather… |
| -13 | weather station |
| -0 | primary fixed station |

The **symbol** is chosen automatically from the SSID and the enabled functions, and the Web UI shows its icon:

| Station | Symbol |
|---|---|
| -10, iGate with transmit | `L&` LoRa iGate |
| -10, receive-only iGate | `R&` |
| -1 to -4, fill-in digipeater (WIDE1-1) | `1#` |
| -1 to -4, WIDEn-N digipeater with path trapping | `L#` |
| -1 to -4, viscous digipeater | `V#` |
| -1 to -4, digipeater with iGate | `I#` |
| -13, weather station | `/_` |

You can pick another of the symbols valid for your SSID by hand. The **comment** travels with the position; the **status** is a separate packet. Do not put the same text in both: it would be sent twice.

**Board GNSS receiver** (**GPS** section, in the *System* block). Only on the boards that support it (today, the LilyGO T-Beam S3 Supreme, with a u-blox M10 or a Quectel L76K); on the others these cards are not shown. They are the same settings as on the APRS LoRa+ trackers and are sent to the receiver at start-up, with *Use the board GPS* on. The card shows which receiver was detected and, on the L76K, the antenna status.

- **u-blox M10:** constellations (GPS, Galileo, BeiDou, GLONASS, QZSS, SBAS), SBAS options, AssistNow Autonomous, dynamic model, update rate (1 to 10 s), minimum elevation, static hold and pulse output (PPS). Receiver rules: SBAS and QZSS need GPS; BeiDou and GLONASS cannot be on together; *Check* warns before saving.
- **Quectel L76K:** GPS, BeiDou and GLONASS in any combination (QZSS always on; no Galileo or SBAS) and lean NMEA output. It runs at 1 Hz.

For a fixed station, the *Stationary* dynamic model gives a steadier position. The default is the receiver's own (*Portable*).

**Time beacon.** Off by default. With *Time beacon* on, every position beacon carries the UTC time in the APRS format (`@HHMMSSh`). The time comes from the board GPS if it has one in use; otherwise from NTP. With no reliable time the beacon goes out as usual, without it.

With *Beacon at a set time* the device also sends a beacon right at second 0 of the chosen minute: every hour (for instance at minute 0) or once a day at the set time. Times are UTC.

Keep in mind: the stamp has one-second resolution and a LoRa frame takes several seconds on the air, so it is good for setting a clock within a few seconds, not as a standard. The format carries hour, minute and second, but no date.

**Beacon interval (5.5.10).** The minimum is 20 minutes, as channel courtesy: a fixed station does not need to beacon more often. A lower value is raised to 20 on saving.

**PHG / DFS (5.5.10).** In the *PHG / DFS* card the beacon can carry the APRS antenna data extension: *PHG* (power in watts, height above average terrain in feet, gain in dBi and directivity), *PHGR* (the same plus the number of beacons per hour, for coverage studies) or *DFS* (signal strength instead of power, for direction finding). With the extension on, the beacon goes with the uncompressed position, which is where maps read it, and PHGR carries the slash after the rate (`PHG51324/`). The height is the antenna's above the terrain, not the altitude: with 0, 10 ft is announced (up to 5.5.10 the GPS altitude was used). With a weather sensor it is not added: the beacon already carries the weather data.

## 6. Radio

- **Receive and transmit frequency and profile** (LoRa): 433.775 MHz, SF12, CR 4/5 and 125 kHz by default.
- When the transmit frequency differs from the receive one, the device works as a cross-frequency digipeater: it follows the same path rules and, whatever its path would not have it repeat, it still passes to the other frequency with the path used up.
- **CAD** (channel activity detection): listens before transmitting. Leave it on.
- **Power:** whatever your board supports (20–22 dBm without an amplifier).

**IARU region.** Boards are installed anywhere in the world and each region has its own band plan. By default the region is *Automatic*: the device derives it from the station position (1: Europe, Africa and Middle East; 2: Americas; 3: Asia-Pacific) and it follows the position if you change it. You can also set it by hand; if it does not match the one of your position, *Check* says so. The receive and transmit frequency lists show the band-plan channels of that region, the same as on the APRS LoRa+ trackers; for a channel that is not in the list, type the frequency in hertz in the field next to it. *Check* warns when the transmit frequency is outside the amateur band, in the satellite segment (435–438 MHz) or in the beacon segment and, in Region 1, when it is not a digital-communications channel. They are warnings: your national rules prevail.

**Frequency calibration.** Oscillator correction in ppm, from −50 to 50, applied to receive and transmit in every mode; a positive value raises the frequency. APRS LoRa at 125 kHz tolerates an error of hundreds of hertz, but narrow modes do not: APRS FSK and CW beacons need this fine tuning, which is why there is a single value for the whole radio. On SX126x radios the corrected frequency lands within 1 Hz of the requested one. To measure it:

1. Press *Emit carrier 10 s* (SX1262, SX1268 and LLCC68 radios; it needs a validated callsign and transmit enabled and saved). The device emits an unmodulated carrier on the transmit frequency.
2. Measure it with an SDR and note the error: measured frequency minus expected frequency, in hertz.
3. Enter the frequency and the error, press *Apply to ppm* and save.

Measure three times with the device warm and use the average. SX1276 / SX1278 radios cannot emit a continuous carrier: measure one of their beacons with the SDR. The card also shows, for reference, the mean frequency error of the frames received directly; it includes each station's own error, so it is not applied automatically.

**Receive modes.** A single radio: one format and one frequency at a time. In *Radio & formats > Receive modes* you enable what the device listens to:

| Mode | What it is | Radios |
|---|---|---|
| APRS LoRa (main profile) | The frequency and profile of the Web UI | All |
| APRS LoRa · 434.855 SF9 CR 4/7 | The usual second profile | All |
| AIS LoRa / MAPRS · SF9 | The nautical profile of the trackers and the MAPRS transponder: the main profile frequency, SF9, CR 4/5 | All |
| APRS FSK (G3RUH) | AX.25 over G3RUH at 9600 or 4800 Bd; it also receives FX.25 and IL2P | SX1262 / SX1268 only |
| CW beacons with locator | Morse on one frequency; decodes "VVV DE ED7YAA IM76HR" | SX1262 / SX1268 only |

- With **a single mode** listening is fixed. With **several**, the radio moves from one to the next after each one's dwell time (scan) and, while on one, misses what arrives on the others. *Return to the main mode* puts the main one between the others.
- **Transmissions always go out in the main mode**: beacons, digipeater and Internet-to-RF messages. What is received in the other modes is gated to APRS-IS (it can be turned off per format in *iGate*) and goes to the TNC and MQTT, but it is not repeated on RF.
- **APRS FSK (G3RUH)**: 9600 Bd or 4800 Bd (the same format at half speed: the trackers' FSK 4800 profile, the T-TWR Plus and the DM-32 with WAVE-X+). Changing the *Bit rate* sets its deviation and RX bandwidth: 3 kHz and 39 kHz at 9600, 1.2 kHz and 14.6 kHz at 4800 (what the DM-32 sends and what the tracker sets when 4800 is chosen); if the sender uses another deviation, adjust it. *RX bandwidth* only offers the widths the SX126x accepts (a value typed by hand in the JSON is moved to the nearest one). The radio delivers the bits in 255-byte blocks (212 ms at 9600, 425 ms at 4800). They are read by a task woken by the radio itself, so that no bits are lost between one block and the next; if the radio does not chain the blocks by itself, the device notices and re-arms it after each one (it says so in the log). It is not a dedicated modem: a frame that falls right on a block change may be lost. Before transmitting in FSK the channel is checked by signal level (*FSK busy-channel threshold*).
- **CW beacons with locator**: each beacon with a callsign and a locator appears on the Dashboard and the map (as `CW-CALLSIGN`, at the centre of its square), goes to PSK Reporter if enabled and, if ticked under *iGate*, to APRS-IS as an object. The same station is announced at most every 10 minutes. Receive only.
- If the only active mode is CW, the device only listens: it sends no beacons and does not digipeat.
- SSDV images are not received: an unattended iGate or digipeater does not need them and they would take up memory.
- With the digipeater's maximum power saving only APRS LoRa is received.

**Satellites (boards with 8 MB of flash or more only).** On boards with an SX1262 / SX1268 radio and 8 MB or more, the iGate can listen to the satellite AX.25 digipeaters that downlink on 70 cm at 9600 bd. Enable it under *iGate > Satellites*.

- The device downloads the orbital data (the same file the tracker publishes), works out the passes over the station and, while the satellite is above the *minimum elevation*, puts the radio on its downlink and corrects the Doppler shift. When the pass ends it returns to its normal mode. The station's beacons and digipeater keep going out.
- By default it listens to the satellites that announce a digipeater (today CROCUBE, GRBBETA, KOSTKA and LASARSAT). You can add others by name or exclude some.
- It needs Internet for the orbital data (renewed automatically), correct time (NTP or GPS) and the station position.
- The Dashboard shows the satellites followed, their elevation, the next pass and, during a pass, the frequency with its Doppler shift. What is received appears in the packet list as `SAT` and, if ticked, is gated to APRS-IS; it is not repeated on RF.
- **Limits**: receive only. The ISS and the other 145.825 MHz satellites are out of reach (2 m, AFSK 1200). While a pass lasts (a few minutes) the radio does not listen to APRS LoRa. With a vertical antenna only the high passes will get in.
- Boards: Heltec V3 / V3.2 / V4, Wireless Stick, Stick Lite V3, Wireless Paper, Wireless Tracker and Vision Master E290; T-Beam Supreme; T-Beam 1W; XIAO ESP32-S3 with Wio SX1262; QRPLabs LightGateway and LightGateway Plus; RAK3112 and RAK3312.

**8 MB partition table.** Those 17 boards move to their own partition table, with two firmware slots of 3.19 MB instead of 1.92 MB.

- A board already installed **keeps working and updating through the Web UI** with its old table for as long as the firmware fits in 1.92 MB.
- The new table is written when installing over USB with the web installer. That step erases the configuration: beforehand, under *Device*, press *Download configuration*; after installing, *Restore*, choose the file and press *Save*.
- Later updates, through the Web UI or automatic, do not touch the configuration.

**Tracker beacons through WSJT-X.** The device can listen over UDP to what a WSJT-X on your network decodes and show on the Dashboard and the map the FT8, FT4, WSPR and FST4W beacons of the trackers, with distance and bearing worked out from the locator. Enable it under *iGate > Tracker beacons through WSJT-X*.

- In WSJT-X: *Settings > Reporting > UDP Server* = the iGate's IP and the port (2237 by default).
- If WSJT-X already feeds another program (GridTracker, JTAlert), set a multicast address in both (for example `224.0.0.1`) and enter it in the iGate too.
- WSJT-X does not say which device transmits. So **only** the beacons of the station's own callsign (trackers usually carry the same one) and of the callsigns you enter in the list are shown; everything else WSJT-X decodes is discarded.
- Only decodes that carry a locator are shown (FT8 / FT4 "CQ" messages, and WSPR / FST4W). Each tracker appears once per mode, with the number of times heard.
- Listen only: it does not answer WSJT-X and uploads nothing to APRS-IS.

## 7. iGate (APRS-IS)

**Server.** *Automatic* by default: the regional address of the APRS Tier 2 network for your position (in Spain, `euro.aprs2.net`). You can also set a region, the worldwide `rotate.aprs2.net` or another server.

**RF → Internet.** Everything heard is gated as is, except packets with `NOGATE`, `RFONLY` or `TCPIP` in the path and general queries.

**Internet → RF.**

| Setting | Purpose |
|---|---|
| Messages to heard stations | gates to RF the messages for stations you have heard |
| Objects from the filter | gates to RF the objects and positions your filter lets in |
| Heard within (min) | how long a station is "remembered" (60 by default) |
| Max hops of the station | 0 = heard direct only; 2 by default |
| IS→RF packets per minute | transmit limit (6 by default) |
| Sender position after its message | also gates the next position of whoever wrote |

*Messages to heard stations* is what message services (Winlink APRSLink, SMSGTE, WXBOT…) need: see [APRS_SERVICES_EN.md](APRS_SERVICES_EN.md).

**PSK Reporter.** Ready to send received CW beacons; it will become active when the firmware includes the CW receiver.

## 8. Digipeater

| Mode | What it repeats |
|---|---|
| Off | nothing |
| Fill-in | `WIDE1-1` only and, by default, only stations heard direct |
| Full | `WIDEn-N` up to the chosen largest N (WIDE2 by default) |
| Only with my callsign | only packets naming it in the path |

Channel protection:

- **Duplicate window** (30 s): the same packet is not repeated twice.
- **Viscous delay** (0 = off): waits a few seconds and repeats only if no other digipeater did.
- **Repeats per minute** and **per station**.
- **Trap abusive paths:** a `WIDE7-7` is repeated once and its path is used up.
- **Blacklist** of callsigns.
- **Transmit queue** with a cap (16 packets) and expiry: a repeated packet that could not go out within 30 s is dropped, as it would arrive too late. Messages and acks go first, then the rest, and your own beacons last.

Your own callsign and the aliases you set are repeated in every mode. With a tactical callsign, what was sent with the real callsign is not repeated either.

## 9. Emergencies

When a Mic-E packet with the "Emergency" status arrives, the device highlights it in red on the Dashboard, shows it on its display and, if you use MQTT, publishes it to `<topic>/emergency`. The packet is still digipeated and gated as usual.

## 10. Dashboard: signal, distance and records

The **Last packets** table of the Dashboard shows, for every frame received:

- **S**: the S-meter of the signal, on the same scale as the APRS LoRa+ trackers (S9 = −93 dBm, 6 dB per S unit; above that, "S9+dB"). RSSI and SNR follow as figures.
- **Dist.** and **Bearing**: distance in kilometres and bearing (degrees and compass point) from your station to the sender. The sender must have sent its position and yours must be set in **Station**; otherwise it shows "–".
- **DX**: marks the station that holds the distance record of its mode. "▲" is the farthest in the list without reaching the stored record. "via" means the frame came through a digipeater: its distance is shown but it does not count for the record.

Above it, the **Distance record by mode** card keeps the farthest station heard **directly** in each mode, with callsign, distance, bearing, signal, date and time. Each record has its own reset link.

Two things to know:

- Records are stored **in the browser**, not in the device: on another phone or computer they start from zero.
- With the current firmware there is only a LoRa record; the other modes will appear when the device receives them (section 14).

Distance and bearing are great-circle values, with the same formula as the rest of the ecosystem (`geo` of the common formulas).

## 11. Connectivity

- **WiFi:** several networks; own access point when none is found.
- **Time (NTP).**
- **KISS TNC:** over TCP (port 8001) or USB, for APRSDroid, Xastir, YAAC or aprx.
- **MQTT** and **Syslog.**

## 12. Config check

The **Config check** page reviews the configuration before saving: callsign, SSID and symbol, position, passcode, in-band frequencies, long paths, digipeater without transmit, repeated comment and status… Errors block saving; warnings are only recommendations.

## 13. Updating

- Opening the Web UI checks the published version. When there is a new one, a notice appears on the Dashboard and an *Install* button in **System**: the browser downloads the firmware for your board and hands it to the device.
- **Notice and automatic update** (update card in **System**): with *Notify when a new version is available*, the device itself checks the published version 3 minutes after starting and then every 6 hours. With *Installation: automatic*, it installs the new version by itself inside the time window you choose (local time from NTP; without correct time it does not install). If an installation fails, it does not try again for an hour. The configuration is kept. Tested on a board.
- You can also install a `.bin` file.
- The device only accepts firmware built for its own board.
- The USB web installer is always available.

### Device health

The **Device health** card in **System** shows what to keep an eye on in an unattended station:

- **Last restart** and its cause: power-on, requested restart, firmware crash, watchdog or supply voltage drop. Any cause other than power-on or a requested restart is shown in yellow.
- **Main loop watchdog**: if the program hangs for more than 60 s, the device restarts by itself. It is off in Ultra Eco, where the device sleeps between packets.
- **Free memory**, the lowest since boot and the largest free block. If the largest block drops below 16 kB it is shown in yellow.
- **Transmit queue**: packets waiting, peak, expired and dropped for lack of room.

## 14. Still to come

- On-air testing of the new receive modes (FSK, CW) and of scanning.
- Directed queries (`?APRSD`, `?APRSS`, `?APRST`).

## 15. Credits

Based on LoRa APRS iGate by Ricardo Guzman (CA2RXU). Details in [CREDITS.md](../CREDITS.md).
