# A static inline called twice leaves SRAM for flash

**Symptom.** A scan-out or other SRAM loop gets slower after an unrelated change, and only under load: a PIO HDMI picture drops out for a second whenever the screen changes a lot, with lines begun before they were built.

**Cause.** `__not_in_flash_func` covers the function it marks, not what it calls. A big `static inline` helper is inlined while it has one caller; give it a second and GCC may keep one out-of-line copy (`name.constprop.0`, `.isra`, `.part`, `.cold`), and that copy goes to `.text`, in flash. The SRAM loop now calls flash through a veneer, and with the XIP cache shared with the PSRAM its lines took ~18% longer.

**Fix.** `__attribute__((always_inline))` on the helper, or one call site, or the helper itself `__not_in_flash_func`. `frank check ELF` flags it (`sram-calls-flash-clone`: a veneer in SRAM to a compiler clone in flash).

**Found in:** frank-amiga 2.02 (scanlines gave `tl_active` a second caller in `video_pio.c`).
