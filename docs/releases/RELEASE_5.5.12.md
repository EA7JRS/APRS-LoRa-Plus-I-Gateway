# APRS LoRa+ iGate / digipeater 5.5.12

Copyright (C) 2026 Manuel - EA7JRS · GPL-3.0-or-later

Mismo número que el tracker. **La 5.5.11 no llegó a publicarse** (su release quedó sin archivos), así que esta es la
primera versión instalable con todo lo de la 5.5.11, más el arreglo del PHGR. Compila en la CI para las 54 placas y el
motor de reglas pasa sus pruebas en PC; **sin probar en el aire** salvo lo que ya se indicó como probado en placa en la
5.5.10.

## Nuevo en la 5.5.12

- **PHGR con la barra tras la tasa.** La baliza lleva `PHG51324/`, como pide aprs.org/aprs12/probes.txt. Sin la barra,
  los demás equipos leían la tasa como la primera letra del comentario. Igual que en el tracker 5.5.12.

## Lo que venía en la 5.5.11

- **IL2P con CRC (IL2P+CRC, IL2P 0.6).** Las tramas IL2P del perfil FSK 9600 terminan con el CRC que Dire Wolf 1.8 exige
  por defecto. En recepción, una trama sin correcciones entra como antes; una corregida, solo si su CRC coincide.
- **Digipeater de frecuencia cruzada con el motor New-N.** Mismas reglas que en la misma frecuencia (`WIDEn-N`, alias,
  rutas abusivas). Lo que esas reglas no repiten por la ruta pasa igualmente a la otra frecuencia, con la ruta gastada.
- **Selector de todos los símbolos APRS en la WebUI.** Tablas primaria «/» y alternativa «\» con superposición.
- **Presets de FSK 9600 y de baliza CW** en la WebUI, con los datos de la Región 2.
- **PHG / PHGR / DFS sin comprimir.** Con la extensión activa la baliza va sin comprimir, por radio y por APRS-IS, que
  es donde los mapas la leen.
- **Altura del PHG.** Ya no se toma la altitud del GPS cuando la altura está a 0. Con 0 se anuncian 10 pies: **quien use
  PHG con la altura a 0 debe escribir la suya**.
- **Auditoría APRS** (`docs/APRS_AUDIT.md`).

Detalle en [RELEASE_5.5.11.md](RELEASE_5.5.11.md).

## Atención al actualizar

- Con PHGR la baliza lleva un carácter más (la barra).
- La etiqueta de la release tiene que ser `v5.5.12`: el flujo de publicación la compara con la versión del código y
  falla si no coinciden.

## Sin incluir

- Las reglas de configuración comunes con `aprs-core` (PR #9) siguen en su rama.

## Instalación

Desde el [instalador web](https://ea7jrs.github.io/APRS-LoRa-Plus/install/#gateway). Después, la
[guía rápida](../QUICK_GUIDE_EN.md) y el [manual](../MANUAL_ES.md).
