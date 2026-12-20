# miniFRANK — target `MN`

Generated from [`boards/mn.yaml`](../../boards/mn.yaml) by `tools/gen_boards.py`. Do not edit.

- **MCU:** RP2350A, role single
- **Covers:** miniFRANK
- **Flash:** 16M W25Q128JV
- **PSRAM:** 8M on CS GPIO8
- **Clocks:** CPU 504 MHz at 1.65 V, PSRAM ≤ 133 MHz, flash ≤ 66 MHz
- **Console:** USB CDC by default; UART0 TX GPIO0 / RX GPIO1
- **HDMI:** HSTX on GPIO12-19 (clock pair GPIO12)
- **PIO:** video → PIO1, i2s → PIO2, ps2 → PIO0, sd → PIO1, nespad → PIO2; PIO0 base 0, PIO1 base 0, PIO2 base 0

| GPIO | Function |
|---:|---|
| 0 | console.uart / ps2 |
| 1 | console.uart / ps2 |
| 2 | ps2 |
| 3 | ps2 |
| 4 | sd |
| 5 | sd |
| 6 | sd |
| 7 | sd |
| 8 | psram |
| 9 | audio.i2s |
| 10 | audio.i2s |
| 11 | audio.i2s |
| 12 | video.hdmi / video.vga |
| 13 | video.hdmi / video.vga |
| 14 | video.hdmi / video.vga |
| 15 | video.hdmi / video.vga |
| 16 | video.hdmi / video.vga |
| 17 | video.hdmi / video.vga |
| 18 | video.hdmi / video.vga |
| 19 | video.hdmi / video.vga |
| 20 | nespad / gpio.esp_tx |
| 21 | nespad / gpio.esp_rx |
| 22 | tape_in |
| 25 | led |
| 26 | nespad |
| 27 | nespad |
| 28 | i2c |
| 29 | i2c |

Shared (a build uses one of each group): console.uart vs ps2.mouse; video.hdmi vs video.vga; nespad vs gpio.esp_tx vs gpio.esp_rx

Sources: frank-test core/board_table.c FRANK_BOARD_MINIFRANK (netlist), boards/fleet/mini.yaml
