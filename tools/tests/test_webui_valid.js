/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Validacion del indicativo de la WebUI: mismas reglas y casos que CallsignCheck / Licence de la app Android.
 *   node tools/tests/test_webui_valid.js
 */
const fs = require("fs");
const html = fs.readFileSync(__dirname + "/../../data_embed/index.html", "utf8");
const a = html.indexOf("// ---- VALID BEGIN ----"), b = html.indexOf("// ---- VALID END ----");
if (a < 0 || b < 0) { console.log("FALLO: no se encuentra el bloque VALID"); process.exit(1); }
eval(html.slice(a, b) + "\nglobalThis.amateurCall=amateurCall;globalThis.dmrIdOf=dmrIdOf;globalThis.radioIdCheck=radioIdCheck;");
let ok = 0, bad = 0;
function eq(name, got, want) { if (JSON.stringify(got) === JSON.stringify(want)) ok++; else { bad++; console.log("FALLO " + name + ": " + JSON.stringify(got) + " != " + JSON.stringify(want)); } }

eq("base", amateurCall("ea7jrs-10"), "EA7JRS");
eq("espacios", amateurCall(" EA7JRS "), "EA7JRS");
eq("N0CALL", amateurCall("N0CALL-10"), "");
eq("NOCALL", amateurCall("NOCALL"), "");
eq("solo letras", amateurCall("IGATE"), "");
eq("vacio", amateurCall(""), "");
eq("2 cifras prefijo", amateurCall("3A2XX"), "3A2XX");
eq("letra + cifra", amateurCall("S51AB-1"), "S51AB");
eq("una letra", amateurCall("W1AW"), "W1AW");
eq("acaba en cifra", amateurCall("EA7JR5"), "");
eq("id 7 cifras", dmrIdOf("2147001"), 2147001);
eq("id corto", dmrIdOf("214700"), 0);
eq("id largo", dmrIdOf("21470011"), 0);
eq("id con letras", dmrIdOf("21470a1"), 0);
eq("id con espacios", dmrIdOf(" 2147001 "), 2147001);
eq("id vacio", dmrIdOf(""), 0);
const j = { count: 3, results: [{ id: 2147001, callsign: "EA7JRS" }, { id: 2147002, callsign: "ea7jrs " }, { id: 2147999, callsign: "EA7JRSX" }] };
eq("primer id", radioIdCheck(j, "EA7JRS", 2147001), { r: 0, ids: [2147001, 2147002] });
eq("segundo id", radioIdCheck(j, "EA7JRS", 2147002).r, 0);
eq("id de otro indicativo", radioIdCheck(j, "EA7JRS", 2147999).r, 3);
eq("id que no existe", radioIdCheck(j, "EA7JRS", 1234567).r, 3);
eq("indicativo que no esta", radioIdCheck(j, "EA7XYZ", 2147001).r, 2);
eq("sin resultados", radioIdCheck({ count: 0, results: [] }, "EA7JRS", 2147001).r, 2);
eq("respuesta rara", radioIdCheck({ error: "x" }, "EA7JRS", 2147001).r, 1);
eq("respuesta nula", radioIdCheck(null, "EA7JRS", 2147001).r, 1);
console.log(bad ? bad + " FALLOS" : ok + " comprobaciones correctas");
process.exit(bad ? 1 : 0);
