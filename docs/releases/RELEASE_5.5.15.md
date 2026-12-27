# APRS LoRa+ iGate / digipeater 5.5.15

Copyright (C) 2026 Manuel - EA7JRS · GPL-3.0-or-later

Mismo número que el tracker. Alinea el plan de bandas IARU con el tracker y con el plan oficial de 70 cm de R1. Compila
en la CI y pasa las pruebas del PC; **sin probar en el aire**.

## 432,500 MHz es la frecuencia APRS FSK de IARU R1

Verificado contra el plan de bandas IARU R1 de 70 cm (VGC Novi Sad 2020), que indica **432,500 «New APRS frequency»** y
el segmento de **balizas exclusivas en 432,400–432,490**:

- El aviso del plan de bandas ya no marca 432,500 como segmento de balizas (el segmento es 432,400–432,490).
- La frecuencia APRS FSK por defecto de R1 (`defaultHz`) es 432,500 (antes caía al valor LoRa común por no tener un caso
  propio). El canal FSK por defecto del iGate ya era 432,500.

## Baliza CW de R3 en 432,100

El plan de bandas IARU R3 no define segmento de balizas en 70 cm. El iGate usaba 432,050 por defecto para la baliza CW de
R3, que es la frecuencia de llamada CW (432,050 «Telegraphy Centre of activity» en R1): una baliza no debe ir ahí. Se
alinea con el tracker, que usa 432,100.

Cambios en `lib/aprs_gate/iaru_plan.cpp` (la misma lógica de plan de bandas que el tracker), con tres comprobaciones más
en `test_iaru_plan`.

## Actualizar

Instalador web por USB. La configuración se conserva.
