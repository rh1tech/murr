# Olimex PICO-OP (Pico) — target `OPP1`

Generated from [`boards/opp1.yaml`](../../boards/opp1.yaml) by `tools/gen_boards.py`. Do not edit.

- **MCU:** RP2040, role single
- **Covers:** Olimex RP2040-PICO-OP, OPp1
- **Flash:** 2M
- **PSRAM:** none
- **Clocks:** CPU 252 MHz at 1.3 V, flash ≤ 66 MHz
- **Console:** USB CDC by default; UART0 TX GPIO0 / RX GPIO1
- **HDMI:** PIO on GPIO12-19 (clock pair GPIO12)
- **PIO:** video → PIO1, ps2 → PIO0, nespad → PIO0; PIO0 base 0, PIO1 base 0

| GPIO | Function |
|---:|---|
| 0 | console.uart / ps2 |
| 1 | console.uart / ps2 |
| 2 | ps2 |
| 3 | ps2 |
| 4 | sd |
| 6 | sd |
| 7 | sd |
| 8 | nespad |
| 9 | nespad |
| 12 | video.hdmi / video.vga |
| 13 | video.hdmi / video.vga |
| 14 | video.hdmi / video.vga |
| 15 | video.hdmi / video.vga |
| 16 | video.hdmi / video.vga |
| 17 | video.hdmi / video.vga |
| 18 | video.hdmi / video.vga |
| 19 | video.hdmi / video.vga |
| 20 | nespad |
| 21 | nespad |
| 22 | sd |
| 25 | led |
| 27 | audio.pwm |
| 28 | audio.pwm |

Shared (a build uses one of each group): console.uart vs ps2.kbd; video.hdmi vs video.vga

Sources: pico-nes boards/olimex-pico-pc.h (historical NES clock on GPIO8); pico-gameboy boards/olimex-pico-pc.h (PWM jack GPIO27/28); boards/op.yaml (shared carrier pinout and HDMI lane order)
