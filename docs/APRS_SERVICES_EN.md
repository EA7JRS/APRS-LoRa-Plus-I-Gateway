# APRS message services through the iGate

APRS information services (Winlink APRSLink, SMSGTE, WXBOT, WHO-IS…) are automatic Internet stations you write to with an **APRS message** addressed to a special callsign. The iGate needs nothing specific: they work through any iGate that passes traffic **from RF to the Internet and from the Internet to RF**. This document explains what must be enabled and lists the APRSLink commands.

*Español: [SERVICIOS_APRS.md](SERVICIOS_APRS.md)*

## How a message travels

1. Your tracker sends a message over RF to, for example, `WLNK-1`.
2. The iGate hears it and gates it to APRS-IS unmodified.
3. The service answers with another APRS message addressed to your callsign.
4. The APRS-IS server delivers it to the iGate, which transmits it on RF in third-party format because it heard you recently.

## What the iGate needs

In the Web UI, **iGate (APRS-IS)** section:

| Setting | Value |
|---|---|
| Connect to APRS-IS | on, with the passcode of the callsign |
| Messages to heard stations | **on** |
| Heard within (min) | 60 by default; your station must have been heard within that time |
| Max hops of the station | 2 by default; 0 = only when you are heard direct |
| IS→RF packets per minute | 6 by default; a long reply arrives as several messages |

And in **Radio & formats**, transmit enabled. The **Config check** page warns when one of these is missing.

## What your station needs

- At least one position beacon heard by the iGate.
- Always the same callsign-SSID: the reply comes back to that exact callsign.
- Numbered messages (`{nn`) so that they are acknowledged, as the APRS LoRa+ trackers do.

## Winlink APRSLink (`WLNK-1`)

A gateway between APRS and Winlink e-mail: read, reply to and send short e-mails from the tracker. You need an existing Winlink account.

### Logging in

1. Send any text to `WLNK-1`. It answers with a **three-digit challenge**; each digit is a position in your password.
2. Reply with **six characters**: the three password characters at those positions plus any three others, in any order.
3. The session lasts about two hours. `B` or `BYE` ends it earlier.

### Commands

| Command | What it does |
|---|---|
| `H` or `?` | Brief help. `?` followed by a command gives its help, e.g. `?L` |
| `L` | Lists up to 5 pending messages; other commands use that number |
| `R#` | Reads message number #. Example: `R2` |
| `Y#` | Replies to message number # |
| `SP address subject` | Starts a new e-mail. Each following APRS message is one line of the body |
| `P` | Plays back the lines written so far |
| `/EX` | Sends the e-mail being composed |
| `SMS address text` | Sends a one-line message |
| `A alias=address` | Creates or changes an alias. `A alias=` deletes it |
| `AL` | Lists your aliases |
| `F# address` | Forwards message number # (1 to 5) |
| `K#` | Marks message number # as deleted |
| `G#` | Closest active RMS Packet gateways (# = how many; default 1) |
| `I` | Information about APRSLink |
| `B` or `BYE` | Logs out |

The address can be an e-mail address, a callsign or an alias.

### Mail-waiting notice

With the word `WINLINK` in your beacon comment or status, APRSLink sends you a message when you have unread mail, at most once a day.

### Limits

- Meant for short e-mails: replies are split into several APRS messages and their number is capped.
- On LoRa at SF12 each message keeps the channel busy for several seconds: read short messages only.

## Other services

All are used the same way: a message to the service callsign. List maintained by WB2OSZ in *APRS Information Services*.

| Addressee | What it is for |
|---|---|
| `SMSGTE` | Text messages between APRS and SMS |
| `EMAIL-2` | Sends an APRS message as e-mail |
| `WXBOT` | Brief US National Weather Service forecast |
| `WHO-IS` / `WHO-15` | Callsign lookup |
| `ANSRVR` | Announcement groups |
| `CQSRVR` | First contact between hams with similar interests |
| `ISS` | Next ISS pass over your last position |
| `APSPOT`, `DAGA` | Self-spotting for activations (SOTA and similar) |
| `NTSGTE` | Radiograms to the National Traffic System |
| `WTSAPP`, `APRSPH` | Messaging gateways |

`QRU` (local information: hospitals, repeaters, clubs…) is meant for local RF servers, not for the Internet.

## Sources

- Winlink, *APRSLink*: https://winlink.org/APRSLink
- SA7SKY, *APRSlink commands* (2022): https://privat.bahnhof.se/wb758759/documents/APRSlink-commands.pdf
- WB2OSZ, *APRS Information Services*: https://github.com/wb2osz/aprsspec
