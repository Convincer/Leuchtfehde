"""Check a distribution archive without needing an Amiga emulator."""
import argparse
import struct
from zipfile import ZipFile

from runtime_assets import CLIPS


def verify(path, platform):
    with ZipFile(path) as archive:
        bad = archive.testzip()
        if bad:
            raise ValueError(f"ZIP CRC failed: {bad}")
        prefix = "Leuchtfehde/"
        required = {"Leuchtfehde", "Leuchtfehde.info", "ReadMe",
                    "assets/leuchtfehde.lfa", "assets/title.rgb"}
        required.update(f"assets/{clip}.pcm" for clip in CLIPS)
        files = {item.filename for item in archive.infolist() if not item.is_dir()}
        if files != {prefix + name for name in required}:
            raise ValueError("Package has missing or unexpected files")
        for name in required:
            if not archive.getinfo(prefix + name).file_size:
                raise ValueError(f"Empty file: {name}")
        executable = archive.read(prefix + "Leuchtfehde")
        if platform == "AmigaOS3":
            if executable[:4] != bytes.fromhex("000003f3"):
                raise ValueError("OS3 executable must be an Amiga HUNK file")
        else:
            if (executable[:7] != b"\x7fELF\x01\x02\x01" or
                    struct.unpack_from(">HH", executable, 16) != (2, 20)):
                raise ValueError("OS4 executable must be a big-endian ELF32 PowerPC executable")
        if archive.read(prefix + "Leuchtfehde.info")[:4] != bytes.fromhex("e3100001"):
            raise ValueError("Invalid Workbench icon")
        if archive.read(prefix + "assets/leuchtfehde.lfa")[:4] != b"LFA1":
            raise ValueError("Invalid game data")
        if archive.getinfo(prefix + "assets/title.rgb").file_size != 225 * 360 * 3:
            raise ValueError("Invalid startup artwork")
        for clip in CLIPS:
            if archive.getinfo(prefix + f"assets/{clip}.pcm").file_size % 2:
                raise ValueError(f"Truncated 16-bit PCM: {clip}")
    print(f"{platform}: executable format, icon, game data, PCM and ZIP integrity OK")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive")
    parser.add_argument("platform", choices=("AmigaOS3", "AmigaOS4"))
    args = parser.parse_args()
    verify(args.archive, args.platform)
