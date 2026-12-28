# Leuchtfehde

A strategy game about glowing orbs, connections and conquest.
The current version supports SDL3 on Windows, Linux and macOS, as well as
Workbench with RTG on AmigaOS 3 and 4.

- [Building and testing](docs/build.md)
- [Code guide](docs/code.md)
- [Graphics and audio](docs/leuchtfehde-assets.md)

Source code lives in `src/`, tests in `tests/`, and the game's own data in
`assets/`. `tools/leuchtfehde.py` generates graphics, levels and short sound
effects. It preserves the instrumental track in `assets/pulse.wav`.

Project identifiers use `Lf`, `LF_` and `lf_`. The data archive uses the
`LFA1` signature and `.lfa` extension. Save files use `LFP1` and `.lfp`.
