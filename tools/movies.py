"""Game movies: `.pss` (MPEG-2 in a program stream; the audio, if any, in the private packets 0xBD).

Audio [Verified on the files]: every 0xBD packet has 4 bytes of prefix (ff a0 00 00); the stream begins with `SShd`
(length 0x18, encoding, frequency, channels, interleave) and `SSbd` (length, data). Encoding 1 = 16-bit PCM, channels
alternated in blocks of `interleave` bytes.

Usage: py -3.11 tools/movies.py --reference reference YUV (ffmpeg) in analysis/movies_ref/ for tests/test_mpeg2.cpp
     py -3.11 tools/movies.py --frames frames and audio (no longer used: the port decodes the .pss)
     py -3.11 tools/movies.py          converts the extracted .pss into analysis/movies/*.mp4 (requires ffmpeg)
     py -3.11 tools/movies.py --list   lists video and audio of every movie
"""
import struct
import subprocess
import sys
import wave
from pathlib import Path

PAK = Path("analysis/pak/Assets/Movies/ps2")
OUT = Path("analysis/movies")
PREFIX = 4


def private_stream(data):
    """Data of the 0xBD packets, without PES headers and prefix."""
    out = bytearray()
    at = 0
    while at + 6 <= len(data):
        if data[at:at + 3] != b"\0\0\1":
            at = data.find(b"\0\0\1", at + 1)
            if at < 0:
                break
            continue
        stream = data[at + 3]
        if stream == 0xBA:  # pack header
            at += 14 + (data[at + 13] & 7)
            continue
        if stream == 0xB9:  # end of the program
            break
        length = struct.unpack_from(">H", data, at + 4)[0]
        if stream == 0xBD:
            payload = at + 9 + data[at + 8]
            out += data[payload + PREFIX:at + 6 + length]
        at += 6 + length
    return bytes(out)


def audio(data):
    """(frequency, channels, interleaved PCM samples) or None if the movie is silent."""
    stream = private_stream(data)
    if not stream:
        return None
    tag, size, codec, rate, channels, interleave = struct.unpack_from("<4s5I", stream, 0)
    body = 8 + size
    if tag != b"SShd" or codec != 1 or stream[body:body + 4] != b"SSbd":
        raise ValueError("audio in un formato non previsto")
    length = struct.unpack_from("<I", stream, body + 4)[0]
    pcm = stream[body + 8:body + 8 + length]
    return rate, channels, weave(pcm, channels, interleave)


def weave(pcm, channels, interleave):
    """From alternating blocks of `interleave` bytes per channel to interleaved samples."""
    out = bytearray()
    group = channels * interleave
    for at in range(0, len(pcm) - group + 1, group):
        blocks = [pcm[at + c * interleave:at + (c + 1) * interleave] for c in range(channels)]
        for sample in range(0, interleave, 2):
            for block in blocks:
                out += block[sample:sample + 2]
    return bytes(out)


def movies():
    return sorted(PAK.rglob("*.pss"))


def probe(path):
    return subprocess.run(["ffprobe", "-v", "error", "-select_streams", "v", "-show_entries",
                           "stream=width,height,r_frame_rate:format=duration", "-of", "compact=p=0:nk=1", str(path)],
                          capture_output=True, text=True, check=True).stdout.split()


def frames(path, sound, folder):
    """PNG frames and WAV audio for the port (`port/Movies.cpp`)."""
    folder.mkdir(parents=True, exist_ok=True)
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", str(path), str(folder / "%04d.png")], check=True)
    if sound:
        with wave.open(str(folder / "sound.wav"), "wb") as output:
            output.setnchannels(sound[1])
            output.setsampwidth(2)
            output.setframerate(sound[0])
            output.writeframes(sound[2])
    print(folder.as_posix())


def reference(path):
    """YUV 4:2:0 frames decoded by ffmpeg, to compare our decoder."""
    target = Path("analysis/movies_ref") / path.with_suffix(".yuv").name
    target.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", str(path), "-map", "0:v", "-f", "rawvideo", "-pix_fmt", "yuv420p",
                    str(target)], check=True)
    print(target.as_posix())


def main():
    listing = "--list" in sys.argv
    for path in movies():
        if "--reference" in sys.argv:
            if path.parent.name == "PAL":
                reference(path)
            continue
        data = path.read_bytes()
        sound = audio(data)
        name = path.relative_to(PAK)
        if listing:
            text = f"{sound[0]} Hz, {sound[1]} canali, {len(sound[2]) / (2 * sound[1] * sound[0]):.2f} s" if sound else "muto"
            print(name.as_posix(), " ".join(probe(path)), "| audio:", text)
            continue
        if "--frames" in sys.argv:
            frames(path, sound, (OUT / name).with_suffix(""))
            continue
        target = (OUT / name).with_suffix(".mp4")
        target.parent.mkdir(parents=True, exist_ok=True)
        command = ["ffmpeg", "-v", "error", "-y", "-i", str(path)]
        temporary = target.with_suffix(".wav")
        if sound:
            with wave.open(str(temporary), "wb") as output:
                output.setnchannels(sound[1])
                output.setsampwidth(2)
                output.setframerate(sound[0])
                output.writeframes(sound[2])
            command += ["-i", str(temporary), "-map", "0:v", "-map", "1:a", "-c:a", "aac"]
        # the pixels are not square: the 512x512 PAL picture fills a 4:3 screen
        command += ["-c:v", "libx264", "-crf", "18", "-pix_fmt", "yuv420p", "-aspect", "4:3", str(target)]
        subprocess.run(command, check=True)
        temporary.unlink(missing_ok=True)
        print(target.as_posix())


if __name__ == "__main__":
    main()
