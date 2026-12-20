# Integration UAT: diag (RP2040 / RP2350)

Use the same diag implementation and console commands on both MCUs at board
defaults. Start on M2P1 and M2; other boards can be tested later. The standard
integration build keeps the native USB CDC console, PS/2 and NES. PIO-USB is
not enabled for these two targets.

```powershell
python tools/build_rp2040_uat.py --diag --board m2p1
# Optional native USB HID variant: console on the board's UART, wired inputs off
python tools/build_rp2040_uat.py --diag-usb --board m2p1
```

For RP2350 M2, use the same commands after building:

```powershell
cmake -S examples/diag -B build-m2-diag -G Ninja -DFRANK_BOARD=M2 -DFRANK_CONSOLE=usb -DFRANK_USB_HOST=none
cmake --build build-m2-diag
```

Output `build-m2-diag/m2_diag.uf2` (HSTX by default).

For RP2040, output `m2p1-diag.uf2` (or `m2p1-diag-usb.uf2`); the script also accepts the
other three boards, with the usual prefixes. HDMI/PIO starts at 320x240
indexed source, 640x480 output. A moving bar and 440 Hz HDMI tone are expected
unless a previous `audio` command saved another output or DVI is forced.

1. With a backed-up SD card inserted before boot, record `~C diagstat~`,
   `~C video~`, `~C astat~`. Test PS/2 and NES (`~C keys~`, `~C diagstat~`).
2. `~C sdtest WRITE~` creates `0:/frank_diag.bin` (1 MiB), closes, reads,
   compares every word and removes the new file. It never overwrites an
   existing file and preserves a failed file. Keep watching/listening and
   operating input during the test. Record the result and counters.
3. `~C aswitch pwm~`, `~C aswitch i2s~` (not OPP1), `~C aswitch hdmi~`
   exercise live switching without reboot. An unavailable output is rejected
   before stopping the current output. Repeat `diagstat`, `video` and `astat`
   (twice for rate) and repeat `sdtest WRITE` with the attached DAC/PWM.
   Brief transitions during switching are expected; persistent glitches are not.
4. The optional `--diag-usb` variant uses the native USB host and 115200 8N1
   UART console. Test HID with video, SD and audio running. PS/2/NES are off to
   avoid UART pin conflicts. See the standalone input UAT for wiring.

`diagstat` prints bit masks of SDK-claimed DMA channels and PIO state machines,
not the count of active transfers or used PIO instruction words. RP2350 reports
all three PIOs and 16 DMA channels; RP2040 reports two PIOs and 12 DMA channels.
SPI error counters are reported in SPI builds, not SDIO builds.
On the wired RP2040 HDMI build, video claims DMA0..3 and two SM on PIO1; I2S claims DMA10/11 and one
SM on PIO0. PS/2 + NES occupy two SM on M1P1/Z0P1, three on M2P1/OPP1.
PWM claims two DMA channels, or four for OPP1's two slices. Check release and
reclaim after switching. Audio consumed counts frames taken from the ring,
not necessarily all samples clocked out. The SD test services audio, input and
animation between FatFs operations and reports the longest service interval;
a slow individual SD operation can still exhaust the audio buffer. The interval
is not an underrun counter. Note audible clicks or missing input events.

Pass: video continues without sync loss or increasing FIFO stalls, tone is
stable during SD, SD data compares with no errors, inputs respond, and resource
masks/free SRAM stabilize after repeated audio switching. The first PWM switch
can allocate its retained buffer. A failed write/read/close/cleanup is FAIL.
On Z0P1 RTC is blocked while its I2C pins belong to NES or PIO-USB.

No flash/launcher writes, no composite optimization, no PIO-USB testing in
this checkpoint. The legacy `audio` command still reboots into its selected
output on either MCU; `aswitch` tests live switching.
