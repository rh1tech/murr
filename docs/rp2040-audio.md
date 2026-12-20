# RP2040 UAT: analog audio

This is a separate checkpoint after the platform, flash and video UAT.
It links `frank_audio` without video, SD or input. HDMI sound was tested with
`examples/video`; mixed video/audio and runtime output switching are later
integration tests. All tests use the board defaults (252 MHz, 1.30 V).

```powershell
python tools/build_rp2040_uat.py --audio --board m1p1
python tools/build_rp2040_uat.py --audio
```

The UAT script reuses matching Pico VS Code packages from
`~/.pico-sdk/picotool/<SDK version>/picotool` and
`~/.pico-sdk/tools/<SDK version>/pioasm`. It reads the version from the SDK
selected by `--cmake-arg=-DPICO_SDK_PATH=...`, an existing CMake cache or the
`PICO_SDK_PATH` environment variable. Explicit `picotool_DIR`, `pioasm_DIR`
and `PICOTOOL_FETCH_FROM_GIT_PATH` settings take precedence for their
respective variables. Without a preinstalled Picotool, the script shares
its source build under the UAT build directory, per SDK version.

| Board | PWM | I2S (DATA/BCLK/LRCK) |
|---|---|---|
| M1P1 | GP27 left, GP26 right | GP26/27/28 |
| M2P1 | GP11 left, GP10 right | GP9/10/11 |
| OPP1 | GP28 left, GP27 right | — |
| Z0P1 | GP11 left, GP10 right | GP10/11/12 |

UF2 suffixes: `-audio-pwm.uf2` and `-audio-i2s.uf2` (OPP1: `OPp1-audio-pwm.uf2` only).
Connect the matching audio hardware before booting; the I2S and PWM pins
are shared on M1P1, M2P1 and Z0P1. Z0P1 requires an external module or
appropriate PWM filter/amplifier; do not connect a speaker directly to GPIO.
The output is selected explicitly, without AUTO probing.

Z0P1 adopts the pico-bk ZERO wiring, including NES GP4..7, Wii I2C1
GP6/7, LED GP2, beeper GP3 and tape input GP17. UART1 GP4/5 and PIO USB
GP6/7 are alternatives to NES; Wii and PIO USB share GP6/7. No input,
beeper or tape drivers are exercised by this test.

The example plays a 440 Hz triangle wave. Use USB CDC commands:

- `~C stat~` twice, about ten seconds apart. The difference in frames taken
  divided by elapsed time should be approximately 44100/s when continuously
  fed. The counter counts ring reads, not an independent hardware clock.
- `~C channel left~`, `~C channel right~`, `~C channel both~`: verify routing.
  Left and right must play on their own channels, without mixing.
- `~C tone 1000~`, `~C tone 0~`, `~C tone 440~`: check pitch, silence and recovery.

Record boot log, output, both counter snapshots, channel routing, and audible
clicks, noise or interruptions. Unsupported or unconnected hardware is NOT
TESTED, not a failure of the driver.

Known deferred video work: M1P1 PAL/NTSC at 396 MHz has visible line stability
and saturation issues despite zero FIFO stalls. Composite optimization is
not part of this audio checkpoint. M2P1 composite and OPP1 VGA remain untested.
