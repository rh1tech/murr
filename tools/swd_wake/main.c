/*
 * frank-sdk: swd_wake — wakes the RP2350's debug port from the inside (SYSCFG
 * DBGFORCE takes the port's pins over): ARM's dormant-to-SWD sequence, a line
 * reset and a read of DPIDR; then back to BOOTSEL. RAM only, no flash written.
 * SPDX-License-Identifier: MIT
 */
#include "pico/bootrom.h"
#include "pico/stdlib.h"
#include "hardware/structs/syscfg.h"

static void drive(int clk, int di) {
    syscfg_hw->dbgforce = SYSCFG_DBGFORCE_ATTACH_BITS | (clk ? SYSCFG_DBGFORCE_SWCLK_BITS : 0)
                          | (di ? SYSCFG_DBGFORCE_SWDI_BITS : 0);
    busy_wait_us(2);
}

static void out(uint32_t v, int bits) {   /* LSB first, taken on the rising edge */
    for (; bits--; v >>= 1) {
        drive(0, v & 1);
        drive(1, v & 1);
    }
}

int main(void) {
    static const uint32_t alert[4] = {0x6209F392, 0x86852D95, 0xE3DDAFE9, 0x19BC0EA2};
    out(0xFF, 8);
    for (int i = 0; i < 4; i++) out(alert[i], 32);
    out(0, 4);
    out(0x1A, 8);                     /* the activation code: SWD */
    out(0xFFFFFFFF, 32);              /* line reset */
    out(0xFFFFFFFF, 28);
    out(0, 8);
    out(0xA5, 8);                     /* read DPIDR: ends the reset state */
    out(0xFFFFFFFF, 32);              /* turnaround, ack, data, parity: the port talks */
    out(0xFF, 6);
    out(0, 8);
    syscfg_hw->dbgforce = SYSCFG_DBGFORCE_RESET;   /* the pins are the probe's again */
    sleep_ms(100);
    reset_usb_boot(0, 0);
    while (true) tight_loop_contents();
}
