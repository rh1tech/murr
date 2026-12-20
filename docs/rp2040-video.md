# RP2040 PIO video (bring-up)

The four RP2040 boards use the existing PIO/DMA back-ends. There is no HSTX.
Hardware validation is pending; start at the board default 252 MHz / 1.30 V.

| Target | UF2 name | PIO HDMI | PIO DVI (murm) | PIO VGA | Composite |
|---|---|---|---|---|---|
| M1P1 | `m1p1_<name>.uf2` | yes | yes | yes | PAL / NTSC |
| M2P1 | `m2p1_<name>.uf2` | yes | yes | yes | PAL / NTSC |
| OPP1 | `opp1_<name>.uf2` | yes | yes | yes | no pinout |
| Z0P1 | `z0p1_<name>.uf2` | yes | yes | no analog VGA pinout | no pinout |

Use a separate build directory per board/back-end, for example:

```sh
cmake -S examples/video -B build-m1p1-hdmi -G Ninja -DFRANK_BOARD=M1P1
cmake --build build-m1p1-hdmi
cmake -S examples/video -B build-m1p1-dvi -G Ninja -DFRANK_BOARD=M1P1 -DFRANK_HDMI_BACKEND=murm
cmake --build build-m1p1-dvi
cmake -S examples/video -B build-m1p1-vga -G Ninja -DFRANK_BOARD=M1P1 -DFRANK_VIDEO_OUT=vga
cmake --build build-m1p1-vga
```

The `video` example shows 320x240 indexed colour doubled to 640x480@60,
colour bars, a grey ramp and a moving box. HDMI has a test tone. DVI and VGA
have no HDMI tone. `FRANK_HDMI_DVI=ON` also makes the regular PIO HDMI driver
send only DVI control symbols (including in its hi-res mode).

`~C stat~` prints the frame count and (HDMI only) consumed audio frames.
`~C video~` reports FIFO stalls and maximum line IRQ time for all three PIO
back-ends. The HDMI/DVI stall counters ignore startup until the first frame.
A line is approximately 31.75 us; a stall count above zero after startup or
an IRQ taking longer than a line merits investigation. These counters are
observations, not automatic resynchronisation or proof of signal integrity.

HDMI and murm claim four DMA channels, two SMs on video PIO and DMA_IRQ_0.
The HDMI palette and packet table occupy adjacent scratch banks, starting
at 0x20040000 and 0x20041000. VGA claims two DMA channels and one SM. The
RP2040 DMA channels serving video have high priority. Keep callbacks and rows
in SRAM and do not disable interrupts on the video core while scan-out runs.
For full HDMI and murm, clk_sys must be at least 252 MHz and a multiple of
126 MHz; only 252 MHz is the initial bring-up target. A 640x480 byte-per-pixel
framebuffer will not fit in RP2040 SRAM: use a row callback for hi-res mode.
The `murm` back-end remains 320x240 only. Composite on M1P1 and M2P1 uses one SM,
three DMA channels and a claimed hardware timer alarm. Its existing encoder
is unmodified; 252 MHz throughput still needs hardware validation. RP2350's
504 MHz restriction is retained. See [the UAT matrix](rp2040-uat.md).
Sound on analog pins, input, and the launcher are separate porting steps.
