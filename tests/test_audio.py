import struct
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from audio import decode  # noqa: E402


def block(shift, filter_, flag, data):
    return bytes([filter_ << 4 | shift, flag]) + bytes(data).ljust(14, b"\0")


class DecodeTest(unittest.TestCase):
    def test_nibbles_low_first_and_signed(self):
        samples = decode(block(12, 0, 0, [0xF1]))
        self.assertEqual(len(samples), 28)
        self.assertEqual(samples[:3], [1, -1, 0])

    def test_filter_uses_previous_sample(self):
        samples = decode(block(0, 1, 0, [0x01]))  # 4096, then 4096*60/64
        self.assertEqual(samples[:3], [4096, 3840, 3600])

    def test_terminator_block_is_skipped(self):
        self.assertEqual(decode(block(0, 0, 7, [0x77] * 14)), [])


if __name__ == "__main__":
    unittest.main()
