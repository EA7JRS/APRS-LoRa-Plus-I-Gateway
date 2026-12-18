# Auditoría APRS del iGate / digipeater APRS LoRa+

*Copyright (C) 2026 Manuel - EA7JRS. Revisión del 2026-12-18 sobre `main` (posterior a la 5.5.10).*

Qué hace el firmware frente a la especificación APRS (APRS 1.0.1 y las ampliaciones 1.1 / 1.2), las reglas de los
iGates de APRS-IS (aprs-is.net, recomendaciones de aprsc) y el algoritmo de digipeater New-N. **Es una revisión del
código, no una prueba en el aire**: nada de esto se ha contrastado con capturas reales ni con un servidor. La misma
revisión del tracker está en su repositorio (`docs/APRS_AUDIT.md`).

## Resumen

| | Cuántos |
|---|---|
| Cumple | 18 |
| Corregido en esta revisión | 3 |
| Mejorable (sin tocar) | 1 |
| Sin comprobar | 4 |

## 1. Cumple

| Punto | Qué hace | Dónde |
|---|---|---|
| Identificador de equipo | Destino `APLJRG`, asignado en el registro aprs-deviceid | `include/aprs_tocall.h` |
| Radio → APRS-IS: contenido | La trama sube tal como llegó, cortada en el primer CR / LF | `aprs_is.cpp`, `firstLine` |
| Radio → APRS-IS: construcción q | `qAR` si el iGate emite, `qAO` si solo recibe | `aprs_gate.cpp`, `rfToIs` |
| Radio → APRS-IS: lo que no se sube | `NOGATE`, `RFONLY`, `TCPIP`, `TCPXX`, lo que ya trae construcción q, las consultas `?` y lo propio | `rfToIs`, `forbidsGating` |
| Tramas de terceros | Se sube la trama interior, salvo que ya venga de internet | `rfToIs` |
| Login en APRS-IS | Solo vale la línea `# logresp … verified` del servidor; reconexión con esperas crecientes | `aprs_is.cpp` |
| APRS-IS → radio: mensajes | Solo a una estación oída hace poco y a pocos saltos, y si el remitente no está también en radio | `isToRf`, `HeardTable` |
| APRS-IS → radio: posición de cortesía | Tras pasar un mensaje a radio, pasa también la siguiente posición del remitente (30 min, una vez); se puede apagar | `aprs_is_utils.cpp`, `igate.courtesyPosit` |
| APRS-IS → radio: formato | Terceros `}ORIGEN>DESTINO,TCPIP,IGATE*:`; nunca `TCPXX`, `NOGATE`, `RFONLY` ni `qAX` | `isToRf` |
| Digipeater New-N | `WIDE1-1` de relleno, `WIDEn-N` con decremento, alias propios, indicativo propio con `*` | `aprs_gate.cpp`, `digipeat` |
| Digipeater: solo el primer salto sin usar | Sí | `digipeat` |
| Rutas abusivas | Se cortan por encima de `digi.maxHops` (2 de serie) | `digipeat`, `trapExcess` |
| Duplicados | Ventana de 30 s por origen, destino e información | `DupeCache`, `digi.dupeSec` |
| Límites de emisión | Por minuto en total y por estación; espera viscosa opcional | `RateLimiter`, `SourceLimiter`, `ViscousQueue` |
| Lo propio | No se repite ni se sube, tampoco con indicativo táctico | `digi_utils.cpp` |
| Consultas | `?APRS?`, `?APRSV`, `?APRSP`, `?APRSL`, `?APRSSR`; las respuestas no se repiten | `query_utils.cpp` |
| Control remoto | `?EM=` / `?TX=` solo para los indicativos de la lista de gestores, y por radio si así se pide | `query_utils.cpp` |
| Baliza | Mínimo de 20 min; hora UTC opcional (`@HHMMSSh`); símbolo por SSID | `configuration.cpp`, `stampPosition` |

## 2. Corregido en esta revisión

| Punto | Qué pasaba | Qué hace ahora |
|---|---|---|
| **PHG / PHGR / DFS** | Se añadía detrás de la posición **comprimida** de la baliza. Las extensiones de datos solo existen tras una posición sin comprimir (APRS 1.0.1, cap. 7 y 9): ahí era texto del comentario y los mapas no dibujaban el alcance. | Con PHG / DFS activo la baliza va **sin comprimir** (`=DDMM.mmN/DDDMM.mmW#PHG5132`), por radio y por APRS-IS, con la ambigüedad elegida. Sin PHG, o con sensor meteorológico, nada cambia. |
| **Altura del PHG** | Con la altura a 0, en las placas con GPS se tomaba la altitud del GPS. El PHG pide la altura de la antena **sobre el terreno medio**, no sobre el mar. | Solo cuenta la altura escrita; con 0 se anuncian 10 pies. La WebUI lo explica. **Quien tuviera 0 debe escribir su altura real.** |
| **Digipeater de frecuencia cruzada** | Seguía con la lógica original, aparte del motor New-N: firmaba añadiendo el indicativo al final de la ruta aunque quedaran saltos sin usar (que así se daban por visitados), y `WIDE2-2` no se trataba igual que en la misma frecuencia. | Usa el mismo motor (`crossDigipeat`): New-N cuando la ruta lo pide y, si no, el paquete pasa a la otra frecuencia con la ruta gastada (saltos usados + indicativo propio; los no usados se quitan). No pasa lo propio, lo que ya pasó por aquí, ni las rutas abusivas con el corte apagado. |

Probado en el PC (`tools/tests/test_gate.cpp`, 34 comprobaciones nuevas, 188 en total). Sin probar en placa ni en el aire.

## 3. Mejorable (sin tocar)

| Punto | Detalle | Propuesta |
|---|---|---|
| PHGR | El carácter de ritmo se añade tras `PHGphgd`. aprs.org lo describe como `PHGphgdr/`, con una barra final que aquí no se pone. | Confirmar con la referencia y con aprs.fi antes de tocarlo. |

## 4. Sin comprobar

- **Contra un servidor real**: el login, los filtros y lo que aprsc acepta o descarta de lo que sube el iGate.
- **En el aire**: que aprs.fi lea la baliza sin comprimir con PHG, la hora y el parte meteorológico.
- **Recepción FSK 9600 con FX.25 / IL2P**: la subida a APRS-IS de esas tramas se ha leído, no probado.
- **Mensajes para el propio iGate por APRS-IS**: el acuse y la respuesta a las consultas por esa vía.

## 5. LoRa APRS y la especificación

La especificación describe APRS sobre AX.25. El formato sobre LoRa (texto TNC2 con una cabecera de 3 bytes) es un
estándar de hecho, el de la red LoRa-APRS, y es el que sigue el iGate. Las reglas de APRS-IS no dependen de eso:
lo que sube es la misma línea TNC2.
