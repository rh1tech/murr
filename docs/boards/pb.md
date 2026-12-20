# FRANK PGA rev B (single PGA2350, M2 pinout) — target `PB`

Generated from [`boards/pb.yaml`](../../boards/pb.yaml) by `tools/gen_boards.py`. Do not edit.

- **MCU:** RP2350B, role single
- **Covers:** FRANK PGA rev 2.00
- **Flash:** 16M W25Q128JV
- **PSRAM:** 8M on CS GPIO47
- **Clocks:** CPU 504 MHz at 1.65 V, PSRAM ≤ 168 MHz (RXDELAY 6), flash ≤ 126 MHz (RXDELAY 5)
- **Console:** USB CDC by default; UART0 TX GPIO0 / RX GPIO1
- **HDMI:** HSTX on GPIO12-19 (clock pair GPIO12)
- **PIO:** video → PIO1, i2s → PIO2, ps2 → PIO0, sd → PIO1; PIO0 base 0, PIO1 base 0, PIO2 base 0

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
| 12 | video.hdmi / video.vga |
| 13 | video.hdmi / video.vga |
| 14 | video.hdmi / video.vga |
| 15 | video.hdmi / video.vga |
| 16 | video.hdmi / video.vga |
| 17 | video.hdmi / video.vga |
| 18 | video.hdmi / video.vga |
| 19 | video.hdmi / video.vga |
| 22 | tape_in |
| 23 | gpio.esp_gpio2 |
| 24 | gpio.esp_gpio0 |
| 25 | led |
| 28 | i2c |
| 29 | i2c |
| 30 | video.cvbs |
| 36 | gpio.esp_rst |
| 38 | gpio.esp_tx |
| 39 | gpio.esp_rx |
| 40 | gpio.sdio_clk |
| 41 | gpio.sdio_cmd |
| 42 | gpio.rs232_cts |
| 43 | gpio.sdio_dat0 |
| 44 | gpio.sdio_dat1 |
| 45 | gpio.sdio_dat2 |
| 46 | gpio.sdio_dat3 |
| 47 | psram |

Shared (a build uses one of each group): console.uart vs ps2.mouse; video.hdmi vs video.vga

Sources: murmulator hardware/frank_pga docs/2/00/schematics.pdf (rev 2.00); frank-test core/board_table.c FRANK_BOARD_FRANK_PGA_B (measured on the bench)
