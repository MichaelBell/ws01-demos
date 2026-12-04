# Breakout for TinyQV

![AI Assisted](https://www.aihonestybadge.com/badges/ai-assisted-small.svg)

The classic brick-breaking game, running on TQVA or TQVC chip. It shows a 256x120 picture on a VGA monitor, reads an
SNES-style controller through the Gamepad Pmod and plays chiptune sound effects.

![Breakout on TinyQV](screenshot.png)

## What it is

- Six rows of bricks, three lives, and a ball that speeds up as you go. Where the ball hits the paddle sets
  its angle.
- Without a controller it plays itself, so it also works as a demo.
- Sound effects for the paddle, walls, bricks (higher rows play higher notes) and a lost ball, and short tunes
  for a new game, a cleared level and game over.
- About 600 lines of C (the game in `breakout.c`, sound in `sound.c`), built with the
  [tinyQV-sdk](https://github.com/MichaelBell/tinyQV-sdk); the image is about 7 KB.

The CPU executes one instruction every 8 clock cycles, reading its code from QSPI flash, so the game never
redraws the screen: in each vertical blank it draws only what changed, then runs the game logic for the next
frame. The VGA, gamepad and sound peripherals do the rest in hardware.

To flash it, play it or build it yourself, see the guide: [Breakout on TinyQV](../../guides/tinyqv-breakout.md).
Tested on TQVA silicon in the [Alpha motherboard](codeberg.org/rebelmike/ws01-tinyQV-mobo-alpha/), with TinyVGA and Gamepad Pmods.

## Credits

| Part                                                                                                                       | Author                                                                      |
| -------------------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------- |
| [TinyQV](https://github.com/MichaelBell/tinyQV), its SDK and toolchain                                                     | Mike Bell ([MichaelBell](https://github.com/MichaelBell))                   |
| [VGA Graphics](https://github.com/TinyTapeout/ttsky25a-tinyQV/blob/main/docs/user_peripherals/09_vga_gfx.md) (8)           | Mike Bell                                                                   |
| [Gamepad Pmod](https://github.com/TinyTapeout/ttsky25a-tinyQV/blob/main/docs/user_peripherals/03_game_pmod.md) (3)         | Mike Bell                                                                   |
| [PiecewiseOrionSynth](https://github.com/TinyTapeout/ttsky25a-tinyQV/blob/main/docs/user_peripherals/33_pwl_synth.md) (5)  | Toivo Henningsson ([toivoh](https://github.com/toivoh))                     |
| [The game](https://github.com/TinyTapeout/tt-riscv/tree/main/examples/tinyqv-breakout)                                     | Written by Claude Opus 5.5 (AI), tested on the [ttsky25a](https://github.com/TinyTapeout/ttsky25a-tinyQV) version of TinyQV by the Tiny Tapeout team, adapted to Wafer Space TQV by Mike Bell |

The peripherals come from the TinyQV peripheral challenge.

## License

[Apache-2.0](../../LICENSE), like the rest of this repository.
