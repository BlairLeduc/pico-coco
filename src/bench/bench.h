/* bench.h — M2's workloads: the 6809 alone on a flat bus (design.md §7.5,
 * §17), adapted from pico-oric's bench.
 *
 * Portable, like src/core/: no SDK header and no allocation. The host test
 * (test/host/test_bench.c) and the bench firmware (src/port/bench_main.c)
 * build and run the same programs, so the cycle and instruction counts the
 * board reports are the ones the host checked.
 *
 *   basic  Color BASIC's character fetch, in the direct page where the ROM
 *          copies it, walking a line of sums, and a floating-point add on
 *          unpacked accumulators: a stand-in for the ROM's interpreter
 *          until M3 runs the real one. Written to its shape, not copied.
 *   mix    a long straight line of random documented instructions, every
 *          addressing mode among them and indexed postbytes drawn from
 *          all the documented ones, the oracle's mix: a control that is
 *          not BASIC-shaped. Its code
 *          pages send writes to the slow path, which drops them, so a
 *          random store cannot rewrite it.
 *   scatter the control that must show what memory costs: loads and
 *          stores at addresses from a 16-bit LFSR, over a 64 KB space
 *          whose 8 KB blocks (the GIME's page) 0-6 are remapped to
 *          pseudo-random blocks of a 512 KB region after every slice
 *          (pico-coco3 design.md §4; design.md §21.4). Block 7, the
 *          code's, stays where it is. Nothing the guest decides depends
 *          on what it reads, so its counts are the same whatever memory
 *          is behind it and however large: a region smaller than 512 KB
 *          is aliased, the 64 block numbers taken modulo its blocks.
 *
 * The CPU's own run loop is what is timed (mc6809_run), in slices of one
 * NTSC field, the shape the machine's loop will have (design.md §13.1).
 * Only the bus is flat: the bench supplies the slow path (coco.h).
 */
#ifndef PICO_COCO_BENCH_H
#define PICO_COCO_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "coco.h"

/* One NTSC field: 262 lines of 57 cycles (design.md §3.4, §18: medium).
 * The slice each mc6809_run call is given. */
#define BENCH_SLICE_CYCLES   (262u * 57u)

/* One timed run: 600 fields, ten seconds of an NTSC CoCo. */
#define BENCH_RUN_CYCLES     (600u * BENCH_SLICE_CYCLES)

/* The E clock the share of core 0 is projected at: the NTSC master
 * oscillator over 16, the SAM's rate 0 (design.md §8.2, §13.2). */
#define BENCH_GUEST_HZ       (14318180.0 / 16.0)

/* The basic program's results. Each statement of its line stores its sum
 * as a packed five-byte float at BENCH_BASIC_RESULT + 5n; each pass of the
 * line adds one to the 16-bit count at BENCH_BASIC_PASSES. */
#define BENCH_BASIC_RESULT   0x0900u
#define BENCH_BASIC_PASSES   0x0910u
#define BENCH_BASIC_STMTS    3u

/* The mix: this many random instructions, then a jump back. */
#define BENCH_MIX_INSNS      4000u

/* What one timed run (BENCH_RUN_CYCLES) of each workload counts, as
 * test_bench measured them on the host. The firmware compares its own
 * counts with these, and they must be equal: the same code ran. */
#define BENCH_BASIC_RUN_CYCLES   8960403u
#define BENCH_BASIC_RUN_INSNS    2118076u
#define BENCH_MIX_RUN_CYCLES     8960403u
#define BENCH_MIX_RUN_INSNS      1760687u
#define BENCH_SCATTER_RUN_CYCLES 8960403u
#define BENCH_SCATTER_RUN_INSNS  1970677u

/* scatter's region: 64 blocks of 8 KB, the 512 KB of a CoCo 3 or a MOOH. */
#define BENCH_BLOCK_SIZE         8192u
#define BENCH_REGION_BLOCKS      64u
#define BENCH_REGION_SIZE        (BENCH_REGION_BLOCKS * BENCH_BLOCK_SIZE)
#define BENCH_SEGMENTS           (COCO_ADDR_SPACE / BENCH_BLOCK_SIZE)

/* The machine's own RAM serves as the flat bus's (coco.h), unless
 * bench_place moves the 64 KB elsewhere. */
typedef struct {
    coco_t   m;
    uint8_t *mem;                       /* the 64 KB: m.ram or elsewhere */
    unsigned protect_lo, protect_hi;    /* pages whose writes are dropped */
    /* scatter's alone: NULL for the others. */
    uint8_t *region;
    uint32_t region_blocks;             /* a power of two, up to 64       */
    uint32_t remap_rng;
    uint8_t  map[BENCH_SEGMENTS];       /* each segment's block, 0-63     */
    uint32_t remaps;
} bench_t;

/* Clear the machine, assemble the basic program, and point the CPU at it.
 * Every page takes the fast path. */
void bench_basic_load(bench_t *b);

/* Clear the machine, generate the mix from its fixed seed, and point the
 * CPU at it. */
void bench_mix_load(bench_t *b);

/* Clear the machine, assemble scatter at $E000, fill the region, and map
 * segments 0-6 into it. `region_bytes` is a power of two from 8 KB to
 * BENCH_REGION_SIZE. */
void bench_scatter_load(bench_t *b, uint8_t *region, uint32_t region_bytes);

/* Move the guest's 64 KB to `mem` (copied, not cleared), and point the
 * page table at it; scatter's segments stay in its region. */
void bench_place(bench_t *b, uint8_t *mem);

/* Run in BENCH_SLICE_CYCLES slices, each slice's overshoot carried as debt
 * into the next, until at least `cycles` have passed; return the cycles
 * run. Scatter's segments are remapped after every slice. */
uint64_t bench_run(bench_t *b, uint64_t cycles);

#endif /* PICO_COCO_BENCH_H */
