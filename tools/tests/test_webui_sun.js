/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Tema automatico de la WebUI: altura del sol y dia / noche.
 *   node tools/tests/test_webui_sun.js
 */
const fs = require("fs");
const html = fs.readFileSync(__dirname + "/../../data_embed/index.html", "utf8");
const a = html.indexOf("// ---- SUN BEGIN ----"), b = html.indexOf("// ---- SUN END ----");
if (a < 0 || b < 0) { console.log("FALLO: no se encuentra el bloque SUN"); process.exit(1); }
eval(html.slice(a, b) + "\nglobalThis.sunAltitude=sunAltitude;globalThis.isDaytime=isDaytime;");
let ok = 0, bad = 0;
function check(name, cond) { if (cond) ok++; else { bad++; console.log("FALLO " + name); } }
function near(name, got, want, tol) { if (Math.abs(got - want) <= tol) ok++; else { bad++; console.log("FALLO " + name + ": " + got + " != " + want); } }
const t = (s) => Date.parse(s);

// Equinoccio de marzo de 2026 (20 de marzo, 14:46 UTC): sol en el cenit del ecuador al mediodia local
near("equinoccio, ecuador, mediodia", sunAltitude(0, 0, t("2026-03-20T12:07:30Z")), 90, 0.5);
// Solsticio de junio: altura a mediodia = 90 - lat + 23,44
near("solsticio de junio, Cadiz", sunAltitude(36.53, -6.29, t("2026-06-21T12:27:00Z")), 90 - 36.53 + 23.44, 0.3);
near("solsticio de diciembre, Cadiz", sunAltitude(36.53, -6.29, t("2026-12-21T12:23:00Z")), 90 - 36.53 - 23.44, 0.3);
// Medianoche solar: el sol al otro lado
check("medianoche en Cadiz", sunAltitude(36.53, -6.29, t("2026-12-05T00:20:00Z")) < -60);

// Cadiz, 5 de diciembre de 2026: orto hacia las 07:17 UTC y ocaso hacia las 17:06 UTC
const C = [36.53, -6.29];
check("Cadiz 06:55 noche", !isDaytime(C[0], C[1], t("2026-12-05T06:55:00Z"), 0));
check("Cadiz 07:40 dia", isDaytime(C[0], C[1], t("2026-12-05T07:40:00Z"), 0));
check("Cadiz 12:00 dia", isDaytime(C[0], C[1], t("2026-12-05T12:00:00Z"), 0));
check("Cadiz 16:45 dia", isDaytime(C[0], C[1], t("2026-12-05T16:45:00Z"), 0));
check("Cadiz 17:30 noche", !isDaytime(C[0], C[1], t("2026-12-05T17:30:00Z"), 12));
// Cadiz en junio: orto hacia las 05:05 UTC y ocaso hacia las 19:45 UTC
check("Cadiz junio 04:40 noche", !isDaytime(C[0], C[1], t("2026-06-21T04:40:00Z"), 12));
check("Cadiz junio 05:30 dia", isDaytime(C[0], C[1], t("2026-06-21T05:30:00Z"), 0));
check("Cadiz junio 19:20 dia", isDaytime(C[0], C[1], t("2026-06-21T19:20:00Z"), 0));
check("Cadiz junio 20:10 noche", !isDaytime(C[0], C[1], t("2026-06-21T20:10:00Z"), 12));
// Otro hemisferio y otra longitud: Santiago de Chile (-33.45, -70.67), mediodia local hacia las 16:40 UTC
check("Santiago 16:40 UTC dia", isDaytime(-33.45, -70.67, t("2026-12-05T16:40:00Z"), 0));
check("Santiago 05:00 UTC noche", !isDaytime(-33.45, -70.67, t("2026-12-05T05:00:00Z"), 12));
// Tromso (69.65, 18.96): sol de medianoche en junio, noche polar en diciembre
check("Tromso, sol de medianoche", isDaytime(69.65, 18.96, t("2026-06-21T22:45:00Z"), 0));
check("Tromso, noche polar a mediodia", !isDaytime(69.65, 18.96, t("2026-12-21T10:45:00Z"), 12));
// Sin posicion (0, 0 o sin dato): de 7 a 19 h del navegador
check("sin posicion, 6:59", !isDaytime(0, 0, t("2026-06-21T12:00:00Z"), 6.98));
check("sin posicion, 7:00", isDaytime(0, 0, t("2026-12-05T00:00:00Z"), 7));
check("sin posicion, 18:59", isDaytime(NaN, NaN, t("2026-12-05T00:00:00Z"), 18.98));
check("sin posicion, 19:00", !isDaytime(NaN, NaN, t("2026-06-21T12:00:00Z"), 19));

console.log((ok + bad) + " comprobaciones, " + bad + " fallos");
process.exit(bad ? 1 : 0);
