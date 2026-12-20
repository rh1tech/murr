# RP2040 UAT: platform, Flash and video

Hardware validation checkpoint before porting audio, SD, input and the UF2
launcher. Start with the board defaults (252 MHz, 1.30 V, nominal 66 MHz flash
limit; actual SSI frequency 63 MHz), except for the RP2040 PAL/NTSC video
example, which defaults to 396 MHz at 1.30 V (SSI /6, 66 MHz). The script
builds but never flashes.

From the SDK root:

```powershell
python tools/build_rp2040_uat.py --board m2p1
# All boards, after the first board passes:
python tools/build_rp2040_uat.py
```

Use `--dry-run` to list the commands, and `--cmake-arg=-DPICO_SDK_PATH=...`
if the SDK is not already configured in the environment. Each variant has its
own build directory; UF2 files with unique names are copied to `uat-rp2040/`.

| Image suffix | m1p1 | m2p1 | opp1 | z0p1 |
|---|---|---|---|---|
| `hello` | yes | yes | yes | yes |
| `flash` | yes | yes | yes | yes |
| `video-hdmi` | yes | yes | yes | yes |
| `video-dvi` | yes | yes | yes | yes |
| `video-murm` | yes | yes | yes | yes |
| `video-vga` | yes | yes | yes | — |
| `video-ntsc` | yes | yes | — | — |
| `video-pal` | yes | yes | — | — |

## Test sequence

1. **hello:** boot from UF2, connect USB CDC. Capture startup log, run
   `~C help~` and `~C hello UAT~`. Check LED where present and that the
   console stays responsive. Record the reported sys/flash clock and voltage.
   Watchdog hang/recovery is a separate intentional test (`~C hang~`).
2. **flash:** run `~C flash-info~` twice; record JEDEC and writable range.
   **Only on a disposable flash image with nothing to preserve**, run
   `~C flash-test ERASE~`. It destroys the last writable 4 KiB sector; do
   not use it on a board with data or a launcher there. Expect `flash test PASS`,
   unchanged flash timing and core 1 running. This test does not run during
   normal boot and should not be performed while video is running.
3. **HDMI:** display colour bars, greyscale ramp, moving orange square; hear
   the triangle-wave tone. Test `~C tone 440~` and `~C tone 0~`. Run `~C stat~`
   and `~C video~` twice, about ten seconds apart. Expect ~60 frames/s,
   audio frames advancing at ~44100/s and no continuing FIFO stalls. A line
   is ~31.75 us. Record any audio clicks, wrong colours or lost sync.
4. **DVI and murm:** same picture, no HDMI tone. Repeat the two counter
   commands. Test both back-ends; they use different scan-out pipelines.
5. **VGA:** use the VGA connector and check colours, motion and sync; no
   HDMI tone. Compare `~C video~` counters over ten seconds. Do not use the
   VGA build on a PiZero without an analog ladder.
6. **Composite (M1P1 and M2P1):** use the composite output and select the matching
   TV standard. Test NTSC and PAL separately. Check picture, motion, colour,
   and sync, not HDMI audio. `~C stat~` counts fields (~60/s NTSC, ~50/s PAL).
   `~C video~` reports the same count plus FIFO stalls, maximum timer IRQ time
   and IRQ overruns (handler duration >= 33 us). Overruns do not directly count
   missing scan lines. Compare the counters before and after a ten-second run.
   Long IRQs, increasing stalls or visibly damaged lines are failures to
   investigate. The composite test clock can be overridden with
   `--cmake-arg=-DFRANK_TEST_COMPOSITE_CPU_MHZ=378`.

For each board/backend, record the exact UF2 name, boot log, the two counter
snapshots, monitor/TV and connection, PASS/FAIL, and any visible/audible issue.
Use the test clocks described above, no additional overclocking. Do not
interpret this example as a test of 640x480 source mode, PS/2, USB host, SD,
analog audio, runtime video switching or the launcher; those are separate tests.
