/*
 * MURR — CVBS: colour composite video from one pin. See cvbs.h.
 *
 * Written from the NTSC specification. The idea of making composite with a
 * single PWM pin and DMA, at four samples per subcarrier cycle, comes from
 * lovyan03's and KenKen's work (and xrip's rp2040-ntsc-tv, which showed it
 * running on this board); none of their code is used here.
 *
 *
 * THE SAMPLE CLOCK
 *
 * NTSC's subcarrier is 315/88 MHz, so at clk_sys = 315 MHz a PWM period of
 * 22 clocks is exactly a quarter of a subcarrier cycle: every sample lands
 * on 0, 90, 180 or 270 degrees, and colour is four table entries per
 * palette index rather than arithmetic per pixel.
 *
 * A line is 908 samples, 227 whole subcarrier cycles (63.42 us), so every
 * line starts on the same phase. Broadcast NTSC has 227.5, and 910 samples
 * was tried first: the capture card on the bench would not lock to it at
 * 240p and locked at once to 908 - the whole-cycle line that 240p sources
 * commonly send. The cost is a stationary pattern in flat colours instead
 * of one that cancels from line to line.
 *
 * Period 22 rather than 11 at half the clock: the same sample rate with 23
 * duty levels instead of 12, so 75 mV a step into the set's 75 R.
 *
 * Other clocks: the period is clk_sys over the sample rate, rounded, and
 * the clock is taken when that leaves the subcarrier within CVBS_MAX_PPM
 * (a set's colour lock pulls in a few hundred hertz either way). The PLL
 * makes only 157.5, 315 and 630 MHz exactly; 444 MHz is period 31 at
 * +307 ppm (+1.1 kHz), with 32 levels of 53 mV; 501 MHz (the PLL's
 * reference at 6 MHz) is period 35 at -272 ppm (-974 Hz), 36 levels of
 * 47 mV.
 *
 *
 * THE FIELD
 *
 * 262 lines, not interlaced (240p, what consoles send): 3 equalising lines,
 * 3 of serrated vertical sync, 3 equalising, 13 blank lines with burst,
 * then the 240 picture lines.
 *
 *
 * THE LINES
 *
 * Two line buffers alternate. A data channel sends one to the PWM compare
 * register, paced by the slice's wrap; a control channel then loads the
 * other buffer's address from a two-word ring and restarts it, so there is
 * no gap between lines. The data channel's completion interrupt refills
 * the buffer it has just finished with the line after next.
 *
 * Every line has the same phase, so the burst never changes. A refill
 * copies the sync and burst only when the kind of line changes, and a
 * picture line is 320 word writes from a table.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: MIT
 */
#include "cvbs.h"

#include <string.h>

#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/gpio.h"
#include "hardware/irq.h"
#include "hardware/pwm.h"
#include "pico/time.h"

/* ---- the sample grid: 4 x 315/88 MHz = 14.318 MHz ---- */
#define SAMPLE_HZ     (315000000.0 / 22.0)
#ifndef CVBS_MAX_PPM
#define CVBS_MAX_PPM  400
#endif
static unsigned pwm_period = 22u;         /* clk_sys per sample            */
#define PWM_PERIOD    pwm_period
#define LINE          908u                /* 227 cycles, 63.42 us          */
#define HALF          (LINE / 2u)
#define FIELD_LINES   262u

/* line layout, in samples */
#define HSYNC         67u                 /* 4.7 us                        */
#define EQ_PULSE      33u                 /* 2.3 us                        */
#define SERRATION     67u                 /* 4.7 us high in a broad pulse  */
#define BURST_AT      76u                 /* after a 0.6 us breezeway      */
#define BURST_LEN     36u                 /* 9 cycles                      */
#define PIC_AT        202u                /* 640 samples, centred          */
#define PIC_LEN       (CVBS_W * 2u)
_Static_assert((PIC_AT & 3u) == 2u, "make_line()'s table order assumes the picture starts on phase 2");
_Static_assert(LINE % 4u == 0u, "every line must start on the same phase");

/* field layout, in lines */
#define VS_FIRST      3u
#define EQ2_FIRST     6u
#define BLANK_FIRST   9u
#define PIC_FIRST     (FIELD_LINES - CVBS_H)   /* 22 */

/* ---- levels: duty steps of 1.65 V / period (75 mV at 22) into 75 R ---- */
#define STEP_MV       (1650.0f / (float)pwm_period)
#define SYNC_LV       0u
#define BLANK_MV      286.0f              /* 0 IRE                         */
#define WHITE_MV      1000.0f             /* 100 IRE                       */
#define SETUP         0.075f              /* black at 7.5 IRE              */
#define BURST_AMP     0.2f                /* 20 IRE either side            */

static uint16_t blank_lv;

static uint16_t tmpl_eq[LINE], tmpl_vs[LINE], tmpl_line[LINE];
static uint16_t buf[2][LINE] __attribute__((aligned(4)));
static uint32_t ring[2] __attribute__((aligned(8)));

/* A picture sample pair as one word: phases 0 and 1, and 2 and 3. */
static uint32_t pal_a[256], pal_b[256];

enum { KIND_NONE, KIND_EQ, KIND_VS, KIND_LINE };
static uint8_t buf_kind[2];

static int dma_data = -1, dma_ctrl = -1;
static unsigned cvbs_pin;
static const uint8_t *(*row_src)(uint32_t y);
static void (*vsync_fn)(void);
static uint32_t sent_line;      /* the line in the buffer that just finished */
static uint32_t done_buf;       /* which buffer that was                     */

volatile uint32_t cvbs_fields;
volatile uint32_t cvbs_irq_max_us;

/* ------------------------------------------------------------------ */

static uint16_t level(float ire) {      /* ire 0..1 above blanking */
    const float mv = BLANK_MV + ire * (WHITE_MV - BLANK_MV);
    int v = (int)(mv / STEP_MV + 0.5f);
    if (v < 0) v = 0;
    if (v > (int)PWM_PERIOD) v = (int)PWM_PERIOD;
    return (uint16_t)v;
}

static void fill(uint16_t *line, unsigned from, unsigned n, uint16_t v) {
    for (unsigned i = 0; i < n; i++) line[from + i] = v;
}

static void build_templates(void) {
    blank_lv = level(0.0f);

    /* equalising: two short pulses a line */
    fill(tmpl_eq, 0, LINE, blank_lv);
    fill(tmpl_eq, 0, EQ_PULSE, SYNC_LV);
    fill(tmpl_eq, HALF, EQ_PULSE, SYNC_LV);

    /* vertical sync: two broad pulses, each broken by a serration */
    fill(tmpl_vs, 0, LINE, SYNC_LV);
    fill(tmpl_vs, HALF - SERRATION, SERRATION, blank_lv);
    fill(tmpl_vs, LINE - SERRATION, SERRATION, blank_lv);

    /* an ordinary line: sync, then the burst on the -U axis. Sample s of
     * every line is at phase s mod 4. */
    fill(tmpl_line, 0, LINE, blank_lv);
    fill(tmpl_line, 0, HSYNC, SYNC_LV);
    for (unsigned s = BURST_AT; s < BURST_AT + BURST_LEN; s++) {
        const unsigned ph = s & 3u;
        const float b = ph == 1 ? -BURST_AMP : ph == 3 ? BURST_AMP : 0.0f;
        tmpl_line[s] = level(b);
    }
}

void cvbs_set_palette(uint8_t i, uint8_t r8, uint8_t g8, uint8_t b8) {
    const float r = r8 / 255.0f, g = g8 / 255.0f, b = b8 / 255.0f;
    const float y = 0.299f * r + 0.587f * g + 0.114f * b;
    const float u = 0.493f * (b - y), v = 0.877f * (r - y);
    const float base = SETUP + (1.0f - SETUP) * y;
    /* U sin + V cos at 0, 90, 180, 270 degrees */
    const uint16_t s0 = level(base + v), s1 = level(base + u);
    const uint16_t s2 = level(base - v), s3 = level(base - u);
    pal_a[i] = (uint32_t)s0 | (uint32_t)s1 << 16;
    pal_b[i] = (uint32_t)s2 | (uint32_t)s3 << 16;
}

void cvbs_set_row_source(const uint8_t *(*row)(uint32_t y)) { row_src = row; }
void cvbs_set_vsync(void (*fn)(void)) { vsync_fn = fn; }

/* ------------------------------------------------------------------ */

static void __not_in_flash_func(make_line)(uint32_t b, uint32_t ln) {
    uint16_t *out = buf[b];

    if (ln < BLANK_FIRST) {
        const bool vs = ln >= VS_FIRST && ln < EQ2_FIRST;
        const uint8_t kind = vs ? KIND_VS : KIND_EQ;
        if (buf_kind[b] != kind) {
            memcpy(out, vs ? tmpl_vs : tmpl_eq, sizeof tmpl_eq);
            buf_kind[b] = kind;
        }
        return;
    }

    if (buf_kind[b] != KIND_LINE) {
        memcpy(out, tmpl_line, sizeof tmpl_line);
        buf_kind[b] = KIND_LINE;
    }

    uint32_t *px = (uint32_t *)(out + PIC_AT);
    const uint8_t *row = NULL;
    if (ln >= PIC_FIRST && row_src) row = row_src(ln - PIC_FIRST);

    if (!row) {
        const uint32_t v = (uint32_t)blank_lv | (uint32_t)blank_lv << 16;
        for (unsigned x = 0; x < CVBS_W; x++) px[x] = v;
        return;
    }

    /* pixel x starts at sample PIC_AT + 2x, which is phase 2 for even x
     * (PIC_AT is 2 mod 4) and 0 for odd */
    for (unsigned x = 0; x < CVBS_W; x += 2) {
        px[x]     = pal_b[row[x]];
        px[x + 1] = pal_a[row[x + 1]];
    }
}

static void __not_in_flash_func(cvbs_irq)(void) {
    if (!(dma_hw->ints0 & (1u << dma_data))) return;
    dma_hw->ints0 = 1u << dma_data;
    const uint32_t t0 = time_us_32();

    /* The buffer that just finished held sent_line; the other is going out
     * now. Refill this one with the line after that. */
    const uint32_t next = (sent_line + 2u) % FIELD_LINES;
    make_line(done_buf, next);

    sent_line = (sent_line + 1u) % FIELD_LINES;
    done_buf ^= 1u;
    if (sent_line == FIELD_LINES - 1u) {   /* line 0 is starting */
        cvbs_fields++;
        if (vsync_fn) vsync_fn();
    }

    const uint32_t us = time_us_32() - t0;
    if (us > cvbs_irq_max_us) cvbs_irq_max_us = us;
}

/* ------------------------------------------------------------------ */

bool cvbs_init(unsigned pin) {
    const uint32_t hz = clock_get_hz(clk_sys);
    const unsigned period = (unsigned)((double)hz / SAMPLE_HZ + 0.5);
    const double ppm = ((double)hz / period / SAMPLE_HZ - 1.0) * 1e6;
    if (period < 11u || ppm > CVBS_MAX_PPM || ppm < -CVBS_MAX_PPM) return false;
    pwm_period = period;
    if (pin >= NUM_BANK0_GPIOS) return false;

    cvbs_pin = pin;
    build_templates();
    for (unsigned i = 0; i < 256; i++)
        cvbs_set_palette((uint8_t)i, (uint8_t)i, (uint8_t)i, (uint8_t)i);

    memcpy(buf[0], tmpl_eq, sizeof tmpl_eq);
    memcpy(buf[1], tmpl_eq, sizeof tmpl_eq);
    buf_kind[0] = buf_kind[1] = KIND_EQ;

    const uint slice = pwm_gpio_to_slice_num(pin);
    pwm_config c = pwm_get_default_config();
    pwm_config_set_clkdiv_int(&c, 1);
    pwm_config_set_wrap(&c, PWM_PERIOD - 1u);
    pwm_init(slice, &c, false);
    pwm_set_gpio_level(pin, blank_lv);
    gpio_set_function(pin, GPIO_FUNC_PWM);

    dma_data = dma_claim_unused_channel(true);
    dma_ctrl = dma_claim_unused_channel(true);
    return true;
}

void cvbs_start(void) {
    const uint slice = pwm_gpio_to_slice_num(cvbs_pin);
    /* the compare register holds A in its low half and B in its high */
    volatile uint16_t *cc = (volatile uint16_t *)&pwm_hw->slice[slice].cc;
    if (pwm_gpio_to_channel(cvbs_pin) == PWM_CHAN_B) cc++;

    ring[0] = (uint32_t)buf[1];
    ring[1] = (uint32_t)buf[0];

    dma_channel_config d = dma_channel_get_default_config((uint)dma_data);
    channel_config_set_transfer_data_size(&d, DMA_SIZE_16);
    channel_config_set_read_increment(&d, true);
    channel_config_set_write_increment(&d, false);
    channel_config_set_dreq(&d, pwm_get_dreq(slice));
    channel_config_set_chain_to(&d, (uint)dma_ctrl);
    dma_channel_configure((uint)dma_data, &d, cc, buf[0], LINE, false);

    /* one word from the ring into the data channel's read address, then
     * chain back to it: the next line starts with no gap */
    dma_channel_config k = dma_channel_get_default_config((uint)dma_ctrl);
    channel_config_set_transfer_data_size(&k, DMA_SIZE_32);
    channel_config_set_read_increment(&k, true);
    channel_config_set_write_increment(&k, false);
    channel_config_set_ring(&k, false, 3);
    channel_config_set_chain_to(&k, (uint)dma_data);
    dma_channel_configure((uint)dma_ctrl, &k, &dma_hw->ch[dma_data].read_addr,
                          ring, 1, false);

    /* lines 0 and 1 are equalising and already in place; the first
     * completion refills buffer 0 with line 2 */
    sent_line = 0;
    done_buf = 0;

    dma_channel_set_irq0_enabled((uint)dma_data, true);
    irq_add_shared_handler(DMA_IRQ_0, cvbs_irq, PICO_SHARED_IRQ_HANDLER_HIGHEST_ORDER_PRIORITY);
    irq_set_enabled(DMA_IRQ_0, true);

    pwm_set_enabled(slice, true);
    dma_channel_start((uint)dma_data);
}
