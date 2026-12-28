"""Refresh the private Windows distribution from the configured MinGW build."""
import os
from runtime_assets import CLIPS, pack
from pathlib import Path
import re
import shutil
import subprocess
from tempfile import TemporaryDirectory
from zipfile import ZipFile, ZIP_DEFLATED


ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build"
BIN = BUILD / "work" / "Windows"
TARGET = BUILD / "dist" / "Windows"
NAME = "Leuchtfehde-win64"


def binaries():
    objdump = Path(shutil.which("objdump") or "").resolve(strict=True)
    system = Path(os.environ["SystemRoot"]) / "System32"
    pending = [BIN / "Leuchtfehde.exe"]
    seen = set()
    while pending:
        path = pending.pop()
        if path in seen:
            continue
        seen.add(path)
        yield path
        info = subprocess.check_output([objdump, "-p", path], env=dict(os.environ, LC_ALL="C"))
        for raw in re.findall(rb"DLL Name:\s*(\S+)", info):
            name = raw.decode("ascii")
            if Path(name).name != name:
                raise ValueError(name)
            if name.lower().startswith("api-ms-win-"):
                continue
            dll = (BIN if name.lower() == "sdl3.dll" else objdump.parent) / name
            if dll.is_file():
                pending.append(dll)
            elif not (system / name).is_file():
                raise FileNotFoundError(name)


def main():
    subprocess.run(["cmake", "--build", BIN, "--target", "Leuchtfehde"], check=True)
    files = {path.name: path for path in binaries()}
    pack(BIN / "runtime-assets")
    for name in ["leuchtfehde.lfa", *(clip+".wav" for clip in CLIPS)]:
        path = BIN / "runtime-assets" / name
        files["assets/" + path.name] = path
    TARGET.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=BUILD / "work") as tmp:
        stage = Path(tmp) / NAME
        stage.mkdir()
        package_windows(stage, files)
        previous = BUILD / "work" / "previous-Windows"
        if TARGET.exists():
            TARGET.rename(previous)
            try:
                stage.rename(TARGET)
            except OSError:
                previous.rename(TARGET)
                raise
            shutil.rmtree(previous)
        else:
            stage.rename(TARGET)
    print(TARGET)


def package_windows(stage, files):
    archive = stage / (NAME + ".zip")
    with ZipFile(archive, "x", ZIP_DEFLATED) as out:
        for name, path in sorted(files.items()):
            out.write(path, NAME + "/" + name)
            print(name)
    with ZipFile(archive) as package:
        package.extractall(stage.parent)
    for name, path in files.items():
        if (stage / name).read_bytes() != path.read_bytes():
            raise ValueError(name)
    # Keep player data out of the distributable archive.
    (stage / "local").mkdir()
    for name in ("profile.lfp", "language.txt", "sound.txt", "random.bin"):
        path = TARGET / "local" / name
        if path.is_file():
            shutil.copy2(path, stage / "local" / name)


if __name__ == "__main__":
    main()
