# APRS LoRa+ iGate · Quick guide

*Español: [GUIA_RAPIDA.md](GUIA_RAPIDA.md) · Full manual: [MANUAL_EN.md](MANUAL_EN.md)*

1. **Install** from https://ea7jrs.github.io/APRS-LoRa-Plus/install/#gateway (Chrome or Edge, board over USB, device *Gateway*).
2. **Join** the `NOCALL-10-AP` WiFi (password `1234567890`) and open http://192.168.4.1.
3. **Station:** callsign with SSID (`-10` iGate, `-1` to `-4` digipeater) and position.
4. **Connectivity:** your WiFi network.
5. **iGate (APRS-IS):** passcode. The server is chosen from your position.
6. **Save.** The board reboots and joins your WiFi.
7. Open the IP shown on the board's display and, in **Station**, press **Validate at radioid.net**. Save again. Until validated, the board only receives.
8. **Digipeater** (optional): *Fill-in* for a low station, *Full* for one with good coverage.
9. Look at **Config check**: no error should remain.

For Internet messages to reach stations on RF: *Messages to heard stations* and transmit enabled.
