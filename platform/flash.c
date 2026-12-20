/* frank-sdk — primary flash storage (RP2040 and RP2350).
 * SDK flash operations restore XIP and, on RP2350, clean the XIP cache and
 * preserve CS1. Restore the application's overclock settings before any
 * further XIP access, as in pico-gameboy and frank_launch.c.
 * SPDX-License-Identifier: MIT
 */
#include "frank/flash.h"

#include <string.h>

#include "frank/platform.h"
#include "hardware/clocks.h"
#include "hardware/flash.h"
#include "hardware/regs/addressmap.h"
#include "hardware/sync.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"
#if PICO_RP2040
#include "hardware/structs/ssi.h"
#else
#include "hardware/structs/qmi.h"
#endif

#define FLASH_XIP_BYTES (16u * 1024u * 1024u)
#define LOCKOUT_TIMEOUT_US 250000u

_Static_assert(FRANK_FLASH_PAGE_SIZE == FLASH_PAGE_SIZE, "flash page size");
_Static_assert(FRANK_FLASH_SECTOR_SIZE == FLASH_SECTOR_SIZE, "flash sector size");

/* Absolute linker symbol: offset of the first reserved byte in an ordinary
 * frank_firmware image. Do not use its contents as a C variable. */
extern const uint8_t __flash_binary_end[];
extern const uint8_t __frank_flash_reserve[];
static uint32_t detected_bytes;

/* The chip's own size once probed (frank_flash_probe, at boot): a board's
 * flash differs by module (the Pico 2's 4 MB, a 16 MB one on the same
 * board); the board file's only until then. At most the XIP window. */
uint32_t frank_flash_size(void) {
    uint32_t bytes = detected_bytes ? detected_bytes : PICO_FLASH_SIZE_BYTES;
    if (bytes > FLASH_XIP_BYTES) bytes = FLASH_XIP_BYTES;
    return bytes;
}

static uint32_t writable_end(void) {
#if FRANK_LAUNCHER_KB
    /* The launcher owns a non-contiguous layout; its writer is separate. */
    return 0;
#else
    uintptr_t limit = (uintptr_t)__frank_flash_reserve;
    uint32_t size = frank_flash_size();
    if (limit < size) size = (uint32_t)limit;
    return size & ~(FLASH_SECTOR_SIZE - 1u);
#endif
}

uint32_t frank_flash_free_offset(void) {
    uintptr_t end = (uintptr_t)__flash_binary_end;
    uint32_t limit = writable_end();
    if (end < XIP_BASE || end - XIP_BASE >= limit) return 0;
    uint32_t first = ((uint32_t)(end - XIP_BASE) + FLASH_SECTOR_SIZE - 1u) & ~(FLASH_SECTOR_SIZE - 1u);
    return first < limit ? first : 0;
}

uint32_t frank_flash_free_size(void) {
    uint32_t first = frank_flash_free_offset();
    return first ? writable_end() - first : 0;
}

uint32_t frank_flash_frequency(void) {
#if PICO_RP2040
    uint32_t d = ssi_hw->baudr;
    return d ? clock_get_hz(clk_sys) / d : 0;
#else
    uint32_t d = (qmi_hw->m[0].timing & QMI_M0_TIMING_CLKDIV_BITS) >> QMI_M0_TIMING_CLKDIV_LSB;
    return clock_get_hz(clk_sys) / (d ? d : 256u);
#endif
}

bool frank_flash_core1_init(void) {
    if (get_core_num() != 1 || __get_current_exception()) return false;
    if (!multicore_lockout_victim_is_initialized(1)) multicore_lockout_victim_init();
    return true;
}

static bool mode_valid(frank_flash_mode_t mode) {
    return mode == FRANK_FLASH_CORE1_LOCKOUT || mode == FRANK_FLASH_CORE1_IDLE;
}

static frank_flash_result_t context_check(frank_flash_mode_t mode) {
    if (!mode_valid(mode)) return FRANK_FLASH_ERR_ARGUMENT;
    if (get_core_num() != 0 || __get_current_exception()) return FRANK_FLASH_ERR_UNSAFE;
#if !PICO_RP2040
    /* The SDK's ROM flash-exit sequence also exits XIP mode on CS1 when
     * ROM FLASH_DEVINFO describes a RAM device there. The SDK intentionally
     * restores a serial RAM config in that case. Restoring our QPI register
     * snapshot alone would leave the device in the wrong mode. frank-sdk's
     * own PSRAM setup leaves FLASH_DEVINFO CS1 unset; reject the other case. */
    if (flash_devinfo_get_cs_size(1) != FLASH_DEVINFO_SIZE_NONE) return FRANK_FLASH_ERR_UNSAFE;
#endif
    if (mode == FRANK_FLASH_CORE1_LOCKOUT && !multicore_lockout_victim_is_initialized(1))
        return FRANK_FLASH_ERR_UNSAFE;
    return FRANK_FLASH_OK;
}

static frank_flash_result_t enter(frank_flash_mode_t mode, uint32_t *irq) {
    frank_flash_result_t rc = context_check(mode);
    if (rc != FRANK_FLASH_OK) return rc;
    if (mode == FRANK_FLASH_CORE1_LOCKOUT && !multicore_lockout_start_timeout_us(LOCKOUT_TIMEOUT_US))
        return FRANK_FLASH_ERR_TIMEOUT;
    *irq = save_and_disable_interrupts();
    return FRANK_FLASH_OK;
}

static frank_flash_result_t leave(frank_flash_mode_t mode, uint32_t irq, frank_flash_result_t rc) {
    restore_interrupts(irq);
    if (mode == FRANK_FLASH_CORE1_LOCKOUT && !multicore_lockout_end_timeout_us(LOCKOUT_TIMEOUT_US))
        return FRANK_FLASH_ERR_TIMEOUT;
    return rc;
}

static bool in_storage(uint32_t offset, size_t bytes) {
    uint32_t first = frank_flash_free_offset(), limit = writable_end();
    return first && bytes && offset >= first && offset < limit && bytes <= limit - offset;
}

static bool in_sram(const void *data, size_t bytes) {
    uintptr_t p = (uintptr_t)data;
    return p >= SRAM_BASE && p < SRAM_END && bytes <= SRAM_END - p;
}

typedef enum { OP_ERASE, OP_PROGRAM, OP_JEDEC } flash_op_t;

/* Entire hardware operation, including restoring the fast read timing, runs
 * from SRAM. No logging, allocator, or XIP data in this function. The SDK
 * flash_range_* / flash_do_cmd are RAM functions, and handle cache flushing. */
static void __no_inline_not_in_flash_func(flash_op)(flash_op_t op, uint32_t offset,
                                                    const uint8_t *data, size_t bytes, uint8_t *id) {
#if PICO_RP2040
    const uint32_t divider = ssi_hw->baudr;
#else
    const uint32_t t0 = qmi_hw->m[0].timing, c0 = qmi_hw->m[0].rcmd, f0 = qmi_hw->m[0].rfmt;
    const uint32_t t1 = qmi_hw->m[1].timing, c1 = qmi_hw->m[1].rcmd, f1 = qmi_hw->m[1].rfmt;
#endif
    if (op == OP_ERASE) {
        flash_range_erase(offset, bytes);
    } else if (op == OP_PROGRAM) {
        flash_range_program(offset, data, bytes);
    } else {
        uint8_t tx[4];
        tx[0] = 0x9f; tx[1] = 0; tx[2] = 0; tx[3] = 0;
        flash_do_cmd(tx, id, sizeof tx);
    }
#if PICO_RP2040
    ssi_hw->ssienr = 0;
    ssi_hw->baudr = divider;
    ssi_hw->ssienr = 1;
#else
    qmi_hw->m[0].timing = t0; qmi_hw->m[0].rcmd = c0; qmi_hw->m[0].rfmt = f0;
    qmi_hw->m[1].timing = t1; qmi_hw->m[1].rcmd = c1; qmi_hw->m[1].rfmt = f1;
#endif
    __dsb();
    __isb();
}

frank_flash_result_t frank_flash_probe(frank_flash_mode_t mode, frank_flash_info_t *info) {
    if (!info) return FRANK_FLASH_ERR_ARGUMENT;
    *info = (frank_flash_info_t){0};
    uint32_t irq;
    frank_flash_result_t rc = enter(mode, &irq);
    if (rc != FRANK_FLASH_OK) return rc;
    uint8_t id[4];
    flash_op(OP_JEDEC, 0, NULL, 0, id);
    info->manufacturer = id[1];
    info->type = id[2];
    info->density = id[3];
    if (id[1] == 0 || id[1] == 0xff || id[3] < 0x10 || id[3] > 0x1f) {
        rc = FRANK_FLASH_ERR_JEDEC;
    } else {
        info->bytes = 1u << id[3];
        detected_bytes = info->bytes;
    }
    return leave(mode, irq, rc);
}

static bool erased(const uint8_t *p, size_t bytes) {
    for (size_t i = 0; i < bytes; ++i) if (p[i] != 0xff) return false;
    return true;
}

frank_flash_result_t frank_flash_erase(uint32_t offset, size_t bytes, frank_flash_mode_t mode) {
    frank_flash_result_t rc = context_check(mode);
    if (rc != FRANK_FLASH_OK) return rc;
    if (!bytes || (offset & (FLASH_SECTOR_SIZE - 1u)) || (bytes & (FLASH_SECTOR_SIZE - 1u)))
        return FRANK_FLASH_ERR_ARGUMENT;
    if (!in_storage(offset, bytes)) return FRANK_FLASH_ERR_RANGE;
    bool changed = false;
    while (bytes) {
        uint32_t irq;
        rc = enter(mode, &irq);
        if (rc != FRANK_FLASH_OK) return rc;
        const uint8_t *dst = (const uint8_t *)(uintptr_t)(XIP_BASE + offset);
        if (!erased(dst, FLASH_SECTOR_SIZE)) {
            flash_op(OP_ERASE, offset, NULL, FLASH_SECTOR_SIZE, NULL);
            changed = true;
            if (!erased(dst, FLASH_SECTOR_SIZE)) rc = FRANK_FLASH_ERR_VERIFY;
        }
        rc = leave(mode, irq, rc);
        if (rc != FRANK_FLASH_OK) return rc;
        offset += FLASH_SECTOR_SIZE;
        bytes -= FLASH_SECTOR_SIZE;
        frank_watchdog_feed();
    }
    return changed ? FRANK_FLASH_OK : FRANK_FLASH_UNCHANGED;
}

frank_flash_result_t frank_flash_program(uint32_t offset, const void *data, size_t bytes, frank_flash_mode_t mode) {
    frank_flash_result_t rc = context_check(mode);
    if (rc != FRANK_FLASH_OK) return rc;
    if (!bytes || (offset & (FLASH_PAGE_SIZE - 1u)) || (bytes & (FLASH_PAGE_SIZE - 1u)) || !in_sram(data, bytes))
        return FRANK_FLASH_ERR_ARGUMENT;
    if (!in_storage(offset, bytes)) return FRANK_FLASH_ERR_RANGE;
    const uint8_t *src = data;
    bool changed = false;
    /* Check the entire request before writing any page. A bit set in src
     * must already be set in the flash; erase is the only way to set a bit. */
    const uint8_t *old = (const uint8_t *)(uintptr_t)(XIP_BASE + offset);
    for (size_t i = 0; i < bytes; ++i)
        if ((old[i] & src[i]) != src[i]) return FRANK_FLASH_ERR_NEEDS_ERASE;
    while (bytes) {
        uint32_t irq;
        rc = enter(mode, &irq);
        if (rc != FRANK_FLASH_OK) return rc;
        size_t n = bytes < FLASH_SECTOR_SIZE ? bytes : FLASH_SECTOR_SIZE;
        const uint8_t *dst = (const uint8_t *)(uintptr_t)(XIP_BASE + offset);
        if (memcmp(dst, src, n)) {
            flash_op(OP_PROGRAM, offset, src, n, NULL);
            changed = true;
            if (memcmp(dst, src, n)) rc = FRANK_FLASH_ERR_VERIFY;
        }
        rc = leave(mode, irq, rc);
        if (rc != FRANK_FLASH_OK) return rc;
        offset += (uint32_t)n;
        src += n;
        bytes -= n;
        frank_watchdog_feed();
    }
    return changed ? FRANK_FLASH_OK : FRANK_FLASH_UNCHANGED;
}

frank_flash_result_t frank_flash_write_sector(uint32_t offset, const void *data, frank_flash_mode_t mode) {
    frank_flash_result_t rc = context_check(mode);
    if (rc != FRANK_FLASH_OK) return rc;
    if ((offset & (FLASH_SECTOR_SIZE - 1u)) || !in_sram(data, FLASH_SECTOR_SIZE)) return FRANK_FLASH_ERR_ARGUMENT;
    if (!in_storage(offset, FLASH_SECTOR_SIZE)) return FRANK_FLASH_ERR_RANGE;
    uint32_t irq;
    rc = enter(mode, &irq);
    if (rc != FRANK_FLASH_OK) return rc;
    const uint8_t *dst = (const uint8_t *)(uintptr_t)(XIP_BASE + offset);
    if (!memcmp(dst, data, FLASH_SECTOR_SIZE)) {
        rc = FRANK_FLASH_UNCHANGED;
    } else {
        if (!erased(dst, FLASH_SECTOR_SIZE)) {
            flash_op(OP_ERASE, offset, NULL, FLASH_SECTOR_SIZE, NULL);
            if (!erased(dst, FLASH_SECTOR_SIZE)) rc = FRANK_FLASH_ERR_VERIFY;
        }
        if (rc == FRANK_FLASH_OK && !erased(data, FLASH_SECTOR_SIZE))
            flash_op(OP_PROGRAM, offset, data, FLASH_SECTOR_SIZE, NULL);
        if (rc == FRANK_FLASH_OK && memcmp(dst, data, FLASH_SECTOR_SIZE)) rc = FRANK_FLASH_ERR_VERIFY;
    }
    rc = leave(mode, irq, rc);
    frank_watchdog_feed();
    return rc;
}

const char *frank_flash_result_text(frank_flash_result_t rc) {
    switch (rc) {
        case FRANK_FLASH_OK: return "OK";
        case FRANK_FLASH_UNCHANGED: return "unchanged";
        case FRANK_FLASH_ERR_ARGUMENT: return "invalid argument/alignment or non-SRAM buffer";
        case FRANK_FLASH_ERR_RANGE: return "outside writable flash storage";
        case FRANK_FLASH_ERR_UNSAFE: return "unsafe core/IRQ context or core 1 not initialized";
        case FRANK_FLASH_ERR_TIMEOUT: return "core 1 lockout timeout (write may have occurred)";
        case FRANK_FLASH_ERR_VERIFY: return "flash verification failed";
        case FRANK_FLASH_ERR_NEEDS_ERASE: return "programming would set a cleared bit; erase first";
        case FRANK_FLASH_ERR_JEDEC: return "invalid or unknown JEDEC density";
        default: return "unknown flash result";
    }
}
