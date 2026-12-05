"""Writer for the compact building file (.tmb) read by ATMRealWorld.

Layout (little endian):
  char[4]  'TMB1'
  uint32   cell size in cm (30000)
  uint32   number of cells
  per cell (directory, 24 bytes each): int32 cellX, int32 cellY, uint32 dataOffset (from the start of the data region),
                                       uint32 buildingCount, uint32 byteLength, uint32 reserved
  data region: per cell, per building: uint8 class, uint8 vertexCount, uint16 heightCm,
                                       vertexCount x (int16 x, int16 y)  = cm relative to the cell's minimum corner
Buildings belong to the cell that contains their first vertex' average (centroid) so a footprint may overhang its cell by
a few hundred metres at most; int16 (+-327 m) covers that.

A footprint in, as used by the pipeline: [cls, heightCm, x0, y0, x1, y1, ...] in game cm.
"""
import struct

CELL = 30000


def write_tmb(path, footprints):
    cells = {}
    for f in footprints:
        cls, h = f[0], f[1]
        xs, ys = f[2::2], f[3::2]
        n = len(xs)
        if n < 3 or n > 255:
            continue
        cx = int(sum(xs) / n // CELL)
        cy = int(sum(ys) / n // CELL)
        ox, oy = cx * CELL, cy * CELL
        rec = struct.pack('<BBH', min(cls, 255), n, min(int(h), 65535))
        ok = True
        for x, y in zip(xs, ys):
            rx, ry = int(x) - ox, int(y) - oy
            if not (-32768 <= rx <= 32767 and -32768 <= ry <= 32767):
                ok = False
                break
            rec += struct.pack('<hh', rx, ry)
        if ok:
            cells.setdefault((cx, cy), []).append(rec)
    keys = sorted(cells)
    data = bytearray()
    directory = bytearray()
    total = 0
    for k in keys:
        blob = b''.join(cells[k])
        directory += struct.pack('<iiIIII', k[0], k[1], len(data), len(cells[k]), len(blob), 0)
        data += blob
        total += len(cells[k])
    with open(path, 'wb') as f:
        f.write(b'TMB1' + struct.pack('<II', CELL, len(keys)))
        f.write(directory)
        f.write(data)
    return total, len(keys), 12 + len(directory) + len(data)


def read_tmb_header(path):
    with open(path, 'rb') as f:
        magic = f.read(4)
        cell, n = struct.unpack('<II', f.read(8))
        cells = [struct.unpack('<iiIIII', f.read(24)) for _ in range(n)]
    return magic, cell, cells
