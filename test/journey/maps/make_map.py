"""Writes the journey test map: a flat corridor with a spawn, a start line and a finish line (datafile version 4).

usage: make_map.py OUTPUT
The output is the same on every run: the game checks the SHA-256 of the map the server announces.
"""

import struct
import sys
import zlib

WIDTH = 40
HEIGHT = 16
SPAWN_X = 4
START_X = 9
FINISH_X = 33
FLOOR_Y = 14

TILE_SOLID = 1
TILE_START = 33
TILE_FINISH = 34
TILE_SPAWN = 192  # ENTITY_OFFSET + ENTITY_SPAWN

MAPITEMTYPE_VERSION = 0
MAPITEMTYPE_GROUP = 4
MAPITEMTYPE_LAYER = 5
LAYERTYPE_TILES = 2
TILESLAYERFLAG_GAME = 1


def tiles() -> bytes:
    grid = [[0] * WIDTH for _ in range(HEIGHT)]
    for x in range(WIDTH):
        grid[0][x] = TILE_SOLID
        grid[FLOOR_Y + 1][x] = TILE_SOLID
    for y in range(HEIGHT):
        grid[y][0] = TILE_SOLID
        grid[y][WIDTH - 1] = TILE_SOLID
    grid[FLOOR_Y][SPAWN_X] = TILE_SPAWN
    for y in range(1, FLOOR_Y + 1):
        grid[y][START_X] = TILE_START
        grid[y][FINISH_X] = TILE_FINISH
    grid[FLOOR_Y][SPAWN_X] = TILE_SPAWN
    return b"".join(bytes((index, 0, 0, 0)) for row in grid for index in row)


def name(text: str) -> list[int]:
    raw = text.encode()[:11].ljust(12, b"\0")
    # the engine stores each group of four characters, each byte plus 128, in a big-endian integer
    out = []
    for i in range(3):
        value = 0
        for byte in raw[i * 4 : i * 4 + 4]:
            value = (value << 8) | ((byte + 128) & 0xFF)
        out.append(struct.unpack(">i", struct.pack(">I", value))[0])
    out[2] = (out[2] & ~0xFF) | 0
    return out


def items() -> tuple[list[tuple[int, int, list[int]]], list[bytes]]:
    data = [zlib.compress(tiles(), 9)]
    group = [3, 0, 0, 100, 100, 0, 1, 0, 0, 0, 0, 0, *name("Game")]
    layer = [
        0, LAYERTYPE_TILES, 0,  # CMapItemLayer
        4, WIDTH, HEIGHT, TILESLAYERFLAG_GAME,
        255, 255, 255, 255, -1, 0, -1, 0,  # color, color env, offset, image, data index
        *name("Game"),
        -1, -1, -1, -1, -1,  # tele, speedup, front, switch, tune
    ]  # fmt: skip
    return [
        (MAPITEMTYPE_VERSION, 0, [1]),
        (MAPITEMTYPE_GROUP, 0, group),
        (MAPITEMTYPE_LAYER, 0, layer),
    ], data


def build() -> bytes:
    entries, blobs = items()
    raw_sizes = [len(tiles())]
    types: list[tuple[int, int, int]] = []
    item_bytes = b""
    item_offsets: list[int] = []
    for type_id in sorted({t for t, _, _ in entries}):
        start = len(item_offsets)
        count = 0
        for t, ident, ints in entries:
            if t != type_id:
                continue
            item_offsets.append(len(item_bytes))
            item_bytes += struct.pack("<ii", (t << 16) | ident, len(ints) * 4)
            item_bytes += struct.pack(f"<{len(ints)}i", *ints)
            count += 1
        types.append((type_id, start, count))
    data_offsets = []
    data_bytes = b""
    for blob in blobs:
        data_offsets.append(len(data_bytes))
        data_bytes += blob
    body = b"".join(struct.pack("<iii", *t) for t in types)
    body += struct.pack(f"<{len(item_offsets)}i", *item_offsets)
    body += struct.pack(f"<{len(data_offsets)}i", *data_offsets)
    body += struct.pack(f"<{len(raw_sizes)}i", *raw_sizes)
    body += item_bytes
    size_before_data = 36 + len(body)
    total = size_before_data + len(data_bytes)
    header = b"DATA" + struct.pack(
        "<8i", 4, total - 16, total - 16 - len(data_bytes), len(types), len(item_offsets), len(blobs), len(item_bytes), len(data_bytes)
    )
    return header + body + data_bytes


def main() -> int:
    if len(sys.argv) != 2:
        print(__doc__, file=sys.stderr)
        return 2
    with open(sys.argv[1], "wb") as out:
        out.write(build())
    return 0


if __name__ == "__main__":
    sys.exit(main())
