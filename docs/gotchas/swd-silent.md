# SWD silent on a good wire

**Symptom.** openocd says "cannot read IDR" at every speed, in BOOTSEL too, though the wiring is good and the probe's UART works. A full power-off does not clear it.

**Cause.** Not proven. Asked from inside the chip (SYSCFG DBGFORCE), the debug port ignored a line reset and answered after ARM's dormant-to-SWD sequence. Putting it to sleep on purpose did not bring the fault back: openocd woke it.

**Fix.** `frank swdwake BOARD` (a RAM-only program, no flash written), then flash. SWD then held through BOOTSEL, a flash and a firmware start. It needs the console or BOOTSEL. Do not blame the wires first.

**Found in:** frank-genesis (FRANK PGA, 2026-12-25).
