#!/usr/bin/env python3
"""Garante que os mipmap-*/ic_launcher.png sejam PNGs validos.

Os arquivos do repo estavam como texto base64 com dados de imagem corrompidos, e o AAPT2 do build
release (que otimiza PNGs) falha com isso. Para cada icone: se ja e um PNG valido, fica; se e
base64 de um PNG valido, e decodificado; senao, e gerado um icone padrao (so biblioteca padrao).
"""
import base64
import struct
import sys
import zlib
from pathlib import Path

SIZES = {"mipmap-mdpi": 48, "mipmap-hdpi": 72, "mipmap-xhdpi": 96,
         "mipmap-xxhdpi": 144, "mipmap-xxxhdpi": 192}
MAGIC = b"\x89PNG\r\n\x1a\n"


def valid_png(data: bytes) -> bool:
    if not data.startswith(MAGIC):
        return False
    pos, idat, seen_end = len(MAGIC), b"", False
    try:
        while pos < len(data):
            length, ctype = struct.unpack(">I4s", data[pos:pos + 8])
            body = data[pos + 8:pos + 8 + length]
            crc = struct.unpack(">I", data[pos + 8 + length:pos + 12 + length])[0]
            if len(body) != length or zlib.crc32(ctype + body) & 0xFFFFFFFF != crc:
                return False
            if ctype == b"IDAT":
                idat += body
            if ctype == b"IEND":
                seen_end = True
            pos += 12 + length
        return seen_end and len(zlib.decompress(idat)) > 0
    except Exception:
        return False


def chunk(ctype: bytes, body: bytes) -> bytes:
    return (struct.pack(">I", len(body)) + ctype + body
            + struct.pack(">I", zlib.crc32(ctype + body) & 0xFFFFFFFF))


def make_icon(size: int) -> bytes:
    """Fondo azul-verdoso redondeado con un circulo claro (lente) y un punto: RGBA."""
    bg, ring, glass = (18, 94, 112), (235, 245, 248), (90, 190, 205)
    c, r_out, r_in = (size - 1) / 2, size * 0.34, size * 0.25
    corner = size * 0.22
    rows = []
    for y in range(size):
        row = bytearray([0])  # filtro 0
        for x in range(size):
            # esquinas redondeadas transparentes
            dx = max(corner - x, x - (size - 1 - corner), 0)
            dy = max(corner - y, y - (size - 1 - corner), 0)
            if dx * dx + dy * dy > corner * corner:
                row += bytes((0, 0, 0, 0))
                continue
            d = ((x - c) ** 2 + (y - c) ** 2) ** 0.5
            col = ring if r_in <= d <= r_out else glass if d < r_in else bg
            row += bytes(col) + b"\xff"
        rows.append(bytes(row))
    raw = b"".join(rows)
    return (MAGIC + chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def main(res: Path) -> int:
    for d in sorted(res.glob("mipmap-*")):
        f = d / "ic_launcher.png"
        if not f.exists():
            continue
        data = f.read_bytes()
        if valid_png(data):
            print(f"{f}: ok")
            continue
        try:
            decoded = base64.b64decode(data.strip(), validate=False)
        except Exception:
            decoded = b""
        if valid_png(decoded):
            f.write_bytes(decoded)
            print(f"{f}: decodificado de base64")
            continue
        f.write_bytes(make_icon(SIZES.get(d.name, 96)))
        print(f"{f}: invalido, gerado icone padrao")
    return 0


if __name__ == "__main__":
    sys.exit(main(Path(sys.argv[1] if len(sys.argv) > 1 else "android/app/src/main/res")))
