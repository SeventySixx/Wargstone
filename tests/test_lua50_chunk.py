import struct
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from decompile_lua import check  # noqa: E402
from lua50_chunk import HEADER, load  # noqa: E402


def string(value):
    return struct.pack("<I", len(value) + 1) + value + b"\0"


def chunk():
    body = string(b"@a.lua") + struct.pack("<I4B", 0, 0, 0, 0, 2)
    body += struct.pack("<III", 0, 0, 0)  # lines, locals, upvalues
    body += struct.pack("<I", 2) + b"\x04" + string(b"ADD_GOLD") + b"\x03" + struct.pack("<f", -2.5)
    body += struct.pack("<III", 0, 1, 0)  # nested functions, instructions
    return HEADER + struct.pack("<f", 31415926.0) + body


class ChunkTest(unittest.TestCase):
    def test_load_and_check(self):
        proto = load(chunk())
        self.assertEqual((proto.source, proto.strings, proto.numbers), ("@a.lua", ["ADD_GOLD"], [-2.5]))
        self.assertEqual(check(proto, "ADD_GOLD(-2.5)"), [])
        self.assertEqual(check(proto, "ADD_GOLD(3)"), ["-2.5"])

    def test_rejects_trailing_bytes(self):
        with self.assertRaises(ValueError):
            load(chunk() + b"\0")


if __name__ == "__main__":
    unittest.main()
