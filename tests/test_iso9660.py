import struct
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from iso9660 import SECTOR, parse_records  # noqa: E402


def record(name, lba, size, flags=0):
    length = 33 + len(name) + (len(name) + 1) % 2
    data = bytearray(length)
    data[0] = length
    struct.pack_into("<I", data, 2, lba)
    struct.pack_into("<I", data, 10, size)
    data[25] = flags
    data[32] = len(name)
    data[33:33 + len(name)] = name
    return bytes(data)


class ParseRecordsTest(unittest.TestCase):
    def test_skips_self_and_parent_and_strips_version(self):
        data = record(b"\x00", 1, 2048, 2) + record(b"\x01", 1, 2048, 2) + record(b"A.TXT;1", 20, 5)
        self.assertEqual(list(parse_records(data)), [("A.TXT", 20, 5, False)])

    def test_continues_on_next_sector_after_padding(self):
        first = record(b"DIR", 30, 2048, 2)
        data = first.ljust(SECTOR, b"\x00") + record(b"B;1", 40, 7)
        self.assertEqual(list(parse_records(data)), [("DIR", 30, 2048, True), ("B", 40, 7, False)])


if __name__ == "__main__":
    unittest.main()
