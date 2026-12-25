# A dev build's console is the board's own USB CDC; a release build's is the probe's UART

**Symptom.** Nothing comes out of the debug probe's serial port and ~BOOT~ sent there does nothing; or no USB console appears after a flash.

**Cause.** The image decides. FRANK_CONSOLE=usb talks on the native port's USB CDC only. FRANK_CONSOLE=uart (release and HID builds: the native port is the USB host) talks on the console UART only, which the debug probe carries when its TX and RX are on those pins.

**Fix.** Let `frank flash`, `cmd` and `console` choose: the USB console first, then the probe's UART. Address the board by its USB serial and the probe by its own (bench.yaml), never by tty name.

**Found in:** frank-diablo, frank-war1, frank-war2, frank-react bench notes. Both ways on the M2 pinout: frank-dk1, frank-genesis (FRANK PGA).
