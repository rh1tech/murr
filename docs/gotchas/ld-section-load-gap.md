# A section after .data: no gap in RAM that flash does not have

**Symptom.** A HardFault at a random address, or a hang, once a firmware's own code section (`ld/frank_post_data.ld`) is in; it comes and goes with unrelated changes.

**Cause.** crt0 copies everything from `__data_start__` to `__data_end__` in one go, from `__etext`. `.data` ended on 4 bytes and the new section started on 8 (its input's alignment): 4 bytes of gap in RAM, none in flash, so the section was loaded 4 bytes off.

**Fix.** `.emu_text : ALIGN(4) SUBALIGN(4) { ... } > RAM AT> FLASH`. Check with `objdump -h`: VMA minus LMA is the same for `.data` and the section.

**Found in:** frank-snes. frank-msx has the same fragment and is right only by luck of its sizes.
