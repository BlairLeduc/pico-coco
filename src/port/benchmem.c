/* benchmem.c — the PSRAM bench's memory and clock. See benchmem.h. */
#include "benchmem.h"

#include "hardware/clocks.h"
#include "hardware/flash.h"
#include "hardware/gpio.h"
#include "hardware/psram.h"
#include "hardware/structs/qmi.h"
#include "hardware/sync.h"
#include "hardware/vreg.h"
#include "hardware/xip_cache.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"

/* The SDK's own timing for an APS6404 at `hz`: the arithmetic of
 * hardware_psram's psram_configure_params (THIRD-PARTY.md), at its
 * defaults of 133 MHz, 8 us and 18 ns. At 150 MHz, divider 2 and RX
 * delay 2; at 300 MHz, divider 3 and RX delay 3, the PSRAM at 100 MHz,
 * which hardware-notes.md §2.4 measured. */
static uint32_t psram_timing_for(uint32_t hz) {
    const uint32_t max_hz = 133000000u, max_select_ns = 8000u, min_deselect_ns = 18u;
    uint32_t div = (hz + max_hz - 1u) / max_hz;
    if (div == 1u && hz > 100000000u) div = 2u;
    uint32_t rx = div + (hz / div > 100000000u ? 1u : 0u);
    uint32_t period_fs = (uint32_t)(1000000000000000ull / hz);
    uint32_t max_select = (uint32_t)(((uint64_t)max_select_ns * 1000000ull) /
                                     (64ull * period_fs));
    uint32_t min_deselect = (min_deselect_ns * 1000000u + period_fs - 1u) / period_fs -
                            (div + 1u) / 2u;
    return 1u << QMI_M1_TIMING_COOLDOWN_LSB |
           QMI_M1_TIMING_PAGEBREAK_VALUE_1024 << QMI_M1_TIMING_PAGEBREAK_LSB |
           max_select << QMI_M1_TIMING_MAX_SELECT_LSB |
           min_deselect << QMI_M1_TIMING_MIN_DESELECT_LSB |
           rx << QMI_M1_TIMING_RXDELAY_LSB |
           div << QMI_M1_TIMING_CLKDIV_LSB;
}

size_t benchmem_psram_init(void) {
    /* The build says pico2, which has no PSRAM, so the SDK's runtime init
     * leaves chip select 1 alone; the Plus 2 W's is GPIO 47 (HW §2.4). */
    gpio_set_function(BENCHMEM_PSRAM_GPIO, GPIO_FUNC_XIP_CS1);
    flash_devinfo_set_cs_gpio(1, BENCHMEM_PSRAM_GPIO);
    size_t size = psram_detect_size();
    if (size == 0) return 0;
    flash_devinfo_set_cs_size(1, flash_devinfo_bytes_to_size((uint32_t)size));
    if (psram_configure_params(PICO_DEFAULT_PSRAM_MAX_FREQ, PICO_DEFAULT_PSRAM_MAX_SELECT,
                               PICO_DEFAULT_PSRAM_MIN_DESELECT) != PICO_OK)
        return 0;
    uint32_t irq = save_and_disable_interrupts();
    int ok = psram_reinitialize();
    restore_interrupts(irq);
    return ok == PICO_OK ? size : 0;
}

uint32_t benchmem_psram_timing(void) { return qmi_hw->m[1].timing; }

/* From SRAM with interrupts off: nothing may fetch from flash or touch
 * the PSRAM while their timing changes (hardware-notes.md §3). The flash
 * sees at 300 MHz exactly what it saw at 150. */
static void __no_inline_not_in_flash_func(qmi_retime)(uint32_t psram_timing) {
    uint32_t irq = save_and_disable_interrupts();
    uint32_t t = qmi_hw->m[0].timing;
    uint32_t div = (t & QMI_M0_TIMING_CLKDIV_BITS) >> QMI_M0_TIMING_CLKDIV_LSB;
    uint32_t rx = (t & QMI_M0_TIMING_RXDELAY_BITS) >> QMI_M0_TIMING_RXDELAY_LSB;
    div *= 2u;
    rx *= 2u;
    if (div > 255u) div = 255u;
    if (rx > 7u) rx = 7u;
    t &= ~(QMI_M0_TIMING_CLKDIV_BITS | QMI_M0_TIMING_RXDELAY_BITS);
    t |= div << QMI_M0_TIMING_CLKDIV_LSB | rx << QMI_M0_TIMING_RXDELAY_LSB;
    qmi_hw->m[0].timing = t;
    qmi_hw->m[1].timing = psram_timing;
    __dsb();
    __isb();
    restore_interrupts(irq);
}

bool benchmem_clock_300(void) {
    if (clock_get_hz(clk_sys) != 150000000u) return false;
    vreg_set_voltage(VREG_VOLTAGE_1_20);
    busy_wait_us_32(1000);
    qmi_retime(psram_timing_for(300000000u));
    if (!set_sys_clock_khz(300000u, false)) return false;
    clock_configure(clk_peri, 0, CLOCKS_CLK_PERI_CTRL_AUXSRC_VALUE_CLK_SYS,
                    clock_get_hz(clk_sys), clock_get_hz(clk_sys));
    return true;
}

/* ---- The check (hardware-notes.md §2.4) -------------------------------- */

#define CHECK_RANDOM 65536u

static void round_trip(void) {
    xip_cache_clean_all();
    xip_cache_invalidate_all();
}

static void note(benchmem_check_t *r, uint32_t off, uint32_t got, uint32_t want) {
    r->words++;
    if (got != want) {
        if (r->bad++ == 0) {
            r->first_bad = off;
            r->got = got;
            r->want = want;
        }
    }
}

static uint32_t mix32(uint32_t x) {
    x ^= x >> 16; x *= 0x7FEB352Du;
    x ^= x >> 15; x *= 0x846CA68Bu;
    x ^= x >> 16;
    return x;
}

/* The k-th spread offset: one word in each 128-byte stretch of the 8 MB,
 * at a place in it the hash picks, so no two collide. */
static uint32_t spread(uint32_t k) {
    const uint32_t stretch = BENCHMEM_PSRAM_BYTES / CHECK_RANDOM;
    return k * stretch + (mix32(k) % (stretch / 4u)) * 4u;
}

bool benchmem_psram_check(benchmem_check_t *r) {
    volatile uint32_t *w = (volatile uint32_t *)BENCHMEM_PSRAM_BASE;
    *r = (benchmem_check_t){ 0 };
    uint64_t t0 = time_us_64();

    /* Every power-of-two offset, and 0: a chip smaller than it should be
     * or an address line that aliases shows here. */
    w[0] = 0xA5A50000u;
    for (uint32_t off = 4; off < BENCHMEM_PSRAM_BYTES; off <<= 1)
        w[off / 4u] = 0xA5A50000u ^ off;
    round_trip();
    note(r, 0, w[0], 0xA5A50000u);
    for (uint32_t off = 4; off < BENCHMEM_PSRAM_BYTES; off <<= 1)
        note(r, off, w[off / 4u], 0xA5A50000u ^ off);

    /* Spread words, then the same inverted. */
    for (uint32_t inv = 0; inv < 2u; inv++) {
        uint32_t x = inv ? 0xFFFFFFFFu : 0u;
        for (uint32_t k = 0; k < CHECK_RANDOM; k++)
            w[spread(k) / 4u] = mix32(k ^ 0x6809u) ^ x;
        round_trip();
        for (uint32_t k = 0; k < CHECK_RANDOM; k++)
            note(r, spread(k), w[spread(k) / 4u], mix32(k ^ 0x6809u) ^ x);
    }

    r->us = (uint32_t)(time_us_64() - t0);
    return r->bad == 0;
}

/* ---- Core 1 from flash ------------------------------------------------- */

extern char __flash_binary_end;

/* A word of every 32 bytes of the image, over and over: flash reads that
 * go through the XIP cache, as the presenter's code and constants do. */
static void core1_loop(void) {
    const volatile uint32_t *p = (const volatile uint32_t *)XIP_BASE;
    const volatile uint32_t *end = (const volatile uint32_t *)&__flash_binary_end;
    uint32_t sum = 0;
    for (;;) {
        for (const volatile uint32_t *q = p; q < end; q += 8) sum += *q;
        __asm volatile("" : : "r"(sum));
    }
}

void benchmem_core1_start(void) { multicore_launch_core1(core1_loop); }
