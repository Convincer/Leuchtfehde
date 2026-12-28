"""Build a runtime LFA1 with only the records consumed by this renderer."""
from pathlib import Path
import struct
from itertools import groupby
import sys
import shutil

SOURCE = Path(__file__).resolve().parents[1] / "assets"
CLIPS = ("defeat", "click", "victory", "gain", "loss", "pulse")
# Keep in sync with artwork_open and liquid_atlas. The SDL startup test
# runs on the reduced pack in CI.
SPRITES = (164,195,148,165,214,167,185,163,142,179,198,181,215,144,202,190,
           216,196,160,155,171,211,172,184,178,205,182,192,177)


def opaque_runs(texture):
    """An opaque RGBA run stores count, red, green, blue."""
    pixels = texture[8:]
    if set(pixels[3::4]) != {255}:
        return None
    runs = bytearray(texture[:8])
    for pixel, group in groupby(memoryview(pixels).cast("I")):
        rgb = pixel.to_bytes(4, sys.byteorder)[:3]
        count = sum(1 for _ in group)
        while count:
            length = min(count, 255)
            runs.append(length)
            runs.extend(rgb)
            count -= length
    decoded = b"".join((runs[i+1:i+4] + bytes([255])) * runs[i]
                       for i in range(8, len(runs), 4))
    if decoded != pixels:
        raise ValueError("RGB round-trip failed")
    return runs if len(runs) < len(texture) else None


def pack(output, desktop=True):
    data = (SOURCE / "leuchtfehde.lfa").read_bytes()
    magic, count = struct.unpack_from("<4sI", data)
    if magic != b"LFA1":
        raise ValueError("Invalid LFA1")
    pos = 8
    records = {}
    keep = set()
    for _ in range(count):
        key, kind, name, size = struct.unpack_from("<4I", data, pos)
        start = pos + 16 + name
        end = start + size
        if key in records or end > len(data):
            raise ValueError(key)
        record = data[pos:end]
        if kind == 2 and size > 1000000:
            if desktop:
                runs = opaque_runs(data[start:end])
                if runs:
                    record = struct.pack("<4I", key, 10, name, len(runs)) + data[pos+16:start] + runs
            else:
                # The RTG renderer samples a quarter-resolution backdrop.
                w, h = struct.unpack_from("<II", data, start)
                rgba = memoryview(data)[start+8:end].cast("I")
                small = b"".join(rgba[y*w:(y+1)*w:4].tobytes() for y in range(0,h,4))
                record = struct.pack("<6I",key,2,0,len(small)+8,w//4,h//4) + small
                keep.add(key)
        if kind in (1, 5, 7):
            keep.add(key)
            if kind == 7:
                # The UI only reads label text. Both hosts use system fonts.
                record = record[:16+name] + bytes(4) + record[20+name:]
        # Amiga backdrops are drawn directly, without full-size sprite rectangles.
        sprites = SPRITES if desktop else SPRITES[8:]
        if kind == 3 and key - 3*65536 in sprites:
            keep.update((key, struct.unpack_from("<I", data, start)[0]))
        records[key] = record
        pos = end
    if pos != len(data):
        raise ValueError("Trailing LFA1 bytes")
    if any(3*65536+i not in keep for i in (SPRITES if desktop else SPRITES[8:])):
        raise ValueError("Missing game sprite")
    output.mkdir(parents=True, exist_ok=True)
    with (output / "leuchtfehde.lfa").open("wb") as f:
        f.write(struct.pack("<4sI", magic, len(keep)))
        for key in sorted(keep):
            f.write(records[key])
        print(len(keep), "records,", f.tell(), "bytes")
    if desktop:
        for clip in CLIPS:
            shutil.copyfile(SOURCE / (clip+".wav"), output / (clip+".wav"))


if __name__ == "__main__":
    pack(Path(sys.argv[1]))
