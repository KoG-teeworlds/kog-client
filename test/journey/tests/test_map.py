import struct
import sys
import unittest
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "maps"))

import make_map


def parse(blob: bytes) -> tuple[dict[int, list[list[int]]], list[bytes]]:
    magic, version, size, swaplen, num_types, num_items, num_data, item_size, data_size = struct.unpack_from("<4s8i", blob)
    assert magic == b"DATA" and version == 4
    assert len(blob) == size + 16
    assert swaplen == size - data_size
    pos = 36
    types = [struct.unpack_from("<3i", blob, pos + 12 * i) for i in range(num_types)]
    pos += 12 * num_types
    offsets = struct.unpack_from(f"<{num_items}i", blob, pos)
    pos += 4 * num_items
    data_offsets = struct.unpack_from(f"<{num_data}i", blob, pos)
    pos += 4 * num_data
    raw_sizes = struct.unpack_from(f"<{num_data}i", blob, pos)
    pos += 4 * num_data
    items_at = pos
    data_at = items_at + item_size
    items: dict[int, list[list[int]]] = {}
    for type_id, start, count in types:
        for index in range(start, start + count):
            head, length = struct.unpack_from("<ii", blob, items_at + offsets[index])
            assert head >> 16 == type_id
            items.setdefault(type_id, []).append(list(struct.unpack_from(f"<{length // 4}i", blob, items_at + offsets[index] + 8)))
    data = []
    for i, offset in enumerate(data_offsets):
        end = data_offsets[i + 1] if i + 1 < num_data else data_size
        raw = zlib.decompress(blob[data_at + offset : data_at + end])
        assert len(raw) == raw_sizes[i]
        data.append(raw)
    return items, data


class MapTest(unittest.TestCase):
    def test_structure(self) -> None:
        items, data = parse(make_map.build())
        self.assertEqual(len(items[make_map.MAPITEMTYPE_GROUP]), 1)
        layer = items[make_map.MAPITEMTYPE_LAYER][0]
        self.assertEqual(len(layer), 23)
        self.assertEqual(layer[1], make_map.LAYERTYPE_TILES)
        self.assertEqual((layer[4], layer[5], layer[6]), (make_map.WIDTH, make_map.HEIGHT, make_map.TILESLAYERFLAG_GAME))
        self.assertEqual(len(data[0]), make_map.WIDTH * make_map.HEIGHT * 4)

    def test_spawn_start_and_finish_exist_in_order(self) -> None:
        _, data = parse(make_map.build())
        tiles = data[0][::4]
        row = tiles[make_map.FLOOR_Y * make_map.WIDTH : (make_map.FLOOR_Y + 1) * make_map.WIDTH]
        self.assertEqual(row[make_map.SPAWN_X], make_map.TILE_SPAWN)
        self.assertEqual(row[make_map.START_X], make_map.TILE_START)
        self.assertEqual(row[make_map.FINISH_X], make_map.TILE_FINISH)
        self.assertLess(make_map.SPAWN_X, make_map.START_X)
        self.assertLess(make_map.START_X, make_map.FINISH_X)

    def test_output_is_deterministic(self) -> None:
        self.assertEqual(make_map.build(), make_map.build())


if __name__ == "__main__":
    unittest.main()
