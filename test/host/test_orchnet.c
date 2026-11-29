/* test_orchnet.c — an Orchestra-90's jacks' network (design.md §12.10,
 * §18; cart_net, pcm.h).
 *
 * The machine with an Orchestra-90 fitted and a ROM of the test's own
 * that only waits; the test writes the DACs at $FF7A and $FF7B through
 * the bus every 128 ticks, a sine on the left DAC and the right held,
 * and reads what the pcm makes, in stereo and in mono. The gain at each
 * frequency is the left ear's sine with the network against the same
 * run without it (pcm_t.net_on), so the box filter cancels; it is held
 * to the network's response worked from its parts by impedances
 * (Tandy's schematic E: the ladder's 10 kOhm, C11 0.1 uF, C12 0.047 uF,
 * R5 10 kOhm into a virtual ground), to 0.5 dB from 50 Hz to 3.5 kHz;
 * and 6,884 Hz, the player's sample rate, at least 15 dB under the
 * peak. The control, the run without the network, is flat and fails.
 * The right ear, its DAC held, hears none of the left's sine; the mono
 * hears it at half, filtered alike.
 *
 * After a restart the network starts at rest (pcm_restart): a 70 Hz sine,
 * then the DACs held where it stopped, the latches keeping them through
 * RESET, and the DC blocker off so that only the network moves the
 * ears; after a restored state, a power-on, or the network turned off and
 * on again, the next 2,000 samples are flat to 2 LSB. The control, the
 * same stop with no restart, rings: the network's tail is there to see.
 *
 * Planted one at a time (2026-11-28), each failed: the side's
 * correction given to the ears with the same sign (the right ear hears
 * the left); the beside not stamped in sound_stamp (nothing filtered);
 * a2 designed with its K^2 term's sign flipped; the network's output
 * taken without its Q8 rounding back (a gain error of 256). For the
 * restart (2026-11-28), each failed: no priming at a restart (the last
 * song's tail rang on, 6,552 LSB); the delays zeroed rather than primed
 * (a step from nothing to the held DACs' level, 14,105 LSB, worse); and
 * no priming when the network resumes after a time off.
 */

#include <complex.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "bus.h"
#include "coco.h"
#include "test_util.h"

/* glibc declares M_PI only outside strict ISO C, which the build asks for. */
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static coco_t  g_m;
static uint8_t rom[COCO_ROM_HALF];

#define STEP_TICKS 128u                  /* between DAC writes          */
#define AMP        100.0                 /* the sine, in DAC steps      */
#define MAX_PAIRS  (40000u)

static int16_t lr[2 * MAX_PAIRS];
static int16_t mono[MAX_PAIRS];

static void start(bool net) {
    coco_config_t cfg;
    coco_config_default(&cfg);
    cfg.cart = CART_ORCH90;
    coco_init(&g_m, &cfg);
    coco_load_rom(&g_m, 0xA000u, rom, sizeof rom);
    coco_power_on(&g_m);
    g_m.pcm.net_on = net;
}

/* The sine on the left DAC at f Hz, the right at 128, for `pairs`
 * samples after a second to settle; stereo into lr, then the same run
 * again in mono. Returns the samples. */
static size_t run(double f, bool net, bool stereo, size_t pairs) {
    start(net);
    double tick_s = 1.0 / COCO_TICK_HZ;
    uint64_t t = 0;
    size_t n = 0, skip = 36621u;   /* a second of samples */
    static int16_t buf[2 * 4096];
    while (n < pairs) {
        coco_run(&g_m, STEP_TICKS);
        t = coco_ticks(&g_m);
        double v = 128.0 + AMP * sin(2.0 * M_PI * f * (double)t * tick_s);
        bus_write(&g_m, 0xFF7Au, (uint8_t)lround(v));
        bus_write(&g_m, 0xFF7Bu, 128u);
        size_t k;
        if (stereo) {
            while ((k = coco_audio_drain_stereo(&g_m, buf, 4096)) > 0) {
                for (size_t i = 0; i < k && n < pairs; i++) {
                    if (skip) { skip--; continue; }
                    lr[2 * n] = buf[2 * i];
                    lr[2 * n + 1] = buf[2 * i + 1];
                    n++;
                }
            }
        } else {
            while ((k = coco_audio_drain(&g_m, buf, 4096)) > 0) {
                for (size_t i = 0; i < k && n < pairs; i++) {
                    if (skip) { skip--; continue; }
                    mono[n++] = buf[i];
                }
            }
        }
    }
    return n;
}

/* The amplitude of the sine at f in x[0], x[stride], ..., by
 * correlation, over whole periods as near as the samples allow. */
static double amp_at(const int16_t *x, size_t stride, size_t n, double f) {
    double fs = (double)COCO_AUDIO_RATE_NUM / COCO_AUDIO_RATE_DEN;
    size_t periods = (size_t)floor((double)n * f / fs);
    size_t use = periods ? (size_t)lround(periods * fs / f) : n;
    if (use > n) use = n;
    double re = 0, im = 0;
    for (size_t i = 0; i < use; i++) {
        double w = 2.0 * M_PI * f * (double)i / fs;
        re += x[i * stride] * cos(w);
        im += x[i * stride] * sin(w);
    }
    return 2.0 * sqrt(re * re + im * im) / (double)use;
}

/* The network from its parts, by impedances: the ladder, Rs, through
 * C11 into node A, which C12 and R5 hold to ground. */
static double part_gain(double f) {
    const double rs = 10e3, c11 = 0.1e-6, c12 = 0.047e-6, r5 = 10e3;
    double complex s = 2.0 * M_PI * f * I;
    double complex zin = rs + 1.0 / (s * c11);
    double complex za = 1.0 / (s * c12 + 1.0 / r5);
    return cabs(za / (zin + za));
}

static double part_peak(void) {
    double best = 0;
    for (double f = 20; f < 5000; f *= 1.002) {
        double g = part_gain(f);
        if (g > best) best = g;
    }
    return best;
}

/* The left ear's spread over n samples drained now, the sine stopped. */
static int spread_after(size_t n) {
    static int16_t buf[2 * 4096];
    int lo = 1 << 20, hi = -(1 << 20);
    size_t got = 0;
    while (got < n) {
        coco_run(&g_m, STEP_TICKS);
        /* Nothing moves the level, so nothing else brings the pcm up. */
        pcm_advance(&g_m.pcm, (uint32_t)coco_ticks(&g_m));
        size_t k;
        while ((k = coco_audio_drain_stereo(&g_m, buf, 4096)) > 0) {
            for (size_t i = 0; i < k && got < n; i++, got++) {
                if (buf[2 * i] < lo) lo = buf[2 * i];
                if (buf[2 * i] > hi) hi = buf[2 * i];
            }
        }
    }
    return hi - lo;
}

/* A 70 Hz sine on the left DAC for half a second, the DC blocker off,
 * then the DACs left as they are and what was made drained away. */
static void sine_then_hold(void) {
    start(true);
    g_m.pcm.dc_block = false;
    static int16_t buf[2 * 4096];
    uint64_t end = coco_ticks(&g_m) + COCO_TICK_HZ / 2u;
    while (coco_ticks(&g_m) < end) {
        coco_run(&g_m, STEP_TICKS);
        double v = 128.0 + AMP * sin(2.0 * M_PI * 70.0 * (double)coco_ticks(&g_m) / COCO_TICK_HZ);
        bus_write(&g_m, 0xFF7Au, (uint8_t)lround(v));
        bus_write(&g_m, 0xFF7Bu, 200u);
        while (coco_audio_drain_stereo(&g_m, buf, 4096) > 0) {
        }
    }
}

static int test_restart(void) {
    sine_then_hold();
    int tail = spread_after(2000);
    sine_then_hold();
    coco_restored(&g_m);
    int restored = spread_after(2000);
    sine_then_hold();
    coco_power_on(&g_m);
    g_m.pcm.dc_block = false;
    int powered = spread_after(2000);
    sine_then_hold();
    g_m.pcm.net_on = false;
    (void)spread_after(4000);
    g_m.pcm.net_on = true;
    int resumed = spread_after(2000);
    printf("restart: spread %d LSB after a restored state, %d after a power-on, %d with the "
           "network back on; the control, no restart, %d\n", restored, powered, resumed, tail);
    CHECK(restored <= 2, "after a restored state the network rang by %d", restored);
    CHECK(powered <= 2, "after a power-on the network rang by %d", powered);
    CHECK(resumed <= 2, "turned on again the network rang by %d", resumed);
    CHECK(tail > 100, "the control, no restart, moved by only %d: nothing to see", tail);
    return 0;
}

int main(void) {
    rom[0] = 0x20;                    /* $A000: BRA * */
    rom[1] = 0xFE;
    rom[COCO_ROM_HALF - 2] = 0xA0;    /* RESET at $BFFE, read at $FFFE */
    rom[COCO_ROM_HALF - 1] = 0x00;

    static const double fs_hz[] = { 50, 100, 200, 440, 700, 1000, 1500, 2000, 3000, 3500 };
    double peak = part_peak();
    bool all = true, flat = true;
    size_t pairs = 32768u;
    for (unsigned i = 0; i < sizeof fs_hz / sizeof fs_hz[0]; i++) {
        double f = fs_hz[i];
        run(f, false, true, pairs);
        double raw = amp_at(lr, 2, pairs, f);
        run(f, true, true, pairs);
        double got = amp_at(lr, 2, pairs, f) / raw;
        double right = amp_at(lr + 1, 2, pairs, f) / raw;
        double want = part_gain(f) / peak;
        double err = 20.0 * log10(got / want);
        printf("%6.0f Hz: %+6.2f dB, the parts give %+6.2f dB; the right ear %+.1f dB\n", f,
               20.0 * log10(got), 20.0 * log10(want), 20.0 * log10(right + 1e-9));
        CHECK(fabs(err) <= 0.5, "at %.0f Hz the network gives %.2f dB, its parts %.2f dB", f,
              20.0 * log10(got), 20.0 * log10(want));
        CHECK(right < 0.01, "at %.0f Hz the right ear hears the left DAC at %.1f dB", f,
              20.0 * log10(right));
        all &= fabs(err) <= 0.5;
        /* The control: without the network the ear is flat. */
        flat &= fabs(20.0 * log10(want)) <= 0.5;
    }
    CHECK(all && !flat, "the control, no network, met the parts' response");

    /* The images: 6,884 Hz, the player's rate, at least 15 dB down. */
    {
        double f = 6884.0;
        run(f, false, true, pairs);
        double raw = amp_at(lr, 2, pairs, f);
        run(f, true, true, pairs);
        double got = 20.0 * log10(amp_at(lr, 2, pairs, f) / raw);
        printf("%6.0f Hz: %+6.2f dB\n", f, got);
        CHECK(got <= -15.0, "the player's rate is only %.1f dB down", got);
    }

    /* The mono: half the left DAC's sine, filtered alike. */
    {
        double f = 1000.0;
        run(f, false, false, pairs);
        double raw = amp_at(mono, 1, pairs, f);
        run(f, true, false, pairs);
        double got = amp_at(mono, 1, pairs, f) / raw;
        double want = part_gain(f) / peak;
        printf("mono at %.0f Hz: %+.2f dB, the parts give %+.2f dB\n", f, 20.0 * log10(got),
               20.0 * log10(want));
        CHECK(fabs(20.0 * log10(got / want)) <= 0.5, "the mono at %.0f Hz is %.2f dB", f,
              20.0 * log10(got));
    }

    if (test_restart()) return 1;
    TEST_DONE();
}
