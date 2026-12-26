/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate. GPL-3.0-or-later.
 *
 * APRS FSK of the WebUI (data_embed/index.html, FSK_RATES and FSK_BWS): the same rates, deviations and SX126x RX
 * bandwidths as the firmware (lib/aprs_gate/fsk_params.h).
 *   node tools/tests/test_webui_fsk.js
 */
"use strict";
const fs = require("fs"), path = require("path");
const root = path.join(__dirname, "..", "..");
const html = fs.readFileSync(path.join(root, "data_embed", "index.html"), "utf8");
const hdr = fs.readFileSync(path.join(root, "lib", "aprs_gate", "fsk_params.h"), "utf8");
let n = 0, failed = 0;
const ok = (what, cond) => { n++; if (!cond) { failed++; console.log("FAIL " + what); } };

const rates = new Function("return " + html.match(/var FSK_RATES=(\{.*?\}\});/)[1])();
const bws = JSON.parse(html.match(/var FSK_BWS=(\[[0-9,]*\]);/)[1]);
const cBws = hdr.match(/RX_BWS\[\]\s*=\s*\{([^}]*)\}/)[1].split(",").map(s => +s.trim());
const cRates = [...hdr.matchAll(/\{\s*(\d+),\s*(\d+),\s*(\d+)\s*\}/g)].map(m => m.slice(1).map(Number));

ok("same RX bandwidths", JSON.stringify(bws) === JSON.stringify(cBws));
ok("same rates", JSON.stringify(Object.keys(rates).map(Number).sort()) === JSON.stringify(cRates.map(r => r[0]).sort()));
for (const [baud, dev, bw] of cRates) {
  ok(baud + " deviation", rates[baud] && rates[baud].dev === dev);
  ok(baud + " RX bandwidth", rates[baud] && rates[baud].bw === bw);
  ok(baud + " RX bandwidth accepted by the chip", bws.includes(bw));
}
ok("default 9600 / 39 kHz", rates[9600].bw === 39000 && /fsk:\{freq:432500000,bitRate:9600,deviation:3000,rxBw:39000/.test(html));
ok("changing the rate sets its values", /k==="fsk\.bitRate"&&FSK_RATES\[v\]\)\{ CFG\.fsk\.deviation=FSK_RATES\[v\]\.dev; CFG\.fsk\.rxBw=FSK_RATES\[v\]\.bw; \}/.test(html));
ok("no 9600-only labels left in the FSK section", !/Canal FSK 9600|Subir APRS FSK 9600|\["APRS FSK 9600","APRS FSK 9600"\]/.test(html));

console.log("test_webui_fsk: " + n + " checks, " + failed + " failed");
process.exit(failed ? 1 : 0);
