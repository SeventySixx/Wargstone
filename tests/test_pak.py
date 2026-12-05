import io
import struct
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from pak import parse_directory, safe_name  # noqa: E402


def archive(words, names):
    table = struct.pack(f"<{len(words)}I", *words)
    header = struct.pack("<4I", len(table) + len(names), len(table), 1, 2048)
    return io.BytesIO(header.ljust(2048, b"\0") + table + names)


class PakTest(unittest.TestCase):
    def test_depth_first_tree(self):
        names = b"\\0A\0B\0f\0g\0"
        a, b, f, g = 2, 4, 6, 8
        words = [0, 0, 0, 2, 0,  # radice: due cartelle
                 a, 1, 0, 0, 0, b, 1, 0, 0, 0,  # intestazioni di A e B
                 f, 10, 3,  # file di A
                 g, 11, 4]  # file di B
        files = parse_directory(archive(words, names))
        self.assertEqual([(x.path, x.sector, x.size) for x in files], [("A/f", 10, 3), ("B/g", 11, 4)])

    def test_rejects_traversal_names(self):
        for name in ("..", "a/b", "a\b", "C:", ""):
            with self.assertRaises(ValueError):
                safe_name(name)


if __name__ == "__main__":
    unittest.main()
