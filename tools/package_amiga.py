"""Prepare Workbench tool icon, game data and AHI signed mono PCM."""
from array import array
from pathlib import Path
import struct
import sys
import wave
from runtime_assets import SOURCE, CLIPS, pack
from title_image import title_rgb


def icon():
    # DiskObject V1, WBTOOL, one two-plane Image with complement highlight.
    header = bytearray(78)
    struct.pack_into(">HH", header, 0, 0xe310, 1)
    struct.pack_into(">HHHHHI", header, 12, 48, 36, 4, 3, 1, 1)
    header[48] = 3
    struct.pack_into(">III", header, 58, 0x80000000, 0x80000000, 0)
    struct.pack_into(">I", header, 74, 131072)
    header.extend(struct.pack(">5HIBBI", 0, 0, 48, 36, 2, 1, 3, 0, 0))

    def pen(x, y):
        for cx, cy, r, color in [(13, 23, 12, 3), (36, 11, 10, 2)]:
            d = (x-cx)**2 + (y-cy)**2
            if d <= r*r:
                if d > (r-2)**2:
                    return 1
                return 2 if (x-cx+3)**2 + (y-cy+4)**2 < 7 else color
        return 1 if 12 < x < 36 and abs(x+2*y-59) < 5 else 0

    for plane in range(2):
        for y in range(36):
            bits = sum(((pen(x, y) >> plane) & 1) << (47-x) for x in range(48))
            header.extend(bits.to_bytes(6, "big"))
    return header


def convert(name, output):
    with wave.open(str(SOURCE / (name+".wav")), "rb") as f:
        channels = f.getnchannels()
        if f.getframerate() != 48000 or f.getsampwidth() != 2 or channels not in (1, 2):
            raise ValueError(name)
        samples = array("h", f.readframes(f.getnframes()))
    if sys.byteorder != "little":
        samples.byteswap()
    step = channels*2
    mono = array("h", (sum(samples[i:i+step])//step for i in range(0,len(samples)-step+1,step)))
    if sys.byteorder == "little":
        mono.byteswap()
    (output / (name+".pcm")).write_bytes(mono.tobytes())


target = Path(sys.argv[1])
pack(target / "assets", desktop=False)
(target / "assets/title.rgb").write_bytes(title_rgb())
for clip in CLIPS:
    convert(clip, target / "assets")
(target / "Leuchtfehde.info").write_bytes(icon())
(target / "ReadMe").write_text("""Leuchtfehde - Workbench RTG
Keep the assets drawer next to Leuchtfehde. Double-click the tool icon.
Use a writable drawer for local saves. Shell users: Stack 131072
OS3: 68020+, CyberGraphX API V40. OS4: graphics.library V54.
Use a 16/24/32 bit Workbench, 640x480 or larger. AHI unit 0 optional.
Drag from your yellow orb to a neighbour. Click the source to stop.
Space: start/pause. R: restart. B: bonuses. M: mode. Esc: quit.
To quit, choose Leuchtfehde > Beenden or press Right Amiga + Q.
Click the dots or level number for settings and help.
""", encoding="ascii")
