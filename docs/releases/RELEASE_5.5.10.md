# APRS LoRa+ iGate / digipeater 5.5.10

Mismo número que el tracker 5.5.10. Compila en la CI para todas las placas; **sin probar en placa**, salvo el aviso de versión nueva y la actualización automática, probados en placa el 2026-12-11.

## Qué cambia

- **Intervalo de baliza mínimo de 20 minutos.** Por etiqueta del canal, una estación fija no balizará más a menudo. El
  valor de fábrica pasa a 20 minutos; una configuración con un valor menor se sube a 20 al arrancar y al guardar, y la
  comprobación de la configuración de la WebUI lo marca como error.
- **PHG / PHGR / DFS.** Nueva tarjeta «PHG / DFS» en la WebUI: la baliza puede llevar la extensión de datos APRS con la
  potencia, la altura, la ganancia y la directividad de la antena (PHG), la misma con el número de balizas por hora
  (PHGR), o la intensidad de señal para radiogoniometría (DFS). Con la altura a 0 y GPS activo se usa la altitud del
  GPS. Si la estación tiene sensor meteorológico no se añade: la baliza ya lleva los datos del tiempo.
- **Símbolo de fábrica «L&»**, el estándar de un iGate LoRa (rombo con la L). Antes era «a». Las configuraciones ya
  guardadas no cambian.
- **Logo de APRS LoRa+** en la cabecera de la WebUI.
- **Todos los símbolos APRS en la WebUI.** Bajo el selector de símbolo, «Todos los símbolos» abre las tablas primaria
  «/» y alternativa «\\» completas, con superposición opcional. Los iconos de la página ocupan además 86 kB menos de
  flash. (Añadido al rehacer los ficheros de la 5.5.10 el 2026-12-11.)

## Cómo actualizar

Por USB con el instalador web (`https://aprsloraplus.com`) o por la WebUI (actualización de firmware). La configuración
se conserva; si el intervalo de baliza era menor de 20 minutos, pasa a 20.
