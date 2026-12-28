# Leuchtfehde game data

The desktop version loads only the archive and six WAV files in `assets/`.
On Windows, it loads Segoe UI Bold from the Windows fonts directory.
The font is not bundled. Menu text lives in `src/ui/menu.c`.

`python tools/leuchtfehde.py` uses NumPy and Pillow to create eight nebula
backgrounds, masks and icons, and five synthesized sound effects. The 50
fixed maps are read from `assets/levels.json`, preserving positions, links,
starting units, ownership and AI difficulty. From level 51 onward, the game
uses its runtime level generator. To update only the maps in an existing
archive, run `python tools/levels.py assets/leuchtfehde.lfa`. Numeric sprite keys identify resources in the renderer.
Graphics are created with formulas and drawing operations without image
references.

`assets/pulse.wav` is an original instrumental track generated with Sound.
The loop uses a 250 ms crossfade and an amplitude scaled to 49%.
Running the generator preserves the finished file.

To package the Windows version with a configured MinGW build, run
`python tools/package_windows.py`. The ZIP contains the executable,
libraries and seven game data files. When updating the extracted version,
the profile, language choice and sound preference are preserved locally.
