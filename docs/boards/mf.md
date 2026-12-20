# MegaFRANK — target `MF`

Generated from [`boards/mf.yaml`](../../boards/mf.yaml) by `tools/gen_boards.py`. Do not edit.

- **MCU:** RP2350B, role single
- **Covers:** MegaFRANK
- **Flash:** 16M W25Q128JV
- **PSRAM:** 8M on CS GPIO47
- **Clocks:** CPU 504 MHz at 1.65 V, PSRAM ≤ 168 MHz (RXDELAY 6), flash ≤ 126 MHz (RXDELAY 5)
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
| 9 | audio.i2s |
| 10 | audio.i2s |
| 11 | audio.i2s |
| 12 | video.hdmi / video.vga / video.composite |
| 13 | video.hdmi / video.vga / video.composite |
| 14 | video.hdmi / video.vga / video.composite |
| 15 | video.hdmi / video.vga / video.composite |
| 16 | video.hdmi / video.vga / video.composite |
| 17 | video.hdmi / video.vga / video.composite |
| 18 | video.hdmi / video.vga / video.composite |
| 19 | video.hdmi / video.vga / video.composite |
| 20 | nespad |
| 21 | nespad |
| 22 | tape_in |
| 25 | led |
| 26 | nespad |
| 27 | nespad |
| 28 | i2c |
| 29 | i2c |
| 30 | gpio.onewire |
| 31 | gpio.psram2_cs |
| 32 | gpio.psram2_sclk |
| 33 | gpio.psram2_mosi |
| 34 | gpio.psram2_miso |
| 38 | gpio.esp_tx |
| 39 | gpio.esp_rx |
| 47 | psram |

Shared (a build uses one of each group): console.uart vs ps2.mouse; video.hdmi vs video.vga vs video.composite

Sources: frank-test core/board_table.c FRANK_BOARD_MEGAFRANK (netlist), boards/fleet/mega.yaml
