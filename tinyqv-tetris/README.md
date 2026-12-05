# Stack Shift on TinyQV

![AI Assisted](https://www.aihonestybadge.com/badges/ai-assisted-small.svg)

Stack Shift is a Tetris style game for the Wafer Space run 1 TinyQV. Fit the pieces together on a 12-column, 18-row board. Full rows clear, raising the score and lowering the stack. The pieces fall faster every eight cleared rows. The game ends when a new piece cannot enter the board.

Use a TinyVGA Pmod and a Gamepad Pmod. Either controller port works. Sound effects and short tunes play through the board's dedicated audio output.

| Button | Action |
| --- | --- |
| Start | Begin, pause or resume, or restart after game over |
| Left / Right | Move sideways. Hold to repeat. |
| Down | Soft drop |
| Up | Hard drop and lock |
| A / B | Rotate clockwise / counterclockwise. A also starts or restarts. |

The small marks below a piece show where a hard drop will land. Keep an eye on the next-piece preview when you plan a placement.

## Build and run

Use the TinyQV GNU toolchain and the `ws01` branch of the TinyQV SDK. The Makefile defaults to `/opt/tinyQV` for the toolchain and `~/riscv/tinyQV-sdk` for the SDK. Build the SDK first if its libraries and `start.o` are missing.

```sh
(cd ~/riscv/tinyQV-sdk && make)
make -C tinyqv-tetris
```

You can override `RISCV_TOOLCHAIN` and `TINYQV_SDK` on the make command line. Program the resulting `tinyqv-tetris.bin` at flash offset `0x0` using your WS01 board's flashing setup, then reset the board. A [prebuilt flash image](tinyqv-tetris.bin) is included.

The game polls the controller once per VGA frame, redraws changed tiles and HUD fields in the back buffer, and presents the new frame during vertical blank. It uses the SDK's VGA graphics, Gamepad Pmod and PiecewiseOrionSynth APIs. The game code is [Apache-2.0](../LICENSE).

## Credits

Written by Sol 6.2, tested on hardware by Mike.
