# HDMI by PIO (M1, Waveshare PiZero): the `pio` back-end, not `lut`

**Symptom.** No signal, or one that comes and goes, on a board whose HDMI pins HSTX does not reach (Z0: GPIO32-39; M1), although the stream looks valid.

**Cause.** `lut` builds every line on the CPU, a few ahead of the beam: a late line is a lost signal, and an emulator or its sound on the same core makes lines late. frank-spectrum, frank-emu80 and frank-video got no steady signal from it on Z0 (frank-video none at all, though its counters showed no late line) and moved to `pio`. frank-amiga, whose driver it is, does run on it. pico-speccy's PIO back-end never locks a sink on Z0 (cause not found).

**Fix.** `FRANK_HDMI_BACKEND=pio` (`drivers/video/pio/hdmi_pio.c`, frank-quake2's; the default for Z0 and M1), for anything new: the other FRANK firmware on Z0 uses it. Its rules:

- **Rows, not lines.** `frank_video_set_row_callback()` gives a row of 320 or 640 palette indices. `frank_video_set_line_callback()` does nothing, `frank_video_pump()` is not needed. 60 Hz only; no CRT modes.
- **Two modes.** `frank_video_set_mode(320, 240)` for the game, `(640, 480)` for the menus.
- **640x480 needs 27159 bytes of SRAM** from `frank_video_hires_memory(n)`; the default takes them from the SRAM heap. When there is not enough, `frank_video_set_mode()` returns false and the menus come out halved or blank: check it. A firmware short of SRAM lends memory of its own, which it has back while the mode is off:
  - return NULL, or fall back to `frank_sram_malloc(n)`, when the region is smaller than `n`. The pointer is kept after the first call;
  - put the *whole* region aside before the mode comes on, and take the picture behind the menu from the copy (frank-micro showed the tables as garbage);
  - after the mode is off, wait for two vertical blanks before taking it back;
  - code can be lent too (frank-msx, frank-snes): a section of its own, loaded again from flash. See [the section's load address](ld-section-load-gap.md).
- **`frank_video_init()` before `frank_input_init()`.** It claims DMA channels 0-3 by number; a USB host started first takes one of them, and the claim panics.
- **One `frank_video_set_palette()` before the video starts.** The second waits for a vertical blank that never comes (black screen, no console: frank-spectrum).
- It takes all of SCRATCH_X and part of SCRATCH_Y, each with a 4 KB-aligned table at its start. A firmware with a linker script of its own puts those first, as `ld/memmap_frank.ld` does (`.scratch_y.hdmi_tab`), or the bank overflows (frank-redalert). Core 1's stack does not fit in SCRATCH_Y beside them (frank-dk1).
- **Porting from HSTX lines (`psxv_set_line_callback`)**: 8-bit pictures become a row callback at 640x480, the palette given to `frank_video_set_palette()`; a cursor or doubled pixels go into one row buffer, which the driver has read by the callback's return (frank-redalert, frank-dk1). For more than 256 colours the lines can be made as TMDS symbols, 15 bits a pixel (frank-video, `video_pio` in its CMakeLists.txt: a patched copy of the driver).
- **USB host:** on Z0 use `FRANK_USB_HOST=both` in a release (a keyboard in either socket), `pio` with the USB console.
- A capture stick takes 4-10 s to lock after a reset: wait before calling it "no signal".

**Found in:** frank-ecat, frank-quake2, frank-spectrum, frank-emu80, frank-snes, frank-micro, frank-video.
