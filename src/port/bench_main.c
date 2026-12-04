/* bench_main.c — M2's firmware: the 6809 alone on the board, timed
 * (design.md §7.5, §17), adapted from pico-oric's; since the PSRAM bench
 * (pico-coco3 design.md §4, design.md §21.4), each workload is run with
 * the guest's memory in SRAM and then in PSRAM, pass after pass.
 *
 * No LCD, keyboard or audio. Core 1 is idle, or with
 * PICO_COCO_BENCH_CORE1 reads the image's flash through the XIP cache in
 * a loop, as the presenter contends for it (HW §9.8). Each workload in
 * src/bench/ is loaded afresh and run for BENCH_RUN_CYCLES, ten seconds
 * of an NTSC CoCo, with nothing printed while the clock runs. Each run
 * reports host cycles per guest instruction, mean guest cycles per
 * instruction, and the share of core 0 the guest would take at that rate
 * at the CoCo's 0.895 MHz and the CoCo 3's 1.79 MHz, against the gate's
 * 60 % (design.md §7.5). The cycle and instruction counts must equal
 * test_bench's on the host, which bench.h records: the same code ran.
 *
 * In PSRAM, the 64 KB is copied to the start of the PSRAM's cached window
 * and the page table pointed at it; scatter's region is the 512 KB after
 * it. In SRAM, scatter's region is 128 KB aliased (bench.h): SRAM has no
 * cache for a footprint to miss, and no room for 512 KB.
 *
 * Host cycles are microseconds times clk_sys: 150 MHz, or 300 MHz with
 * PICO_COCO_BENCH_MHZ=300 (benchmem.h), as the banner reports.
 */
#include <stdbool.h>
#include <stdio.h>

#include "hardware/clocks.h"
#include "hardware/structs/qmi.h"
#include "hardware/xip_cache.h"
#include "pico/stdlib.h"

#include "bench.h"
#include "benchmem.h"
#include "board.h"
#include "pico_coco_version.h"

#ifndef PICO_COCO_BENCH_MHZ
#define PICO_COCO_BENCH_MHZ 150
#endif
#ifndef PICO_COCO_BENCH_CORE1
#define PICO_COCO_BENCH_CORE1 0
#endif

/* The CoCo 3's fast rate: the master oscillator over 8. */
#define BENCH_GUEST_HZ_FAST  (14318180.0 / 8.0)

#define SRAM_REGION (BENCH_REGION_SIZE / 4u)

static board_info_t g_board;
static bench_t      g_bench;
static uint8_t      g_sram_region[SRAM_REGION];
static bool         g_psram_ok;

typedef enum { W_BASIC, W_MIX, W_SCATTER, W_COUNT } workload_t;

static const char *const k_name[W_COUNT] = { "basic", "mix", "scatter" };
static const uint32_t k_cycles[W_COUNT] = {
    BENCH_BASIC_RUN_CYCLES, BENCH_MIX_RUN_CYCLES, BENCH_SCATTER_RUN_CYCLES };
static const uint32_t k_insns[W_COUNT] = {
    BENCH_BASIC_RUN_INSNS, BENCH_MIX_RUN_INSNS, BENCH_SCATTER_RUN_INSNS };

static void load(workload_t w, bool psram) {
    switch (w) {
    case W_BASIC: bench_basic_load(&g_bench); break;
    case W_MIX:   bench_mix_load(&g_bench); break;
    default:
        if (psram)
            bench_scatter_load(&g_bench, BENCHMEM_PSRAM_BASE + COCO_ADDR_SPACE,
                               BENCH_REGION_SIZE);
        else
            bench_scatter_load(&g_bench, g_sram_region, SRAM_REGION);
        break;
    }
    if (psram) bench_place(&g_bench, BENCHMEM_PSRAM_BASE);
    /* Every run starts with nothing of the PSRAM's in the cache and
     * nothing waiting to be written to it. */
    xip_cache_clean_all();
    xip_cache_invalidate_all();
}

static void run(workload_t w, bool psram, unsigned pass) {
    load(w, psram);
    uint64_t t0 = time_us_64();
    uint64_t c = bench_run(&g_bench, BENCH_RUN_CYCLES);
    uint64_t us = time_us_64() - t0;

    uint64_t insns = g_bench.m.cpu.instructions;
    double host = (double)us * clock_get_hz(clk_sys) / 1e6;
    double busy = (double)us / 1e6;
    bool same = c == k_cycles[w] && insns == k_insns[w] &&
                g_bench.m.cpu.undoc_count == 0;
    printf("bench %-7s %-5s pass %u: %llu cyc %llu insn %llu us | %.1f host cyc/insn "
           "%.3f cyc/insn | core 0 %.1f %% at %.4f MHz, %.1f %% at %.4f MHz | %s host\n",
           k_name[w], psram ? "PSRAM" : "SRAM", pass, (unsigned long long)c,
           (unsigned long long)insns, (unsigned long long)us, host / (double)insns,
           (double)c / (double)insns,
           100.0 * busy / ((double)c / BENCH_GUEST_HZ), BENCH_GUEST_HZ / 1e6,
           100.0 * busy / ((double)c / BENCH_GUEST_HZ_FAST), BENCH_GUEST_HZ_FAST / 1e6,
           same ? "=" : "NOT =");
}

static void timing_line(const char *what, uint32_t t, bool m1) {
    unsigned div = (t & QMI_M0_TIMING_CLKDIV_BITS) >> QMI_M0_TIMING_CLKDIV_LSB;
    unsigned rx = (t & QMI_M0_TIMING_RXDELAY_BITS) >> QMI_M0_TIMING_RXDELAY_LSB;
    printf("  %-12s : QMI clkdiv %u rxdelay %u (%lu kHz)", what, div, rx,
           (unsigned long)(div ? clock_get_hz(clk_sys) / div / 1000u : 0u));
    if (m1)
        printf(" max_select %lu min_deselect %lu cooldown %lu pagebreak %lu",
               (unsigned long)((t & QMI_M1_TIMING_MAX_SELECT_BITS) >> QMI_M1_TIMING_MAX_SELECT_LSB),
               (unsigned long)((t & QMI_M1_TIMING_MIN_DESELECT_BITS) >> QMI_M1_TIMING_MIN_DESELECT_LSB),
               (unsigned long)((t & QMI_M1_TIMING_COOLDOWN_BITS) >> QMI_M1_TIMING_COOLDOWN_LSB),
               (unsigned long)((t & QMI_M1_TIMING_PAGEBREAK_BITS) >> QMI_M1_TIMING_PAGEBREAK_LSB));
    printf("\n");
}

int main(void) {
    bool clocks_ok = board_init_clocks();
    /* At 150 MHz, before the clock moves: the chip's id read resets the
     * flash's timing (hardware-notes.md §3). */
    size_t psram_size = benchmem_psram_init();
    bool fast_ok = true;
#if PICO_COCO_BENCH_MHZ == 300
    fast_ok = clocks_ok && benchmem_clock_300();
#endif
    stdio_init_all();
    board_temp_init();
    board_identify(&g_board);

    board_log_banner(&g_board);
    printf("  firmware     : %s (PSRAM bench)\n", PICO_COCO_VERSION);
    printf("  SRAM tier    : %d\n", PICO_COCO_RAM_TIER);
    printf("  indexed      : %s\n", PICO_COCO_IDX_OUTLINE ? "out of line" : "inlined");
    printf("  bench clock  : %d MHz asked\n", PICO_COCO_BENCH_MHZ);
    printf("  core 1       : %s\n", PICO_COCO_BENCH_CORE1 ? "reading flash through the XIP cache"
                                                          : "idle");
    printf("  compiler     : gcc %s\n", __VERSION__);
    if (!clocks_ok || !fast_ok || clock_get_hz(clk_sys) != PICO_COCO_BENCH_MHZ * 1000000u)
        printf("  WARNING: clk_sys is not at %d MHz; the numbers below are not the bench's\n",
               PICO_COCO_BENCH_MHZ);

    printf("  psram        : %u KB by its id on GPIO %u\n", (unsigned)(psram_size / 1024u),
           BENCHMEM_PSRAM_GPIO);
    timing_line("psram", benchmem_psram_timing(), true);
    if (psram_size >= COCO_ADDR_SPACE + BENCH_REGION_SIZE) {
        benchmem_check_t chk;
        g_psram_ok = benchmem_psram_check(&chk);
        printf("  psram check  : %s, %lu words, %lu bad, %lu us",
               g_psram_ok ? "passed" : "FAILED", (unsigned long)chk.words,
               (unsigned long)chk.bad, (unsigned long)chk.us);
        if (!g_psram_ok)
            printf(", first at +0x%06lX: 0x%08lX for 0x%08lX", (unsigned long)chk.first_bad,
                   (unsigned long)chk.got, (unsigned long)chk.want);
        printf("\n");
    }
    if (!g_psram_ok)
        printf("  WARNING: no PSRAM that passed; the PSRAM runs are refused\n");

#if PICO_COCO_BENCH_CORE1
    benchmem_core1_start();
#endif

    /* No deadline: a blocking printf between runs costs nothing that is
     * timed (hardware-notes.md §2.7). */
    for (unsigned pass = 1;; pass++) {
        for (unsigned w = 0; w < W_COUNT; w++) {
            run((workload_t)w, false, pass);
            if (g_psram_ok) run((workload_t)w, true, pass);
        }
        printf("bench die %d C\n", board_temp_c());
    }
}
