# APRS LoRa+ iGate · Manual de usuario

Versión 5.5.14 · © 2026 Manuel - EA7JRS · GPL-3.0 · *English: [MANUAL_EN.md](MANUAL_EN.md)*

> **Versión preliminar.** El firmware compila para todas las placas y su motor de reglas pasa las pruebas en PC, pero todavía no se ha probado en hardware. Úsalo sabiendo que puede tener fallos y cuéntalos en el repositorio.

## 1. Qué es

Un iGate y digipeater APRS para placas ESP32 con radio LoRa. Hace tres cosas:

- **Digipeater:** repite por radio los paquetes APRS que oye, con las reglas WIDEn-N.
- **iGate de radio a Internet:** sube a la red APRS-IS lo que oye por radio.
- **iGate de Internet a radio:** emite por radio los mensajes de Internet dirigidos a estaciones que ha oído hace poco.

Se configura desde su página web (WebUI), en español o inglés.

## 2. Instalar

1. Abre **https://ea7jrs.github.io/APRS-LoRa-Plus/install/#gateway** con Chrome o Edge en un ordenador.
2. Conecta la placa por USB, elige **Gateway**, pulsa *Detectar placa* (o elige tu placa en la lista) e instala.
3. La configuración que ya hubiera en la placa se conserva.

Las placas son las 54 variantes ESP32 del proyecto (LilyGO T-Beam, T-Beam Supreme, LoRa32, T3S3 y T-Deck; Heltec V2, V3, V4, Wireless Stick, Wireless Tracker y Wireless Paper; RAK3112 y RAK3312; QRP Labs LightGateway; XIAO ESP32-S3 con Wio SX1262; montajes propios con SX1278 o Ebyte E22 / E32 / E220).

## 3. Primera puesta en marcha

1. Al arrancar sin WiFi configurada, la placa crea su propio punto de acceso: **`NOCALL-10-AP`**, clave **`1234567890`**.
2. Conéctate a él con el móvil o el ordenador y abre **http://192.168.4.1**.
3. En **Estación**, escribe tu indicativo con SSID (ver el apartado 5) y tu posición.
4. En **Conectividad**, añade tu red WiFi.
5. En **iGate (APRS-IS)**, escribe el passcode de tu indicativo.
6. Pulsa **Guardar**. La placa se reinicia y se une a tu WiFi.
7. Entra de nuevo por la IP que le haya dado tu red (sale en la pantalla de la placa) y **valida el indicativo** (apartado 4). Hasta entonces la placa solo recibe.

## 4. Validación del indicativo (DMR ID / CCS7)

En **Estación**, escribe el **DMR ID / CCS7** (7 cifras) de tu indicativo y pulsa *Validar*: solo se acepta si radioid.net tiene ese identificador para ese indicativo exacto, la misma comprobación que la app Android. La consulta la hace el navegador y, si no tiene Internet (móvil conectado solo al WiFi del equipo), la hace el propio equipo con su conexión y la guarda él. **La validación es permanente**: queda guardada y no caduca ni se vuelve a consultar; solo se pierde si cambias el indicativo.

- **Sin validar, el equipo solo recibe:** no transmite por radio ni se conecta a APRS-IS.
- La validación va con el indicativo, sin contar el SSID. Si cambias de indicativo hay que validar otra vez.
- El navegador necesita Internet para consultar la base: hazlo con la placa ya en tu WiFi, no desde su punto de acceso.
- Si tu indicativo no tiene DMR ID, se pide gratis en radioid.net.

## 5. Estación: indicativo, SSID y símbolo

El SSID dice qué tipo de estación es, según la recomendación de APRS:

| SSID | Uso |
|---|---|
| -10 | iGates y estaciones de Internet |
| -1 a -4, -15 | estación adicional: digipeater, meteo… |
| -13 | estación meteorológica |
| -0 | estación principal fija |

El **símbolo** se elige solo a partir del SSID y de lo que tengas activado, y la WebUI muestra su icono:

| Estación | Símbolo |
|---|---|
| -10, iGate con transmisión | `L&` iGate LoRa |
| -10, iGate solo de recepción | `R&` |
| -1 a -4, digipeater de relleno (WIDE1-1) | `1#` |
| -1 a -4, digipeater WIDEn-N con corte de rutas | `L#` |
| -1 a -4, digipeater viscoso | `V#` |
| -1 a -4, digipeater con iGate | `I#` |
| -13, estación meteorológica | `/_` |

Puedes elegir a mano otro de los símbolos válidos para tu SSID. El **comentario** va con la posición; el **estado** es un paquete aparte. No pongas el mismo texto en los dos: se emitiría dos veces.

**Receptor GNSS de la placa** (sección **GPS**, dentro del bloque *Sistema*). Solo en las placas que lo admiten (hoy, la LilyGO T-Beam S3 Supreme, con u-blox M10 o Quectel L76K); en las demás estas tarjetas no aparecen. Son los mismos ajustes que en los trackers APRS LoRa+ y se envían al receptor al arrancar, con *Usar el GPS de la placa* activado. La tarjeta muestra qué receptor se ha detectado y, en el L76K, el estado de la antena.

- **u-blox M10:** constelaciones (GPS, Galileo, BeiDou, GLONASS, QZSS, SBAS), opciones de SBAS, AssistNow Autonomous, modelo dinámico, cadencia (de 1 a 10 s), elevación mínima, retención en estático y salida de pulso (PPS). Reglas del receptor: SBAS y QZSS necesitan GPS; BeiDou y GLONASS no pueden ir a la vez; *Comprobar* lo avisa antes de guardar.
- **Quectel L76K:** GPS, BeiDou y GLONASS en cualquier combinación (QZSS siempre activo; sin Galileo ni SBAS) y salida NMEA reducida. Funciona a 1 Hz.

Para una estación fija, el modelo dinámico *Estacionario* da una posición más estable. De serie se deja el del receptor (*Portátil*).

**Baliza horaria.** Apagada de serie. Con *Baliza horaria* activada, cada baliza de posición lleva la hora UTC en el formato de APRS (`@HHMMSSh`). La hora sale del GPS de la placa si lo tiene y está en uso; si no, de NTP. Sin hora fiable la baliza sale como siempre, sin hora.

Con *Baliza a una hora fija* el equipo emite además una baliza justo en el segundo 0 del minuto elegido: cada hora (por ejemplo, en el minuto 0) o una vez al día a la hora indicada. Las horas son UTC.

A tener en cuenta: la marca llega al segundo y una trama LoRa tarda varios segundos en el aire, así que sirve para poner un reloj en hora con pocos segundos de error, no como patrón. El formato lleva hora, minuto y segundo, pero no la fecha.

**Intervalo de baliza (5.5.10).** El mínimo es de 20 minutos, por etiqueta del canal: una estación fija no necesita balizar más a menudo. Un valor menor se sube a 20 al guardar.

**PHG / DFS (5.5.10).** En la tarjeta *PHG / DFS* la baliza puede llevar la extensión de datos APRS de la antena: *PHG* (potencia en vatios, altura sobre el terreno medio en pies, ganancia en dBi y directividad), *PHGR* (lo mismo más el número de balizas por hora, para los estudios de cobertura) o *DFS* (intensidad de señal en lugar de la potencia, para radiogoniometría). Con la extensión activa la baliza va con la posición sin comprimir, que es donde los mapas la leen, y el PHGR lleva la barra tras la tasa (`PHG51324/`). La altura es la de la antena sobre el terreno, no la altitud: con 0 se anuncian 10 pies (hasta la 5.5.10 se tomaba la altitud del GPS). Con sensor meteorológico no se añade: la baliza ya lleva los datos del tiempo.

## 6. Radio

- **Frecuencia y perfil de recepción y de transmisión** (LoRa): 433,775 MHz, SF12, CR 4/5 y 125 kHz de serie.
- Si la frecuencia de transmisión es distinta de la de recepción, el equipo trabaja como digipeater de frecuencia cruzada: sigue las mismas reglas de ruta y, lo que no tendría que repetir por su ruta, lo pasa igualmente a la otra frecuencia con la ruta ya gastada.
- **CAD** (detección de actividad): escucha el canal antes de transmitir. Déjalo activado.
- **Potencia:** la que admita tu placa (20–22 dBm sin amplificador).

**Región IARU.** Las placas se instalan en cualquier parte del mundo y cada región tiene su plan de banda. De serie la región es *Automática*: el equipo la deduce de la posición de la estación (1: Europa, África y Oriente Medio; 2: América; 3: Asia-Pacífico) y cambia sola si cambias la posición. También puedes fijarla a mano; si no coincide con la de tu posición, *Comprobar* lo avisa. Las listas de frecuencia de recepción y de emisión muestran los canales del plan de banda de esa región, los mismos que en los trackers APRS LoRa+; para un canal que no esté en la lista, escribe la frecuencia en hercios en el campo de al lado. *Comprobar* avisa si la emisión queda fuera de la banda de aficionado, en el segmento de satélites (435–438 MHz) o en el de balizas, y, en la Región 1, si no es un canal de comunicaciones digitales. Son avisos: las normas de tu país mandan.

**Calibración de frecuencia.** Corrección del oscilador en ppm, de −50 a 50, aplicada a la recepción y a la emisión de todos los modos; con un valor positivo la frecuencia sube. APRS LoRa a 125 kHz tolera bien un error de cientos de hercios, pero los modos estrechos no: APRS FSK y las balizas CW necesitan este ajuste fino, y por eso el valor es único para toda la radio. En las radios SX126x la frecuencia corregida queda a menos de 1 Hz de la pedida. Para medirla:

1. Pulsa *Emitir portadora 10 s* (radios SX1262, SX1268 y LLCC68; hace falta el indicativo validado y la transmisión activa y guardada). El equipo emite una portadora sin modular en la frecuencia de emisión.
2. Mídela con un SDR y anota el error: frecuencia medida menos frecuencia esperada, en hercios.
3. Escribe la frecuencia y el error, pulsa *Aplicar a los ppm* y guarda.

Mide tres veces con el equipo caliente y usa la media. Las radios SX1276 / SX1278 no dan portadora continua: mide una baliza suya con el SDR. La tarjeta enseña además, como orientación, el error medio de frecuencia de las tramas recibidas en directo; incluye el error de cada estación, así que no se aplica solo.

**Modos de recepción.** Una sola radio: un formato y una frecuencia a la vez. En *Radio y formatos > Modos de recepción* se activa lo que el equipo escucha:

| Modo | Qué es | Radios |
|---|---|---|
| APRS LoRa (perfil principal) | La frecuencia y el perfil de la WebUI | Todas |
| APRS LoRa · 434.855 SF9 CR 4/7 | El segundo perfil habitual | Todas |
| AIS LoRa / MAPRS · SF9 | El perfil náutico de los trackers y del transponder MAPRS: la frecuencia del perfil principal, SF9, CR 4/5 | Todas |
| APRS FSK (G3RUH) | AX.25 sobre G3RUH a 9600 o 4800 bd; recibe también FX.25 e IL2P | Solo SX1262 / SX1268 |
| Balizas CW con locator | Telegrafía en una frecuencia; decodifica «VVV DE ED7YAA IM76HR» | Solo SX1262 / SX1268 |

- Con **un solo modo** la escucha es fija. Con **varios**, la radio pasa de uno a otro según el tiempo de cada uno (escaneo) y, mientras escucha uno, pierde lo que llegue por los demás. *Volver al modo principal* intercala el principal entre los otros.
- **Se emite siempre en el modo principal**: balizas, digipeater y mensajes de Internet a radio. Lo recibido en los demás modos se sube a APRS-IS (se puede apagar por formato en *iGate*) y va al TNC y a MQTT, pero no se repite por radio.
- **APRS FSK (G3RUH)**: 9600 bd o 4800 bd (el mismo formato a media velocidad: el perfil FSK 4800 de los trackers, la T-TWR Plus y la DM-32 con WAVE-X+). Al cambiar la *Velocidad* se ponen su desviación y su ancho de recepción: 3 kHz y 39 kHz a 9600, 1,2 kHz y 14,6 kHz a 4800 (lo que emite la DM-32 y lo que pone el tracker al elegir 4800); si el emisor usa otra desviación, ajústala. El *Ancho RX* solo ofrece los anchos que admite el SX126x (un valor escrito a mano en el JSON se lleva al más cercano). La radio entrega los bits en bloques de 255 bytes (212 ms a 9600, 425 ms a 4800). Los lee una tarea que despierta la propia radio, para no perder bits entre un bloque y el siguiente; si la radio no enlaza los bloques sola, el equipo lo detecta y la rearma tras cada uno (lo dice en el registro). No es un módem dedicado: una trama que cae justo en el cambio de bloque puede perderse. Antes de emitir en FSK se escucha el canal por nivel de señal (*Umbral de canal ocupado en FSK*).
- **Balizas CW con locator**: cada baliza con indicativo y locator sale en el Panel y en el mapa (como `CW-INDICATIVO`, en el centro de su cuadro), va a PSK Reporter si está activado y, si se marca en *iGate*, a APRS-IS como objeto. La misma estación se anuncia como mucho cada 10 minutos. Solo recibe.
- Si el único modo activo es CW, el equipo solo escucha: no emite balizas ni repite.
- Las imágenes SSDV no se reciben: un iGate o digipeater desatendido no las necesita y ocuparían memoria.
- Con el ahorro máximo de energía del digipeater solo se escucha APRS LoRa.

**Satélites (solo placas con 8 MB de flash o más).** En las placas con radio SX1262 / SX1268 y 8 MB o más, el iGate puede escuchar los digipeaters AX.25 de satélite que bajan en 70 cm a 9600 bd. Se activa en *iGate > Satélites*.

- El equipo descarga los datos orbitales (los mismos que publica el tracker), calcula los pasos sobre la estación y, mientras el satélite está por encima de la *elevación mínima*, pone la radio en su bajada y corrige el Doppler. Al acabar el paso vuelve a su modo normal. Las balizas y el digipeater de la estación siguen saliendo.
- De serie escucha los satélites que anuncian digipeater (hoy CROCUBE, GRBBETA, KOSTKA y LASARSAT). Puedes añadir otros por nombre o excluir alguno.
- Necesita Internet para los datos orbitales (se renuevan solos), la hora en hora (NTP o GPS) y la posición de la estación.
- El Panel muestra los satélites seguidos, su elevación, el próximo paso y, durante un paso, la frecuencia con el Doppler. Lo recibido sale en la lista de paquetes como `SAT` y, si se marca, sube a APRS-IS; no se repite por radio.
- **Límites**: solo recibe. La ISS y los demás satélites de 145,825 MHz quedan fuera (2 m, AFSK 1200). Mientras dura un paso (unos minutos) la radio no escucha APRS LoRa. Con una antena vertical solo entrarán los pasos altos.
- Placas: Heltec V3 / V3.2 / V4, Wireless Stick, Stick Lite V3, Wireless Paper, Wireless Tracker y Vision Master E290; T-Beam Supreme; T-Beam 1W; XIAO ESP32-S3 con Wio SX1262; QRPLabs LightGateway y LightGateway Plus; RAK3112 y RAK3312.

**Partición de 8 MB.** Esas 17 placas pasan a una tabla de particiones propia, con dos copias de firmware de 3,19 MB en lugar de 1,92 MB.

- Una placa ya instalada **sigue funcionando y actualizándose por la WebUI** con su tabla antigua mientras el firmware quepa en 1,92 MB.
- La tabla nueva se graba al instalar por USB con el instalador web. Ese paso borra la configuración: antes, en *Equipo*, pulsa *Descargar la configuración*; después de instalar, *Restaurar*, elige el archivo y pulsa *Guardar*.
- Las actualizaciones posteriores, por la WebUI o automáticas, no tocan la configuración.

**Balizas de los trackers por WSJT-X.** El equipo puede escuchar por UDP lo que decodifica un WSJT-X de tu red y mostrar en el Panel y en el mapa las balizas FT8, FT4, WSPR y FST4W de los trackers, con la distancia y el rumbo calculados desde el locator. Se activa en *iGate > Balizas de los trackers por WSJT-X*.

- En WSJT-X: *Settings > Reporting > UDP Server* = la IP del iGate y el puerto (2237 de serie).
- Si WSJT-X ya manda a otro programa (GridTracker, JTAlert), pon en los dos una dirección multicast (por ejemplo `224.0.0.1`) y escríbela también en el iGate.
- WSJT-X no dice qué equipo emite. Por eso **solo se muestran** las balizas del indicativo de la estación (los trackers suelen llevar el mismo) y las de los indicativos que escribas en la lista; todo lo demás que decodifique WSJT-X se descarta.
- Solo salen las decodificaciones que llevan locator (los «CQ» de FT8 / FT4, y WSPR / FST4W). Cada tracker aparece una vez por modo, con las veces que se ha oído.
- Solo escucha: no contesta a WSJT-X ni sube nada a APRS-IS.

## 7. iGate (APRS-IS)

**Servidor.** De serie, *Automático*: la dirección regional de la red APRS Tier 2 que corresponde a tu posición (en España, `euro.aprs2.net`). También puedes fijar una región, la mundial `rotate.aprs2.net` u otro servidor.

**Radio → Internet.** Todo lo que se oye se sube tal cual, salvo los paquetes con `NOGATE`, `RFONLY` o `TCPIP` en la ruta y las consultas generales.

**Internet → radio.**

| Ajuste | Para qué |
|---|---|
| Mensajes a estaciones oídas | pasa a radio los mensajes para estaciones que has oído |
| Objetos del filtro | pasa a radio los objetos y posiciones que deja entrar tu filtro |
| Oída en los últimos (min) | cuánto tiempo «recuerda» a una estación (60 de serie) |
| Saltos máximos de la estación | 0 = solo oída en directo; 2 de serie |
| Paquetes IS→RF por minuto | límite de emisión (6 de serie) |
| Posición del remitente tras su mensaje | pasa también la siguiente posición de quien escribió |

Con *Mensajes a estaciones oídas* funcionan los servicios por mensaje (Winlink APRSLink, SMSGTE, WXBOT…): ver [SERVICIOS_APRS.md](SERVICIOS_APRS.md).

**PSK Reporter.** Preparado para enviar las balizas CW recibidas; se activará cuando el firmware incluya el receptor CW.

## 8. Digipeater

| Modo | Qué repite |
|---|---|
| Apagado | nada |
| Relleno | solo `WIDE1-1`, y de serie solo lo oído en directo |
| Completo | `WIDEn-N` hasta el N máximo elegido (WIDE2 de serie) |
| Solo con mi indicativo | solo los paquetes que lo nombran en la ruta |

Protección del canal:

- **Ventana de duplicados** (30 s): el mismo paquete no se repite dos veces.
- **Retardo viscoso** (0 = apagado): espera unos segundos y solo repite si ningún otro digipeater lo ha hecho.
- **Repeticiones por minuto** y **por estación**.
- **Cortar rutas abusivas:** un `WIDE7-7` se repite una sola vez y su ruta queda gastada.
- **Lista negra** de indicativos.
- **Cola de emisión** con tope (16 paquetes) y caducidad: un paquete repetido que no ha podido salir en 30 s se descarta, porque ya llegaría tarde. Primero salen los mensajes y acuses, luego el resto y al final las balizas propias.

El indicativo propio y los alias que pongas se repiten en cualquier modo. Con indicativo táctico, lo emitido con el indicativo real tampoco se repite.

## 9. Emergencias

Cuando llega un paquete Mic-E con el estado «Emergency», el equipo lo destaca en rojo en el Panel, lo muestra en su pantalla y, si tienes MQTT, lo publica en `<tema>/emergency`. El paquete sigue digipeteándose y subiéndose con normalidad.

## 10. Panel: señal, distancia y récords

La tabla **Últimos paquetes** del Panel muestra, para cada trama recibida:

- **S**: el S-meter de la señal, con la misma escala que los trackers APRS LoRa+ (S9 = −93 dBm, 6 dB por punto; por encima, «S9+dB»). Al lado siguen el RSSI y el SNR en cifras.
- **Dist.** y **Rumbo**: distancia en kilómetros y rumbo (grados y punto cardinal) desde la posición de tu estación hasta la que emite. Hace falta que la estación haya enviado su posición y que la tuya esté puesta en **Estación**; si no, sale «–».
- **DX**: marca la estación que tiene el récord de distancia de su modo. «▲» es la más lejana de la lista sin llegar al récord guardado. «via» indica que la trama llegó por un digipeater: se muestra su distancia, pero no cuenta para el récord.

Encima, la tarjeta **Récord de distancia por modo** guarda la estación más lejana oída **en directo** en cada modo, con indicativo, distancia, rumbo, señal, fecha y hora. Cada récord se puede borrar con su enlace.

Dos cosas a saber:

- Los récords se guardan **en el navegador**, no en el equipo: en otro móvil u ordenador empiezan de cero.
- Con el firmware actual solo hay récord de LoRa; los demás modos aparecerán cuando el equipo los reciba (apartado 14).

La distancia y el rumbo son los del círculo máximo, con la misma fórmula que el resto del ecosistema (`geo` de las fórmulas comunes).

## 11. Conectividad

- **WiFi:** varias redes; punto de acceso propio si no encuentra ninguna.
- **Hora (NTP):** en España se recomienda `ntp.roa.es`.
- **TNC KISS:** por TCP (puerto 8001) o por USB, para APRSDroid, Xastir, YAAC o aprx.
- **MQTT** y **Syslog.**

## 12. Comprobar

La página **Comprobar** revisa la configuración antes de guardar: indicativo, SSID y símbolo, posición, passcode, frecuencias dentro de banda, rutas largas, digipeater sin transmisión, comentario y estado repetidos… Con errores no deja guardar; los avisos son solo recomendaciones.

## 13. Actualizar

- Al abrir la WebUI se consulta la versión publicada. Si hay una nueva, sale un aviso en el Panel y el botón *Instalar* en **Sistema**: el navegador baja el firmware de tu placa y se lo entrega al equipo.
- **Aviso y actualización automática** (tarjeta de actualización de **Sistema**): con *Avisar cuando haya una versión nueva*, el propio equipo consulta la versión publicada a los 3 minutos de arrancar y después cada 6 horas. Con *Instalación: automática*, instala solo la versión nueva dentro de la franja horaria que elijas (hora local por NTP; sin hora en punto no instala). Si una instalación falla, no lo vuelve a intentar hasta pasada una hora. La configuración se conserva. Probado en placa.
- También puedes instalar un archivo `.bin`.
- El equipo solo acepta un firmware hecho para su misma placa.
- Siempre queda el instalador web por USB.

### Estado del equipo

La tarjeta **Estado del equipo** de **Sistema** enseña lo que conviene vigilar en una estación desatendida:

- **Último reinicio** y su causa: encendido, reinicio pedido, fallo del firmware, vigilancia o caída de tensión. Una causa distinta de «encendido» o «reinicio pedido» sale en amarillo.
- **Vigilancia del bucle principal**: si el programa se queda colgado más de 60 s, el equipo se reinicia solo. En Ultra Eco está apagada, porque el equipo duerme entre paquetes.
- **Memoria libre**, la mínima desde el arranque y el mayor bloque libre. Si el mayor bloque baja de 16 kB, sale en amarillo.
- **Cola de emisión**: paquetes en espera, máximo alcanzado, caducados y descartados por falta de sitio.

## 14. Qué falta todavía

- Probar en el aire los modos de recepción nuevos (FSK, CW) y el escaneo.
- Consultas dirigidas (`?APRSD`, `?APRSS`, `?APRST`).

## 15. Créditos

Basado en LoRa APRS iGate de Ricardo Guzmán (CA2RXU). Detalle en [CREDITS.md](../CREDITS.md).
