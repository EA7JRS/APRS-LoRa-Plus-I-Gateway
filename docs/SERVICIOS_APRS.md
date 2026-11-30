# Servicios por mensaje APRS a través del iGate

Los servicios de información de APRS (Winlink APRSLink, SMSGTE, WXBOT, WHO-IS…) son estaciones automáticas de Internet a las que se escribe con un **mensaje APRS** dirigido a un indicativo especial. No hace falta nada específico en el iGate: funcionan con cualquier iGate que pase tráfico **de radio a Internet y de Internet a radio**. Este documento explica qué tiene que estar activado y recoge las órdenes de APRSLink.

*English: [APRS_SERVICES_EN.md](APRS_SERVICES_EN.md)*

## Cómo viaja un mensaje

1. Tu tracker manda por radio un mensaje a, por ejemplo, `WLNK-1`.
2. El iGate lo oye y lo sube a APRS-IS sin modificarlo.
3. El servicio contesta con otro mensaje APRS dirigido a tu indicativo.
4. El servidor APRS-IS se lo entrega al iGate, y este lo emite por radio en formato de terceros porque te ha oído hace poco.

## Qué necesita el iGate

En la WebUI, sección **iGate (APRS-IS)**:

| Ajuste | Valor |
|---|---|
| Conectar a APRS-IS | activado, con el passcode del indicativo |
| Mensajes a estaciones oídas | **activado** |
| Oída en los últimos (min) | 60 de serie; tu estación ha de haberse oído dentro de ese plazo |
| Saltos máximos de la estación | 2 de serie; 0 = solo si se te oye en directo |
| Paquetes IS→RF por minuto | 6 de serie; una respuesta larga llega en varios mensajes |

Y en **Radio y formatos**, la transmisión activada. La página **Comprobar** avisa si falta alguna de estas condiciones.

## Qué necesita tu estación

- Haber emitido al menos una baliza de posición que el iGate haya oído.
- Usar siempre el mismo indicativo-SSID: la respuesta vuelve a ese indicativo exacto.
- Mensajes con número (`{nn`) para que haya acuse de recibo, como hacen los trackers APRS LoRa+.

## Winlink APRSLink (`WLNK-1`)

Pasarela entre APRS y el correo de Winlink: leer, contestar y enviar correos cortos desde el tracker. Hace falta tener ya una cuenta de Winlink.

### Entrar

1. Manda cualquier texto a `WLNK-1`. Contesta con un **reto de tres cifras**; cada cifra es una posición de tu contraseña.
2. Responde con **seis caracteres**: los tres de tu contraseña que están en esas posiciones y otros tres cualesquiera, en el orden que quieras.
3. La sesión dura unas dos horas. `B` o `BYE` la cierran antes.

### Órdenes

| Orden | Qué hace |
|---|---|
| `H` o `?` | Ayuda breve. `?` seguido de una orden da su ayuda, p. ej. `?L` |
| `L` | Lista hasta 5 mensajes pendientes; las demás órdenes usan ese número |
| `R#` | Lee el mensaje número #. Ejemplo: `R2` |
| `Y#` | Contesta al mensaje número # |
| `SP dirección asunto` | Empieza un correo nuevo. Cada mensaje APRS siguiente es una línea del texto |
| `P` | Repite las líneas escritas hasta ahora |
| `/EX` | Envía el correo que se está escribiendo |
| `SMS dirección texto` | Envía un mensaje de una sola línea |
| `A alias=dirección` | Crea o cambia un alias. `A alias=` lo borra |
| `AL` | Lista tus alias |
| `F# dirección` | Reenvía el mensaje número # (1 a 5) |
| `K#` | Marca como borrado el mensaje número # |
| `G#` | Pasarelas RMS Packet activas más cercanas (# = cuántas; 1 de serie) |
| `I` | Información sobre APRSLink |
| `B` o `BYE` | Cierra la sesión |

La dirección puede ser un correo, un indicativo o un alias.

### Aviso de correo pendiente

Si pones la palabra `WINLINK` en el comentario o en el estado de tu baliza, APRSLink te manda un mensaje cuando tienes correo sin leer, como mucho una vez al día.

### Límites

- Pensado para correos cortos: las respuestas se parten en varios mensajes APRS y su número está limitado.
- En LoRa a SF12 cada mensaje ocupa el canal varios segundos: mejor leer solo mensajes breves.

## Otros servicios

Todos se usan igual: un mensaje al indicativo del servicio. Lista mantenida por WB2OSZ en *APRS Information Services*.

| Destinatario | Para qué sirve |
|---|---|
| `SMSGTE` | Mensajes de texto entre APRS y SMS |
| `EMAIL-2` | Envía un mensaje APRS como correo electrónico |
| `WXBOT` | Previsión breve del servicio meteorológico de EE. UU. |
| `WHO-IS` / `WHO-15` | Datos de un indicativo |
| `ANSRVR` | Grupos de anuncios |
| `CQSRVR` | Primer contacto entre aficionados con intereses comunes |
| `ISS` | Próximo paso de la ISS sobre tu última posición |
| `APSPOT`, `DAGA` | Auto-anuncio de activaciones (SOTA y similares) |
| `NTSGTE` | Radiogramas hacia el National Traffic System |
| `WTSAPP`, `APRSPH` | Pasarelas de mensajería |

`QRU` (información local: hospitales, repetidores, clubes…) está pensado para servidores locales por radio, no para Internet.

## Fuentes

- Winlink, *APRSLink*: https://winlink.org/APRSLink
- SA7SKY, *APRSlink commands* (2022): https://privat.bahnhof.se/wb758759/documents/APRSlink-commands.pdf
- WB2OSZ, *APRS Information Services*: https://github.com/wb2osz/aprsspec
