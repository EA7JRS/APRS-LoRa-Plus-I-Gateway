# APRS LoRa+ iGate / digipeater 5.5.11

Copyright (C) 2026 Manuel - EA7JRS · GPL-3.0-or-later

Sube de la 5.5.10. Compila en la CI para las 54 placas y el motor de reglas pasa sus pruebas en PC; **sin probar en el aire** salvo lo que ya se indicó como probado en placa en la 5.5.10.

## Qué cambia

- **IL2P con CRC (IL2P+CRC, IL2P 0.6).** Las tramas IL2P del perfil FSK 9600 terminan con el CRC que Dire Wolf 1.8 exige por defecto (`IL2PRXCRC 1`): el FCS de AX.25 en 4 bytes Hamming(7,4). Sin él, Dire Wolf descartaba nuestras tramas IL2P. En recepción, una trama sin correcciones Reed-Solomon entra como antes (también las de equipos sin CRC); una corregida, solo si su CRC coincide. Mismo código que el tracker. Verificado en PC con el ejemplo 2B de Dire Wolf.

- **Digipeater de frecuencia cruzada con el motor New-N.** Usa las mismas reglas que en la misma frecuencia (`WIDEn-N`, alias, rutas abusivas). Lo que esas reglas no repiten por la ruta pasa igualmente a la otra frecuencia, pero con la ruta gastada: quedan los saltos usados y el indicativo propio; los que no se usaron se quitan. Probado en el PC.

- **Selector de todos los símbolos APRS en la WebUI.** Tablas primaria «/» y alternativa «\» con superposición, iconos en 64 colores.

- **Presets de FSK 9600 y de baliza CW** en la WebUI, con los datos de la Región 2.

- **PHG / PHGR / DFS sin comprimir.** Se enviaba detrás de la posición comprimida de la baliza, donde no es una extensión de datos sino texto del comentario, y los mapas no dibujaban el alcance. Con PHG / DFS activo la baliza va ahora **sin comprimir**, por radio y por APRS-IS, con la ambigüedad elegida. Sin PHG, o con sensor meteorológico, nada cambia.

- **Altura del PHG.** En las placas con GPS ya no se toma la altitud del GPS cuando la altura está a 0 (el PHG pide la altura de la antena sobre el terreno medio). Con 0 se anuncian 10 pies: **quien use PHG con la altura a 0 debe escribir la suya**.

- **Auditoría APRS** (`docs/APRS_AUDIT.md`): revisión del código frente a la especificación APRS, las reglas de iGate de APRS-IS y el digipeater New-N.

## Instalación

Desde el [instalador web](https://ea7jrs.github.io/APRS-LoRa-Plus/install/#gateway). Después, la [guía rápida](../QUICK_GUIDE_EN.md) y el [manual](../MANUAL_ES.md).
