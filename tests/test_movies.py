import struct
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from movies import audio, weave  # noqa: E402


def packet(stream, body):
    return b"\0\0\1" + bytes([stream]) + struct.pack(">H", len(body)) + body


class MovieAudioTest(unittest.TestCase):
    def test_weave_two_channels(self):
        self.assertEqual(weave(b"L1L2R1R2", 2, 4), b"L1R1L2R2")

    def test_private_packets_are_joined_without_prefix(self):
        stream = b"SShd" + struct.pack("<5I", 24, 1, 44100, 2, 2) + bytes(8) + b"SSbd" + struct.pack("<I", 4) + b"LLRR"
        header = b"\x80\x00\x00"  # intestazione PES senza campi aggiuntivi
        data = packet(0xBD, header + b"\xff\xa0\0\0" + stream[:10]) + packet(0xE0, b"video") \
            + packet(0xBD, header + b"\xff\xa0\0\0" + stream[10:])
        self.assertEqual(audio(data), (44100, 2, b"LLRR"))

    def test_silent_movie(self):
        self.assertIsNone(audio(packet(0xE0, b"video")))


if __name__ == "__main__":
    unittest.main()
