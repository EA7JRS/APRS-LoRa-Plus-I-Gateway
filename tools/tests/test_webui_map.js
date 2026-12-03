/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Mapa de la WebUI: proyeccion de las teselas y encuadre.
 *   node tools/tests/test_webui_map.js
 */
const fs = require("fs");
const html = fs.readFileSync(__dirname + "/../../data_embed/index.html", "utf8");
const a = html.indexOf("// ---- MAP BEGIN ----"), b = html.indexOf("// ---- MAP END ----");
if (a < 0 || b < 0) { console.log("FALLO: no se encuentra el bloque MAP"); process.exit(1); }
eval(html.slice(a, b) + "\nglobalThis.mapPx=mapPx;globalThis.mapLatLon=mapLatLon;globalThis.mapFit=mapFit;");
let ok = 0, bad = 0;
function near(name, got, want, tol) { if (Math.abs(got - want) <= tol) ok++; else { bad++; console.log("FALLO " + name + ": " + got + " != " + want); } }

// Valores de referencia del wiki de OpenStreetMap (Slippy map tilenames)
near("0,0 z0 x", mapPx(0, 0, 0)[0], 128, 1e-9); near("0,0 z0 y", mapPx(0, 0, 0)[1], 128, 1e-9);
near("esquina NO x", mapPx(85.0511287798, -180, 3)[0], 0, 1e-6); near("esquina NO y", mapPx(85.0511287798, -180, 3)[1], 0, 0.01);
near("esquina SE y", mapPx(-85.0511287798, 180, 3)[1], 2048, 0.01);
// Cadiz (36.53, -6.29) a zoom 12: tesela 1976 / 1600 (calculada aparte con asinh(tan(lat)))
near("Cadiz x", Math.floor(mapPx(36.53, -6.29, 12)[0] / 256), 1976, 0); near("Cadiz y", Math.floor(mapPx(36.53, -6.29, 12)[1] / 256), 1600, 0);
// Greenwich a zoom 10: tesela 511 / 340
near("Greenwich x", Math.floor(mapPx(51.4779, -0.0015, 10)[0] / 256), 511, 0); near("Greenwich y", Math.floor(mapPx(51.4779, -0.0015, 10)[1] / 256), 340, 0);
// Ida y vuelta
[[36.53, -6.29, 12], [-33.45, -70.66, 9], [64.1, -21.9, 5], [0, 179.9, 3]].forEach(function (p, i) { const q = mapPx(p[0], p[1], p[2]), r = mapLatLon(q[0], q[1], p[2]); near("vuelta lat " + i, r[0], p[0], 1e-9); near("vuelta lon " + i, r[1], p[1], 1e-9); });
// Encuadre
let f = mapFit([[36.53, -6.29]], 260, 240, 15); near("un punto z", f.z, 15, 0); near("un punto lat", f.lat, 36.53, 1e-9); near("un punto lon", f.lon, -6.29, 1e-9);
f = mapFit([], 260, 240, 15); near("sin puntos z", f.z, 2, 0);
const pts = [[36.552, -6.27], [36.48, -6.21], [36.505, -6.335], [36.585, -6.2]];
f = mapFit(pts, 260, 240, 15);
let w = 0, h = 0; { const xs = pts.map(p => mapPx(p[0], p[1], f.z)[0]), ys = pts.map(p => mapPx(p[0], p[1], f.z)[1]); w = Math.max(...xs) - Math.min(...xs); h = Math.max(...ys) - Math.min(...ys); }
near("cabe a lo ancho", w <= 260 ? 1 : 0, 1, 0); near("cabe a lo alto", h <= 240 ? 1 : 0, 1, 0);
{ const xs = pts.map(p => mapPx(p[0], p[1], f.z + 1)[0]), ys = pts.map(p => mapPx(p[0], p[1], f.z + 1)[1]); near("un zoom mas no cabe", (Math.max(...xs) - Math.min(...xs) > 260 || Math.max(...ys) - Math.min(...ys) > 240) ? 1 : 0, 1, 0); }
near("centro lat", f.lat, 36.5325, 0.01); near("centro lon", f.lon, -6.2675, 0.01);
f = mapFit([[60, -150], [-40, 150]], 260, 240, 15); near("mundo z", f.z, 1, 0);
console.log(bad ? bad + " FALLOS" : ok + " comprobaciones correctas");
process.exit(bad ? 1 : 0);
