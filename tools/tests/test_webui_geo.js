/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate. GPL-3.0-or-later.
 *
 * Distance and bearing of the WebUI (data_embed/index.html, between GEO BEGIN and GEO END) against the common
 * formulas of the ecosystem: the values below come from gcDistanceNm (x 1.852) and gcInitialBearing of
 * lib/aprs_formulas/src/geo.cpp.
 *   node tools/tests/test_webui_geo.js
 */
"use strict";
const fs = require("fs"), path = require("path");
const src = fs.readFileSync(path.join(__dirname, "..", "..", "data_embed", "index.html"), "utf8");
const block = src.split("// ---- GEO BEGIN ----")[1].split("// ---- GEO END ----")[0].replace(/^[^\n]*\n/, "");
const { gcKm, gcBearing } = new Function(block + "\nreturn { gcKm, gcBearing };")();
const REF = [   // lat1, lon1, lat2, lon2, km, bearing
    [36.5298, -6.2924, 40.4168, -3.7038, 487.373080, 26.7394],
    [36.5298, -6.2924, 36.5520, -6.2700, 3.177783, 39.0240],
    [36.5298, -6.2924, -33.4489, -70.6693, 10250.681332, 228.8397],
    [60.0000, 179.5000, 60.2000, -179.5000, 59.723533, 67.7057],
    [-10.0000, 20.0000, -10.0010, 19.9990, 0.156064, 224.5613],
    [36.5298, -6.2924, 36.5298, -6.2924, 0.000000, 0.0000]
];
let failed = 0;
for (const [a, b, c, d, km, brg] of REF) {
    const k = gcKm(a, b, c, d), g = gcBearing(a, b, c, d);
    if (Math.abs(k - km) > 1e-5 || Math.abs(g - brg) > 1e-4) { failed++; console.log("FAIL", a, b, c, d, k, g); }
}
console.log(REF.length * 2 + " checks, " + failed + " failed");
process.exit(failed ? 1 : 0);
