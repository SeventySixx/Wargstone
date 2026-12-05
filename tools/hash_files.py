"""Calcola dimensione, CRC32, MD5, SHA-1 e SHA-256 dei file (sola lettura)."""
import hashlib
import sys
import zlib


def hash_file(path):
    crc = 0
    size = 0
    digests = [hashlib.md5(), hashlib.sha1(), hashlib.sha256()]
    with open(path, "rb") as stream:
        while chunk := stream.read(1 << 20):
            size += len(chunk)
            crc = zlib.crc32(chunk, crc)
            for digest in digests:
                digest.update(chunk)
    return size, f"{crc:08x}", *(d.hexdigest() for d in digests)


if __name__ == "__main__":
    for file_path in sys.argv[1:]:
        values = hash_file(file_path)
        print(file_path)
        for label, value in zip(("size", "crc32", "md5", "sha1", "sha256"), values):
            print(f"  {label:7}{value}")
