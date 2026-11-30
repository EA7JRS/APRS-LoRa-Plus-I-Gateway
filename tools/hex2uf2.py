#!/usr/bin/env python3
# APRS LoRa+ Digi - Copyright (C) 2026 Manuel - EA7JRS - GPL-3.0-or-later
#
# Pasa un firmware Intel HEX a UF2 para el bootloader de Adafruit del nRF52840 (ProMicro / nice!nano / FakeTec): se
# arrastra el .uf2 a la unidad que aparece al pulsar reset dos veces. Formato UF2: bloques de 512 bytes con 256 de datos.
#   python3 tools/hex2uf2.py firmware.hex firmware.uf2
import struct
import sys

FAMILY_NRF52840 = 0xADA52840
MAGIC0, MAGIC1, MAGIC_END = 0x0A324655, 0x9E5D5157, 0x0AB16F30
FLAG_FAMILY = 0x00002000
PAYLOAD = 256


def read_hex(path):
    """Devuelve {direccion: byte} del fichero Intel HEX."""
    memory, upper = {}, 0
    with open(path) as f:
        for number, line in enumerate(f, 1):
            line = line.strip()
            if not line:
                continue
            if line[0] != ":":
                raise ValueError("line %d: not Intel HEX" % number)
            raw = bytes.fromhex(line[1:])
            count, address, kind = raw[0], (raw[1] << 8) | raw[2], raw[3]
            data = raw[4:4 + count]
            if len(raw) != count + 5 or (sum(raw) & 0xFF) != 0:
                raise ValueError("line %d: bad length or checksum" % number)
            if kind == 0:
                for i, b in enumerate(data):
                    memory[upper + address + i] = b
            elif kind == 1:
                break
            elif kind == 2:
                upper = ((data[0] << 8) | data[1]) << 4
            elif kind == 4:
                upper = ((data[0] << 8) | data[1]) << 16
            # 3 y 5 (direccion de arranque) no llevan datos
    return memory


def to_uf2(memory, family=FAMILY_NRF52840):
    pages = sorted({address // PAYLOAD for address in memory})
    blocks = []
    for index, page in enumerate(pages):
        base = page * PAYLOAD
        data = bytes(memory.get(base + i, 0xFF) for i in range(PAYLOAD))
        head = struct.pack("<8I", MAGIC0, MAGIC1, FLAG_FAMILY, base, PAYLOAD, index, len(pages), family)
        blocks.append(head + data + bytes(476 - PAYLOAD) + struct.pack("<I", MAGIC_END))
    return b"".join(blocks)


def main():
    if len(sys.argv) != 3:
        sys.exit("usage: hex2uf2.py firmware.hex firmware.uf2")
    memory = read_hex(sys.argv[1])
    if not memory:
        sys.exit("no data in " + sys.argv[1])
    image = to_uf2(memory)
    with open(sys.argv[2], "wb") as f:
        f.write(image)
    print("%s: %d bytes from 0x%X to 0x%X, %d UF2 blocks" % (sys.argv[2], len(memory), min(memory), max(memory), len(image) // 512))


if __name__ == "__main__":
    main()
