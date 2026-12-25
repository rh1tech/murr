# The bench

How a frank-sdk firmware is flashed, talked to and watched, with nobody at the board.
The `frank` CLI (`mcp/.venv/bin/frank`) and the `frank-dev` MCP server do all of it.

## Setup, once per machine

```
cd frank-sdk/mcp && python3 -m venv .venv && .venv/bin/pip install -e ".[test]"
cp bench.example.yaml ~/.config/frank/bench.yaml     # then put your boards' serials in
.venv/bin/frank status                               # what is connected
```

Boards are found by their USB serial number, never by tty name (those move between
plugs). The serial is the firmware's own (its USB CDC console, and the same in BOOTSEL).

## Flash

`frank flash NA build-na/na_fw.uf2` (or `./flash.sh NX` in a firmware repo):

1. `~BOOT~` on the board's USB CDC console, or without one on the debug probe's UART,
   again every 5 s for 40 s (a firmware still booting reads its console late);
2. `picotool load -v -x --ser SERIAL`; a load that does not say OK fails;
3. only if the console never answered: the boot ROM's reboot to BOOTSEL over the debug
   probe (`rp2xxx rom_api_call RB`, nothing written over SWD);
4. it waits for the USB console to come back, and listens on the probe's UART: an image
   with no USB console is reported with its boot log.

Never ask anyone to press BOOTSEL. If a load fails verify with noisy reads, see
[gotchas/psram-cs-stuck-noisy-flash](gotchas/psram-cs-stuck-noisy-flash.md).

## Talk

`frank cmd NA clocks` runs `~C clocks~` and returns up to its `OK clocks` line.
`~C help~` lists a firmware's commands. Built in: `clocks`, `mem`, `psram`, `bootinfo`,
`crumb`, `prof`, `core1`. Magic words anywhere in the stream: `~BOOT~`, `~RST~`, `~VERB~`, `~PROF~`.

Files on the card (a firmware with `frank_sd_mount()`): `frank put NA LOCAL /PATH` and
`frank get NA /PATH LOCAL` (`~C put PATH SIZE~`, `~C get PATH~`: folders made, checked by
a sum). Commands go out 16 bytes at a time: a UART console (a HID build's, through the
probe) has a 32-byte FIFO and no flow control, and a longer line written at once lost its tail.

## Release images (no USB console)

A `-DFRANK_CONSOLE=uart` build has the native USB port as the host, so the bench reaches it
through the debug probe's UART (the probe's TX and RX on the board's console UART pins, and
`probe:` in bench.yaml). `frank flash`, `cmd`, `console`, `put` and `get` go there by
themselves when the board has no USB console. Test the image that ships, not only the dev
build: it holds the USB host as well and has less SRAM left.

One probe may be listed for several boards. While another of them is on USB and the one
asked for is not, the probe is taken to be on that other board and is not used.

## Watch

- `frank watch DIR`: two frames 10 s apart: *changing*, *frozen* (identical: a hang) or *black*.
  Look at the frames too.
- `frank audio 1000`: RMS and the dominant frequency. The MS2109 stick's pitch is off
  by several percent: check rates with the firmware's own counters.

## When it hangs

A frank-sdk firmware recovers by itself: the watchdog reboots it, safe mode prints the
crumb and the stall PCs (`arm-none-eabi-addr2line -f -e fw.elf PC`) for 8 s, then it
enters BOOTSEL and `frank flash` works again. Three boots in a row that never reached
`frank_boot_ok()` also end in BOOTSEL.

A board that answers on no console: `frank debug M2 build-m2/fw.elf` samples both cores' PC
over the probe's SWD, with the exception and the fault registers. It halts nothing and
writes nothing, so it is safe on a running board too. RP2350 only.

SWD silent ("cannot read IDR") at every speed: see [gotchas/swd-silent](gotchas/swd-silent.md).
