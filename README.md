# Tetris for the Agon Light

A Tetris in C built with the **AgonDev** toolchain (LLVM + GNU as, eZ80 ADL).
Graphics through the VDP in double-buffered mode 136 (320x240, 64 colours).

## Build

```sh
export PATH=~/agondev/bin:$PATH
make
```

Output: `bin/tetris.bin`.

On the Agon:

```
*cd /bin
*load tetris.bin
*run
```

Or straight from a MOS 3.0 prompt: `*RunBin /bin/tetris.bin`.

The Fab Agon Emulator can run the same binary:

```sh
cp bin/tetris.bin <emulator>/sdcard/bin/
# with <emulator>/sdcard/autoexec.txt containing: RunBin /bin/tetris.bin
```

## Controls

| Key | Action |
| --- | --- |
| Left / Right | move the piece |
| Down | soft drop (+1 point per row) |
| Up or X | rotate clockwise |
| Z | rotate counter-clockwise |
| Space | hard drop |
| P | pause / resume |
| Esc or Q | quit |

Held keys auto-repeat, and rotation uses wall kicks so pieces turn next to a
wall or a stack.

## Screen layout

The playfield sits in the middle and the panel on the right is exactly the same
size (100x200 pixels). On the left is a bitmap of Saint Basil's Cathedral — the
building from the cover of the first commercial Tetris. The playfield shows the
original's faint vertical column lines.

The title screen follows the original Mirrorsoft artwork: a black sky with
fireworks, Saint Basil's drawn in saturated red/blue/gold, and a big red TETRIS
wordmark with the mirrored R. It is drawn procedurally in `src/title.c` and
built off-screen, so the scene never visibly builds up. The same drawing routine
produces the cathedral on the play screen, so both screens match.

## Score

| Rows at once | Points |
| --- | --- |
| 1 | 100 x level |
| 2 | 300 x level |
| 3 | 500 x level |
| 4 | 800 x level |

Level = 1 + (rows cleared / 10). Gravity starts at 52 centiseconds per row and
drops 4 cs per level, giving roughly: level 1 = 0.52 s, level 5 = 0.36 s,
level 10 = 0.16 s, level 12 and up = 0.08 s (the floor). A level-up has its own
sound cue.

## Sound

There is no background music. Sound only marks the two events that matter: a
soft low thud when a piece lands, and a rising triangle chime when rows clear —
one step higher per extra row, so a four-row clear sounds like a bigger event.

## Layout of the code

- `src/game.c` — game rules, no VDP calls: 4x4 bitmask per tetromino, rotation,
  wall kicks, ghost position, line detection and collapse, 7-bag randomiser.
  The board stores piece type + 1 per cell, so colours live in one place.
- `src/render.c` — all VDP drawing plus a frame-diff cache: only changed cells
  are sent. Over the UART to the VDP that is the difference between playable
  and not. Also owns the title screen and the presentation swap.
- `src/input.c` — key input from the MOS keyboard event buffer, edge-triggered
  presses plus auto-repeat. The `vkeycode`/`vkeydown` sysvars are not used
  because `vkeydown` is not reliable on every VDP.
- `src/audio.c` — the two sound effects (piece landing, row clearing).
- `src/main.c` — game loop, timing via the MOS time sysvar, score and levels.
- `include/` — headers, including the two pre-rendered cathedral bitmaps.

## Tests

The game rules are plain C and run on the host:

```sh
cc -std=c99 -Wall -Wextra -Iinclude test/game_test.c src/game.c -o game_test
./game_test
```

That covers the shape masks, rotation periodicity, walls, the floor, locking, a
full line clear with collapse, the ghost position, and game over when the spawn
area is blocked.

`test/snapshot.c` is a screenshot helper: the same game, but with a pre-filled
board so a single frame shows every visual element.

## Graphics notes

The art is drawn with rectangles rather than loaded as bitmaps, which keeps the
binary at 22 KB and the edges crisp. Earlier photo-based bitmaps are kept in
`art/` for reference; they are not compiled in. `art/startscherm.jpg` is the
original title screen this layout follows.

Palette indices were measured from the hardware rather than assumed: custom
colours set with `COLOUR l,r,g,b` are snapped by the VDP to the nearest hardware
colour, so the game uses the mode 8 palette entries directly.
