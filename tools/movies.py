"""Filmati del gioco: `.pss` (MPEG-2 in un program stream; l'audio, se c'è, nei pacchetti privati 0xBD).

Audio [Verificato sui file]: ogni pacchetto 0xBD ha 4 byte di prefisso (ff a0 00 00); il flusso comincia con `SShd`
(lunghezza 0x18, codifica, frequenza, canali, interleave) e `SSbd` (lunghezza, dati). Codifica 1 = PCM a 16 bit,
canali alternati a blocchi di `interleave` byte.

Uso: py -3.11 tools/movies.py --reference YUV di riferimento (ffmpeg) in analysis/movies_ref/ per tests/test_mpeg2.cpp
     py -3.11 tools/movies.py --frames fotogrammi e audio (non più usati: il porting decodifica i .pss)
     py -3.11 tools/movies.py          converte i .pss estratti in analysis/movies/*.mp4 (richiede ffmpeg)
     py -3.11 tools/movies.py --list   elenca video e audio di ogni filmato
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
    """Dati dei pacchetti 0xBD, senza intestazioni PES e prefisso."""
    out = bytearray()
    at = 0
    while at + 6 <= len(data):
        if data[at:at + 3] != b"\0\0\1":
            at = data.find(b"\0\0\1", at + 1)
            if at < 0:
                break
            continue
        stream = data[at + 3]
        if stream == 0xBA:  # intestazione di pacco
            at += 14 + (data[at + 13] & 7)
            continue
        if stream == 0xB9:  # fine del programma
            break
        length = struct.unpack_from(">H", data, at + 4)[0]
        if stream == 0xBD:
            payload = at + 9 + data[at + 8]
            out += data[payload + PREFIX:at + 6 + length]
        at += 6 + length
    return bytes(out)


def audio(data):
    """(frequenza, canali, campioni PCM interlacciati) o None se il filmato è muto."""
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
    """Da blocchi alternati di `interleave` byte per canale a campioni interlacciati."""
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
    """Fotogrammi PNG e audio WAV per il porting (`port/Movies.cpp`)."""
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
    """Fotogrammi YUV 4:2:0 decodificati da ffmpeg, per confrontare il nostro decodificatore."""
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
        # i pixel non sono quadrati: l'immagine PAL 512x512 riempie uno schermo 4:3
        command += ["-c:v", "libx264", "-crf", "18", "-pix_fmt", "yuv420p", "-aspect", "4:3", str(target)]
        subprocess.run(command, check=True)
        temporary.unlink(missing_ok=True)
        print(target.as_posix())


if __name__ == "__main__":
    main()
