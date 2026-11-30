/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate. GPL-3.0-or-later.
 *
 * IARU band plan of the WebUI (data_embed/index.html, between IARU BEGIN and IARU END): the same limits and segment
 * warnings as the tracker (IARU_Plan::txWarning, tools/test_cfg_check.js of EA7JRS/APRS-LoRa-Plus).
 *   node tools/tests/test_webui_iaru.js
 */
"use strict";
const fs = require("fs"), path = require("path");
const src = fs.readFileSync(path.join(__dirname, "..", "..", "data_embed", "index.html"), "utf8");
const block = src.split("// ---- IARU BEGIN ----")[1].split("// ---- IARU END ----")[0].replace(/^[^\n]*\n/, "");
const api = new Function("CFG", block + "\nreturn { IARU_REGIONS, IARU_CHANNELS, iaruInBand, iaruTxWarning, iaruIsChannel };")({ lora: { iaruRegion: 1 } });
let n = 0, failed = 0;
const ok = (what, cond) => { n++; if (!cond) { failed++; console.log("FAIL " + what); } };

ok("R1 433.775 in band", api.iaruInBand(1, 433775000));
ok("R1 446 out of band", !api.iaruInBand(1, 446000000));
ok("R1 868 out of band", !api.iaruInBand(1, 868000000));
ok("R2 915 in band (33 cm)", api.iaruInBand(2, 915000000));
ok("R2 445 in band", api.iaruInBand(2, 445000000));
ok("R3 445 out of band", !api.iaruInBand(3, 445000000));
ok("unknown region falls back to R1", api.iaruInBand(9, 433775000) && !api.iaruInBand(9, 915000000));
ok("R1 433.775 no warning", api.iaruTxWarning(1, 433775000) === null);
ok("R1 868 warns: outside", /outside the amateur band of IARU Region 1/.test(api.iaruTxWarning(1, 868000000)[1]));
ok("satellite segment", /satellite/.test(api.iaruTxWarning(1, 436500000)[1]) && /satellite/.test(api.iaruTxWarning(2, 435000000)[1]));
ok("R1 beacon segment", /beacon/.test(api.iaruTxWarning(1, 432450000)[1]));
ok("R1 beacon segment is not R2's", api.iaruTxWarning(2, 432450000) === null);
ok("R2 beacon segment", /beacon/.test(api.iaruTxWarning(2, 432350000)[1]));
ok("R1 channels: 22, as in the tracker", api.IARU_CHANNELS[1].length === 22);
ok("R1 433.775 is a channel", api.iaruIsChannel(1, 433775000));
ok("R1 439.9125 is a channel", api.iaruIsChannel(1, 439912500));
ok("R1 433.900 is not a channel", !api.iaruIsChannel(1, 433900000));
ok("R3 439.100 is a channel", api.iaruIsChannel(3, 439100000));
ok("every listed channel is inside its region", [1, 2, 3].every((r) => api.IARU_CHANNELS[r].every((c) => api.iaruInBand(r, Math.round(c[0] * 1e6)))));
ok("no listed channel raises a segment warning", [1, 2, 3].every((r) => api.IARU_CHANNELS[r].every((c) => api.iaruTxWarning(r, Math.round(c[0] * 1e6)) === null)));
console.log(n + " checks, " + failed + " failed");
process.exit(failed ? 1 : 0);
