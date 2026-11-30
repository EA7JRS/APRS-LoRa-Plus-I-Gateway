#!/usr/bin/env python3
# Copyright (C) 2026 Manuel - EA7JRS
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Ficheros del instalador web para APRS LoRa+ iGate. El instalador es el del tracker (GitHub Pages de EA7JRS/APRS-LoRa-Plus):
# su workflow descarga web-site-gateway.zip de la release del iGate con la misma version y lo pone en gateway/.
#
#   make_web_assets.py board --board ENV --build-dir .pio/build/ENV --boot-app0 PATH --out DIR
#   make_web_assets.py site --root DIR
#
# Estructura (dentro de gateway/ en el sitio del instalador):
#   latest.json                                   {"device":"gateway","version","boards":{ENV:{"version","chip","ota"}}}
#   firmware/<ENV>/{bootloader,partitions,boot_app0,firmware}.bin    (ESP Web Tools)
#   manifests/<ENV>.json                          para <esp-web-install-button>
#   ota/<ENV>.json                                {"version","size","sha256","url","ota"}
#
# El chip no se pasa a mano: se lee de la cabecera de la imagen (esp_image_header_t.chip_id).
import argparse
import hashlib
import json
import os
import re
import shutil
import struct
import sys

CHIP_BY_ID = {0x0000: "esp32", 0x0002: "esp32s2", 0x0005: "esp32c3", 0x0009: "esp32s3"}
CHIP_FAMILY = {"esp32": "ESP32", "esp32s2": "ESP32-S2", "esp32s3": "ESP32-S3", "esp32c3": "ESP32-C3"}
BOOTLOADER_OFFSET = {"esp32": 0x1000, "esp32s2": 0x1000, "esp32s3": 0x0, "esp32c3": 0x0}


def read_version(src="src/LoRa_APRS_iGate.cpp"):
    with open(src, encoding="utf-8") as f:
        m = re.search(r'String\s+versionNumber\s*=\s*"([^"]+)"', f.read())
    if not m:
        sys.exit("versionNumber not found in " + src)
    return m.group(1)


def chip_of(image):
    with open(image, "rb") as f:
        head = f.read(16)
    if len(head) < 16 or head[0] != 0xE9:
        sys.exit("%s is not an ESP image" % image)
    chip_id = struct.unpack_from("<H", head, 12)[0]
    if chip_id not in CHIP_BY_ID:
        sys.exit("%s: chip id 0x%04x not supported" % (image, chip_id))
    return CHIP_BY_ID[chip_id]


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()


def has_ota(partitions):
    with open(partitions, "rb") as f:
        data = f.read()
    apps = 0
    for i in range(0, len(data) - 31, 32):
        magic, ptype, subtype, _, _ = struct.unpack_from("<HBBII", data, i)
        if magic != 0x50AA:
            break
        if ptype == 0 and (subtype == 0x00 or 0x10 <= subtype <= 0x1F):
            apps += 1
    return apps >= 2


def cmd_board(a):
    version = read_version()
    src = {"bootloader.bin": os.path.join(a.build_dir, "bootloader.bin"), "partitions.bin": os.path.join(a.build_dir, "partitions.bin"),
           "boot_app0.bin": a.boot_app0, "firmware.bin": os.path.join(a.build_dir, "firmware.bin")}
    for name, path in src.items():
        if not path or not os.path.isfile(path):
            sys.exit("missing %s (%s)" % (name, path))
    chip = chip_of(src["firmware.bin"])
    fw_dir = os.path.join(a.out, "firmware", a.board)
    os.makedirs(fw_dir, exist_ok=True)
    os.makedirs(os.path.join(a.out, "ota"), exist_ok=True)
    os.makedirs(os.path.join(a.out, "manifests"), exist_ok=True)
    for name, path in src.items():
        shutil.copyfile(path, os.path.join(fw_dir, name))
    parts = [{"path": "../firmware/%s/%s" % (a.board, n), "offset": o} for n, o in
             (("bootloader.bin", BOOTLOADER_OFFSET[chip]), ("partitions.bin", 0x8000), ("boot_app0.bin", 0xE000), ("firmware.bin", 0x10000))]
    # Sin la particion de datos: la configuracion guardada en la placa se conserva al reinstalar
    manifest = {"name": "APRS LoRa+ iGate %s" % a.board, "version": version, "new_install_prompt_erase": False,
                "builds": [{"chipFamily": CHIP_FAMILY[chip], "parts": parts}]}
    with open(os.path.join(a.out, "manifests", a.board + ".json"), "w") as f:
        json.dump(manifest, f, indent=2)
    fw = os.path.join(fw_dir, "firmware.bin")
    info = {"board": a.board, "chip": chip, "version": version, "size": os.path.getsize(fw), "sha256": sha256(fw),
            "url": "firmware/%s/firmware.bin" % a.board, "ota": has_ota(src["partitions.bin"])}
    with open(os.path.join(a.out, "ota", a.board + ".json"), "w") as f:
        json.dump(info, f, indent=2)
    print("%s: version %s, %s, %d bytes" % (a.board, version, chip, info["size"]))


def cmd_site(a):
    boards = {}
    ota_dir = os.path.join(a.root, "ota")
    for name in sorted(os.listdir(ota_dir)):
        if name.endswith(".json"):
            with open(os.path.join(ota_dir, name)) as f:
                d = json.load(f)
            boards[d["board"]] = {"version": d["version"], "chip": d["chip"], "ota": d["ota"]}
    if not boards:
        sys.exit("no boards in " + ota_dir)
    versions = {b["version"] for b in boards.values()}
    if len(versions) != 1:
        sys.exit("boards with different versions: %s" % sorted(versions))
    with open(os.path.join(a.root, "latest.json"), "w") as f:
        json.dump({"device": "gateway", "version": versions.pop(), "boards": boards}, f, indent=2)
    print("gateway site: %d boards" % len(boards))


def cmd_list(a):
    # Entornos de PlatformIO del proyecto (uno por placa), como JSON para la matriz de GitHub Actions
    envs = []
    for d in sorted(os.listdir("variants")):
        ini = os.path.join("variants", d, "platformio.ini")
        if os.path.isfile(ini):
            with open(ini, encoding="utf-8") as f:
                envs += re.findall(r"^\[env:([^\]]+)\]", f.read(), re.M)
    print(json.dumps(sorted(set(envs))))


def main():
    p = argparse.ArgumentParser()
    sub = p.add_subparsers(dest="cmd", required=True)
    b = sub.add_parser("board")
    b.add_argument("--board", required=True)
    b.add_argument("--build-dir", required=True)
    b.add_argument("--boot-app0", required=True)
    b.add_argument("--out", required=True)
    b.set_defaults(fn=cmd_board)
    s = sub.add_parser("site")
    s.add_argument("--root", required=True)
    s.set_defaults(fn=cmd_site)
    l = sub.add_parser("list")
    l.set_defaults(fn=cmd_list)
    a = p.parse_args()
    a.fn(a)


if __name__ == "__main__":
    main()
