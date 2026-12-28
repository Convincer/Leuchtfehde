# Guide to the C code

Start with [game.h](../src/core/game.h). `LfGame` holds the state of a match.
`LfBoard` describes the orbs and their connections. Each orb has a
`LfStation` at the same index, containing its target, shields and scheduled
action times. When loading a board, [board.c](../src/core/board.c) maps IDs
from the data pack to these indices.

## From mouse input to conquest

1. [app.c](../src/core/app.c) reads events through `LfPlatform` and tracks
   active play time in nanoseconds. The platform supplies the clock and
   translates native events into `LfEvent` values.
2. [input.c](../src/platform/input.c) checks UI controls first. It passes
   drags on the board to [drag.c](../src/core/drag.c) in board coordinates.
   Releasing a drag creates one command per connection. Clicking an owned
   orb clears its target.
3. [game.c](../src/core/game.c) validates commands and records accepted
   input in `LfTape`. Replay uses the same validation. Each tick lasts
   10 ms. Game speed scales simulation time in microseconds.
4. On each active tick, [ai.c](../src/core/ai.c) plans targets first.
   [combat.c](../src/core/combat.c) then updates stations, moves units and
   resolves hits and captures. [effects.c](../src/audio/effects.c) receives
   the results through the `lf_impact` callback.
5. [board_screen.c](../src/platform/board_screen.c) calculates the camera,
   visible fill levels and control positions. [menu.c](../src/ui/menu.c)
   supplies the same rectangles for rendering and hit testing.

## Where to make changes

| Task | Starting point |
| --- | --- |
| Understand level selection, retries and unlocks | [progress.c](../src/core/progress.c) |
| Inspect generated levels from level 51 onward | [generate.c](../src/core/generate.c) |
| Inspect the save format | [save.c](../src/content/save.c) encodes the bytes. [profile.c](../src/platform/profile.c) reads and writes files. |
| Inspect rendering | [view.c](../src/graphics/view.c) projects coordinates. [artwork.c](../src/platform/sdl3/artwork.c) and [render.c](../src/platform/amiga/render.c) draw them. |
| Build and test | [Build instructions](build.md) and [tests](../tests/) |

Reproducible matches depend on command order, neighbour lists and random
sequences. The level generator and AI use [the same calculation](../src/core/random.h)
with separate state. Consuming one additional random number can change all
subsequent results.

## Game speed

Speed is stored in quarter units: `4` means 1x, and the default `6` means
1.5x. Each active 10 ms tick advances the simulation clock by
`2500 * speed` microseconds. AI planning uses this clock, while flight
movement scales its distance per tick directly with speed.

Station production, launches and shield regeneration also divide their
intervals by `speed / 4` in [combat.c](../src/core/combat.c). Combined with
the faster clock, this makes their frequency approximately proportional
to the square of the speed multiplier. Each station checks its deadlines
once per tick and performs at most one action of each type, so tick
rounding and missed intervals limit the actual rate. Changing speed
leaves existing deadlines in place; newly scheduled intervals use the
new speed.
