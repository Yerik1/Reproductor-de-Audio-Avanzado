#!/usr/bin/env python3
"""Convierte el ELF del Nios V en un archivo Intel HEX para inicializar la RAM on-chip.

Cada registro contiene una palabra de 32 bits (direccion de palabra, byte mas significativo
primero), que es el formato que Quartus espera para una memoria de 32 bits de ancho.
Solo se copian los segmentos PT_LOAD; el resto de la memoria queda en cero.
Uso: elf2hex.py programa.elf ram.hex [--size BYTES] [--base DIRECCION]
"""
import argparse
import struct
import sys

PT_LOAD = 1


def load_image(path, base, size):
    data = open(path, "rb").read()
    if data[:4] != b"\x7fELF" or data[4] != 1 or data[5] != 1:
        sys.exit(f"{path}: se esperaba un ELF de 32 bits little endian")
    phoff, = struct.unpack_from("<I", data, 28)
    phentsize, phnum = struct.unpack_from("<HH", data, 42)
    image = bytearray(size)
    used = 0
    for i in range(phnum):
        p_type, p_offset, _vaddr, p_paddr, p_filesz, p_memsz = struct.unpack_from(
            "<IIIIII", data, phoff + i * phentsize)
        if p_type != PT_LOAD or p_memsz == 0:
            continue
        start = p_paddr - base
        if start < 0 or start + p_memsz > size:
            sys.exit(f"segmento en 0x{p_paddr:08X} ({p_memsz} B) fuera de la RAM de {size} B")
        image[start:start + p_filesz] = data[p_offset:p_offset + p_filesz]
        used = max(used, start + p_memsz)
    return image, used


def record(addr, rtype, payload):
    body = bytes([len(payload), (addr >> 8) & 0xFF, addr & 0xFF, rtype]) + payload
    return ":" + body.hex().upper() + f"{(-sum(body)) & 0xFF:02X}\n"


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("elf")
    ap.add_argument("hex")
    ap.add_argument("--size", type=lambda x: int(x, 0), default=262144)
    ap.add_argument("--base", type=lambda x: int(x, 0), default=0)
    a = ap.parse_args()
    if a.size % 4 or a.size // 4 > 0x10000:
        sys.exit("el tamano debe ser multiplo de 4 y de 256 KB como maximo")
    image, used = load_image(a.elf, a.base, a.size)
    with open(a.hex, "w") as f:
        for w in range(a.size // 4):
            word, = struct.unpack_from("<I", image, 4 * w)
            f.write(record(w, 0x00, struct.pack(">I", word)))
        f.write(":00000001FF\n")
    print(f"{a.hex}: {used} de {a.size} bytes usados ({100.0 * used / a.size:.1f} %)")


if __name__ == "__main__":
    main()
