/* benchmem.h — the PSRAM bench's memory and clock (pico-coco3 design.md
 * §4; design.md §21.4): the Plus 2 W's 8 MB of PSRAM on QMI chip select
 * 1, verified before it is used, and the 300 MHz clock the PSRAM bench
 * may run at. Linked into pico-coco-bench alone: the emulator stays at
 * 150 MHz with no PSRAM (D3).
 */
#ifndef PICO_COCO_BENCHMEM_H
#define PICO_COCO_BENCHMEM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* The PSRAM's cached window: chip select 1, 16 MB above flash's. */
#define BENCHMEM_PSRAM_BASE   ((uint8_t *)0x11000000u)
#define BENCHMEM_PSRAM_GPIO   47u     /* QMI CS1 on the Plus 2 W (HW §2.4) */
#define BENCHMEM_PSRAM_BYTES  (8u * 1024u * 1024u)

/* Bring the PSRAM up at the clock running now: the chip's id read over
 * QMI chip select 1, then the SDK's quad-mode set-up with its timing for
 * this clock. Call before raising the clock: the read resets the flash's
 * timing (hardware-notes.md §3). Returns the size the id gives, or 0. */
size_t benchmem_psram_init(void);

/* 150 to 300 MHz, from 150, at power-on: the rail to 1.20 V and a
 * millisecond, then from SRAM with interrupts off, the flash's divider
 * and RX delay doubled and the PSRAM's timing set for 300 MHz, then the
 * PLL, then clk_peri onto clk_sys (hardware-notes.md §2.4, §3). */
bool benchmem_clock_300(void);

/* The PSRAM's QMI timing (M1) as it is now. */
uint32_t benchmem_psram_timing(void);

/* The round trip hardware-notes.md §2.4 prescribes, over the whole 8 MB:
 * a word at every power-of-two offset, then 64 Ki pseudo-random words at
 * spread offsets, then the same inverted, each pass written through the
 * cached window, cleaned and invalidated out of the XIP cache, and read
 * back. It overwrites the PSRAM. */
typedef struct {
    uint32_t words;       /* checked                                   */
    uint32_t bad;         /* that came back different                  */
    uint32_t first_bad;   /* the first bad word's byte offset          */
    uint32_t got, want;   /* what it held, and what it should have     */
    uint32_t us;          /* how long the whole check took             */
} benchmem_check_t;

bool benchmem_psram_check(benchmem_check_t *r);

/* Core 1 reading the image's flash through the XIP cache in a loop, as
 * the presenter's flash code and data contend for it (HW §9.8). */
void benchmem_core1_start(void);

#endif /* PICO_COCO_BENCHMEM_H */
