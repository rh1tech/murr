/*
 * MURR — CVBS: colour composite video from one pin (cvbs.c).
 *
 * NTSC, 240 progressive lines of 320 pixels from an 8-bit palette, made by
 * one PWM slice whose compare value DMA rewrites at four times the colour
 * subcarrier. The pin drives the socket through 75 R into the set's 75 R,
 * so PWM duty is video voltage: full duty is 1.65 V.
 *
 * clk_sys must be 315 MHz - 88 times the NTSC subcarrier, which is what
 * makes a whole number of system clocks per sample. cvbs_init() refuses
 * any other.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: MIT
 */
#ifndef MURR_CVBS_H
#define MURR_CVBS_H

#include <stdbool.h>
#include <stdint.h>

#define CVBS_W 320
#define CVBS_H 240

/* Claim the pin, a PWM slice and two DMA channels. False when clk_sys is
 * not 315 MHz or the pin has no PWM. Nothing is sent until cvbs_start(). */
bool cvbs_init(unsigned pin);

/* The picture: row y (0..239) as 320 palette indices, or NULL for a black
 * line. Called from the DMA interrupt a line ahead, so it has to be quick
 * and in RAM. */
void cvbs_set_row_source(const uint8_t *(*row)(uint32_t y));

/* Called from the interrupt at the start of every field (60 Hz). */
void cvbs_set_vsync(void (*fn)(void));

/* Palette entry i as 8-bit RGB. Safe while running: the two halves of the
 * entry are each one word, so a line may show the old colour or the new. */
void cvbs_set_palette(uint8_t i, uint8_t r, uint8_t g, uint8_t b);

/* Start sending. The line interrupt (DMA_IRQ_0) runs on this core. */
void cvbs_start(void);

/* Fields sent, and the interrupt's longest run in microseconds. */
extern volatile uint32_t cvbs_fields;
extern volatile uint32_t cvbs_irq_max_us;

#endif /* MURR_CVBS_H */
