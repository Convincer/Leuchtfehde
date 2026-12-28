# Building Leuchtfehde

Run these commands from the repository root with CMake 3.20 or newer,
a C17 compiler, SDL3 (shared, 3.2 or newer) and FreeType installed.
Use a fresh build directory after moving the CMake project to `src`.

```sh
cmake -S src -B build/desktop -DLF_BUILD_SDL3=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build/desktop
ctest --test-dir build/desktop --output-on-failure
```

For core tests without SDL3 or FreeType, omit `-DLF_BUILD_SDL3=ON` and
use a separate directory such as `build/core`.

Game console diagnostics are enabled only with `-DCMAKE_BUILD_TYPE=Debug`.
Windows Debug builds open a console; other configurations use the GUI subsystem.
For multi-configuration generators, select `--config Debug` or `--config Release`
when building (and `-C Debug` or `-C Release` when running CTest).

## GitHub Actions

Push to `main` or run **Build Leuchtfehde** manually. The checkout must
include the game data in `assets/`. Extract the downloaded artifact and
the archive inside it. The workflow also cross-compiles AmigaOS 3 and 4,
tests the Amiga renderer and profile persistence, and checks both ZIPs.
Windows includes the required DLLs. On Linux,
install FreeType and DejaVu Sans Bold. On macOS, install the Homebrew
dependencies with `brew install sdl3 freetype`. On both Unix platforms,
change into the extracted Leuchtfehde directory and run `./Leuchtfehde`.

The cleanup workflow must be on the default branch. It keeps the complete
set from the highest successful run number across branches until GitHub's
artifact retention period expires. After a failure, rerun **all jobs**
because cleanup removes partial uploads.

## Workbench RTG builds

Run the following PowerShell commands in the repository root with Docker Desktop
in Linux container mode. Each target builds the executable and the complete ZIP.

```powershell
docker run --rm -v "${PWD}:/work" -w /work ghcr.io/convincer/amiga-compiler-classic:latest make -C src amigaos3
docker run --rm -v "${PWD}:/work" -w /work ghcr.io/convincer/amiga-compiler-os4:latest make -C src amigaos4
docker run --rm -v "${PWD}:/work" -w /work ghcr.io/convincer/amiga-compiler-classic:latest make -C src test-amiga
python tools/verify_amiga.py build/dist/AmigaOS3/Leuchtfehde-AmigaOS3.zip AmigaOS3
python tools/verify_amiga.py build/dist/AmigaOS4/Leuchtfehde-AmigaOS4.zip AmigaOS4
```

Extract the archive in `build/dist/AmigaOS3` or `build/dist/AmigaOS4` into
a writable drawer. Double-click Leuchtfehde. For a Shell launch set
`Stack 131072` first. The game uses a fixed-size portrait window on the
default public screen. Use a high-colour Workbench of at least 640 x 480.
OS3 targets 68020 or newer with cybergraphics.library V40 (CyberGraphX
or Picasso96 compatibility). OS4 uses graphics.library WritePixelArray.
Both targets display the desktop title artwork and a progress bar while reading
the game pack and preparing the profile and audio. The title is baked at
225 x 360 into `assets/title.rgb` during packaging, so it appears before the
main pack loads without expensive floating-point artwork generation on OS3.
Fast loads keep the title visible for at least 1.1 seconds. Close or Escape
cancels startup between loading stages.
The startup backdrop fills the same window as the game, preserving its aspect
ratio with centered cropping. The window is centered horizontally and vertically
below the Workbench screen bar, using its actual outer dimensions including borders.
Audio is optional and uses ahi.device V4, unit 0. Keep the assets drawer
beside the tool. Saves, sound and language choices go into local/.

AmigaOS 3 and 4 builds disable console diagnostics by default. Add `DEBUG=1`
to the `make` command to enable them and retain debug symbols. Launch these
debug builds from a Shell to read their diagnostics.

The Amiga renderer uses the desktop RGBA artwork for glowing orb rings,
bonus symbols, shield segments, rotated drops and HUD icons. Liquid fills have
an inexpensive animated meniscus; links show attack directions. Menus dim the
board instead of replacing it. Topaz 8 remains the system font and backgrounds
stay at 192 x 256. Full-screen particles and capture fireworks are omitted to
limit CPU load on classic RTG systems. Both Amiga targets share this renderer.
The desktop and Amiga builds share game rules, hit testing, menus and saves.
AHI plays 24 kHz mono samples. Music restarts after focus loss and applies
speed changes at the next loop. The host test covers data loading, software
rendering, menu input, profile replacement, corrupt-profile recovery and
preference I/O. Archive verification checks executable architecture, required
files and ZIP integrity. These checks cannot verify Intuition, RTG
drivers, Workbench startup, stack usage, AHI or actual device performance.

For target verification launch from the icon and from another Shell drawer,
drag to a linked orb, change focus during play, resume, toggle audio,
change language, finish a level, close and relaunch to check the save.

## Runtime data

Keep the full source pack in assets/. Run
`python tools/runtime_assets.py build/runtime/assets` for the desktop
runtime assets. Distribution scripts invoke this automatically. Large opaque
backgrounds use lossless runs. LFA1 record kind 10 contains little-endian
width and height followed by four-byte groups (repeat count 1..255, R, G, B).
Each decoded pixel has alpha 255. Legacy RGBA packs remain readable.
Amiga packages use the same selection code with smaller raw backdrops,
retain the orb and UI sprites and convert the supplied WAVs to big-endian AHI PCM.
