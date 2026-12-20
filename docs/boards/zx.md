# FRANK ZX — target `ZX`

Generated from [`boards/zx.yaml`](../../boards/zx.yaml) by `tools/gen_boards.py`. Do not edit.

- **MCU:** RP2350B, role single
- **Covers:** FRANK ZX
- **Flash:** 16M W25Q128JVPIQ
- **PSRAM:** 8M on CS GPIO47
- **Clocks:** CPU 504 MHz at 1.65 V, PSRAM ≤ 133 MHz, flash ≤ 66 MHz
- **Console:** USB CDC by default; UART0 TX GPIO46 / RX GPIO45
- **HDMI:** HSTX on GPIO12-19 (clock pair GPIO12)
- **PIO:** sd → PIO0, video → PIO1, i2s → PIO1; PIO0 base 0, PIO1 base 0

| GPIO | Function |
|---:|---|
| 0 | sd / sd_spi_fallback |
| 1 | sd / sd_spi_fallback |
| 2 | i2c |
| 3 | i2c |
| 4 | sd / sd_spi_fallback |
| 5 | sd |
| 6 | sd |
| 7 | sd / sd_spi_fallback |
| 8 | audio.i2s |
| 9 | audio.i2s |
| 10 | audio.i2s |
| 11 | audio.i2s |
| 12 | video.hdmi |
| 13 | video.hdmi |
| 14 | video.hdmi |
| 15 | video.hdmi |
| 16 | video.hdmi |
| 17 | video.hdmi |
| 18 | video.hdmi |
| 19 | video.hdmi |
| 20 | gpio.kbd_col0 |
| 21 | gpio.kbd_col1 |
| 22 | gpio.kbd_col2 |
| 23 | gpio.kbd_col3 |
| 24 | gpio.kbd_col4 |
| 25 | gpio.kbd_col5 |
| 26 | gpio.kbd_col6 |
| 27 | gpio.kbd_col7 |
| 28 | gpio.kbd_col8 |
| 29 | gpio.kbd_col9 |
| 30 | gpio.kbd_row0 |
| 31 | gpio.kbd_row1 |
| 32 | gpio.kbd_row2 |
| 33 | gpio.kbd_row3 |
| 34 | led |
| 35 | led |
| 36 | gpio.esp_tx |
| 37 | gpio.esp_rx |
| 38 | gpio.esp_rst |
| 39 | gpio.esp_gpio0 |
| 44 | tape_in |
| 45 | console.uart |
| 46 | console.uart |
| 47 | psram |

Shared (a build uses one of each group): sd vs sd_spi_fallback

Sources: frank-test core/board_table.c FRANK_BOARD_ZX (netlist), boards/fleet/zx.yaml
