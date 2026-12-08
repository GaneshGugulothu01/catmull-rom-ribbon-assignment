"""Create the tiny, dependency-free PNG texture used in the demo."""
import struct
import zlib

width = height = 128
rows = []
for y in range(height):
    row = bytearray([0])
    for x in range(width):
        band = ((x // 16) + (y // 16)) % 2
        wave = int(35 * (0.5 + 0.5 * __import__("math").sin(x * 0.12 + y * 0.07)))
        if band:
            row.extend((35 + wave, 115 + wave, 205))
        else:
            row.extend((225, 155 + wave, 55 + wave))
    rows.append(bytes(row))

def chunk(kind, data):
    body = kind + data
    return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body) & 0xffffffff)

png = b"\x89PNG\r\n\x1a\n"
png += chunk(b"IHDR", struct.pack(">2I5B", width, height, 8, 2, 0, 0, 0))
png += chunk(b"IDAT", zlib.compress(b"".join(rows), 9))
png += chunk(b"IEND", b"")
with open("sample_texture.png", "wb") as image:
    image.write(png)
print("Wrote sample_texture.png")
