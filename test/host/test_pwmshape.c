/* test_pwmshape.c — the PWM noise shaper (pwmshape.h; design.md §10,
 * hardware-notes.md §5.12).
 *
 * Run at the carrier, 150 MHz / 2,048 = 73,242 periods a second, each
 * criterion with a control that must fail it:
 *
 *   - the input's scaling: the floor of s x volume / 256, at the ends;
 *   - every compare value inside the slice's 0..2,047;
 *   - a held fraction of a code comes out as its mean, where rounding
 *     alone (the control) loses it;
 *   - two tones, the error below 4 kHz at least 18 dB under rounding's
 *     and below it from 4 to 10 kHz; first-order shaping (the control)
 *     misses the 18 dB;
 *   - silence after a signal, over 30 signals: no tone below 16 kHz
 *     louder than -22 dB (codes squared, one bin), where the shaper
 *     without its dither (the control) leaves one;
 *   - a clipped square wave, then the tones: the noise comes back to
 *     the clean run's within 3 dB.
 *
 * Planted one at a time (2026-11-28), each failed: the error's clamp
 * removed (the range and the clipped run: the loop winds up); the
 * dither dropped (the idle tone); the second-order term dropped,
 * leaving first-order shaping (the tones below 4 kHz); the error's sign
 * flipped, and both ears run on the left's state (the mean and the
 * tones). The rounding's half-code offset dropped passed, and is no
 * bug: the loop carries the bias and its zero at DC cancels it.
 */

#include <complex.h>
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#include "pwmshape.h"
#include "test_util.h"

/* glibc declares M_PI only outside strict ISO C, which the build asks for. */
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define RATE  (150000000.0 / 2048.0)   /* PWM periods a second */
#define N     8192                     /* FFT length            */

static void fft(double complex *a, int n) {
    for (int i = 1, j = 0; i < n; i++) {
        int b = n >> 1;
        for (; j & b; b >>= 1) j ^= b;
        j |= b;
        if (i < j) { double complex t = a[i]; a[i] = a[j]; a[j] = t; }
    }
    for (int len = 2; len <= n; len <<= 1) {
        double complex w = cexp(-2.0 * M_PI * I / len);
        for (int i = 0; i < n; i += len) {
            double complex u = 1;
            for (int k = 0; k < len / 2; k++) {
                double complex x = a[i + k], y = a[i + k + len / 2] * u;
                a[i + k] = x + y;
                a[i + k + len / 2] = x - y;
                u *= w;
            }
        }
    }
}

/* The power spectrum of e[0..N), Hann-windowed, one-sided, each bin in
 * codes squared a period: p[k] for k in 1..N/2-1. */
static double s_p[N / 2];
static void spectrum(const double *e) {
    static double complex x[N];
    for (int i = 0; i < N; i++) x[i] = e[i] * (0.5 - 0.5 * cos(2.0 * M_PI * i / N));
    fft(x, N);
    for (int k = 1; k < N / 2; k++)
        s_p[k] = 2.0 * creal(x[k] * conj(x[k])) / ((double)N * N * 0.375);
}

static double band_db(double lo, double hi) {
    double s = 0;
    for (int k = 1; k < N / 2; k++) {
        double f = k * RATE / N;
        if (f >= lo && f < hi) s += s_p[k];
    }
    return 10.0 * log10(s + 1e-30);
}

static double peak_db(double hi) {
    double best = 0;
    for (int k = 1; k < N / 2 && k * RATE / N < hi; k++)
        if (s_p[k] > best) best = s_p[k];
    return 10.0 * log10(best + 1e-30);
}

/* The quantisers compared: the shaper; rounding alone; first-order
 * error feedback, the shaper's loop with one term. */
enum { Q_SHAPED, Q_ROUND, Q_FIRST };

typedef struct {
    pwmshape_t s;
    int32_t    e1;     /* Q_FIRST's error */
} quant_t;

static int32_t quant(quant_t *q, int how, int32_t x) {
    if (how == Q_SHAPED) {
        uint32_t w = pwmshape_word(&q->s, pwmshape_pack(x, x));
        return (int32_t)(w & 0xFFFFu) - PWMSHAPE_HALF;
    }
    if (how == Q_ROUND) return ((x + 16 + (1 << 17)) >> 5) - (1 << 12);
    int32_t t = x - q->e1;
    int32_t c = ((t + 16 + (1 << 17)) >> 5) - (1 << 12);
    q->e1 = c * 32 - t;
    return c;
}

/* The two tones, in 1/32 codes, at period i. */
static int32_t tones(long i, double a1, double f1, double a2, double f2) {
    return (int32_t)lround(32.0 * (a1 * sin(2.0 * M_PI * f1 * i / RATE) +
                                   a2 * sin(2.0 * M_PI * f2 * i / RATE)));
}

static double s_e[N];

/* The error of `how` on the tones, N periods after `warm`, into s_p. */
static void tone_error(int how, quant_t *q, long warm) {
    for (long i = 0; i < warm + N; i++) {
        int32_t x = tones(i, 300, 440, 40, 1234);
        int32_t c = quant(q, how, x);
        if (i >= warm) s_e[i - warm] = c - x / 32.0;
    }
    spectrum(s_e);
}

static int test_input(void) {
    CHECK(pwmshape_in(-32768, 256) == -32768, "-32768 at full volume is not -32768");
    CHECK(pwmshape_in(32767, 256) == 32767, "32767 at full volume is not 32767");
    CHECK(pwmshape_in(-1, 256) == -1, "-1 at full volume is not -1");
    CHECK(pwmshape_in(1, 128) == 0 && pwmshape_in(-1, 128) == -1, "half volume does not floor");
    CHECK(pwmshape_in(-32768, 0) == 0 && pwmshape_in(32767, 0) == 0, "volume 0 is not silence");
    CHECK(pwmshape_in(-32768, 128) == -16384, "-32768 at half volume is not -16384");
    return 0;
}

static int test_range(void) {
    pwmshape_t s = { { 0, 0 }, { 0, 0 }, 1u };
    uint32_t r = 7u;
    bool inside = true;
    for (long i = 0; i < 200000; i++) {
        r = r * 1103515245u + 12345u;
        int32_t l = (i & 1024) ? (int16_t)(r >> 16) : ((r >> 20) & 1) ? 32767 : -32768;
        int32_t rt = (i & 2048) ? -l - 1 : l;
        uint32_t w = pwmshape_word(&s, pwmshape_pack(l, rt));
        inside &= (w & 0xFFFFu) <= COCO_PWM_TOP && (w >> 16) <= COCO_PWM_TOP;
        inside &= abs(s.l.e1) <= PWMSHAPE_E_MAX && abs(s.r.e1) <= PWMSHAPE_E_MAX;
    }
    CHECK(inside, "a compare value or an error left its range");
    return 0;
}

static int test_mean(void) {
    static const int32_t xs[] = { 7, -7, 16, 100 * 32 + 5, -500 * 32 - 17, 1022 * 32 + 9 };
    bool shaped_ok = true, round_ok = true;
    for (unsigned j = 0; j < sizeof xs / sizeof xs[0]; j++) {
        for (int how = Q_SHAPED; how <= Q_ROUND; how++) {
            quant_t q = { { { 0, 0 }, { 0, 0 }, 3u }, 0 };
            double sum = 0;
            for (int i = 0; i < N; i++) sum += quant(&q, how, xs[j]) * 32.0;
            bool ok = fabs(sum / N - xs[j]) <= 0.25;
            if (how == Q_SHAPED) {
                CHECK(ok, "a held %d/32 code came out at a mean of %.2f/32", (int)xs[j], sum / N);
                shaped_ok &= ok;
            } else {
                round_ok &= ok;
            }
        }
    }
    CHECK(shaped_ok && !round_ok, "the control, rounding alone, kept every held fraction");
    return 0;
}

static int test_tones(void) {
    quant_t q = { { { 0, 0 }, { 0, 0 }, 5u }, 0 };
    tone_error(Q_SHAPED, &q, 2000);
    double s4 = band_db(20, 4000), s10 = band_db(4000, 10000);
    quant_t r = { { { 0, 0 }, { 0, 0 }, 5u }, 0 };
    tone_error(Q_ROUND, &r, 2000);
    double r4 = band_db(20, 4000), r10 = band_db(4000, 10000);
    quant_t f = { { { 0, 0 }, { 0, 0 }, 5u }, 0 };
    tone_error(Q_FIRST, &f, 2000);
    double f4 = band_db(20, 4000);
    printf("tones: error below 4 kHz %.1f dB shaped, %.1f rounded, %.1f first-order; "
           "4-10 kHz %.1f shaped, %.1f rounded\n", s4, r4, f4, s10, r10);
    CHECK(s4 <= r4 - 18.0, "below 4 kHz the shaper is only %.1f dB under rounding", r4 - s4);
    CHECK(s10 < r10, "from 4 to 10 kHz the shaper is louder than rounding");
    CHECK(f4 > r4 - 18.0, "the control, first-order shaping, met the 18 dB");
    return 0;
}

/* Silence after `trial`'s signal: the loudest bin below 16 kHz, with
 * the dither or without. */
static double idle_peak(int trial, bool dither) {
    srand((unsigned)trial + 1u);
    double f1 = 200 + rand() % 3000, f2 = 100 + rand() % 5000;
    double a1 = rand() % 900, a2 = rand() % 200;
    long len = 1000 + rand() % 3000;
    pwmshape_t s = { { 0, 0 }, { 0, 0 }, 12345u + (uint32_t)trial };
    for (long i = 0; i < len + N; i++) {
        int32_t x = i < len ? tones(i, a1, f1, a2, f2) : 0;
        int32_t c;
        if (dither) {
            c = (int32_t)(pwmshape_word(&s, pwmshape_pack(x, x)) & 0xFFFFu) - PWMSHAPE_HALF;
        } else {
            c = pwmshape_step(&s.l, x, 0);
        }
        if (i >= len) s_e[i - len] = c;
    }
    spectrum(s_e);
    return peak_db(16000);
}

static int test_idle(void) {
    double worst = -300, worst_plain = -300;
    for (int t = 0; t < 30; t++) {
        double p = idle_peak(t, true), q = idle_peak(t, false);
        if (p > worst) worst = p;
        if (q > worst_plain) worst_plain = q;
    }
    printf("idle: the loudest bin below 16 kHz %.1f dB dithered, %.1f without\n", worst, worst_plain);
    CHECK(worst < -22.0, "silence after a signal left a tone at %.1f dB", worst);
    CHECK(worst_plain >= -22.0, "the control, no dither, left no tone");
    return 0;
}

static int test_clip(void) {
    quant_t clean = { { { 0, 0 }, { 0, 0 }, 9u }, 0 };
    tone_error(Q_SHAPED, &clean, 4200);
    double want = band_db(20, 4000);
    quant_t q = { { { 0, 0 }, { 0, 0 }, 9u }, 0 };
    for (long i = 0; i < 4000; i++) {
        int32_t x = (i / 366) & 1 ? 32767 : -32768;
        (void)quant(&q, Q_SHAPED, x);
    }
    tone_error(Q_SHAPED, &q, 200);
    double got = band_db(20, 4000);
    printf("clip: the tones' error below 4 kHz %.1f dB after a clipped run, %.1f clean\n", got, want);
    CHECK(fabs(got - want) <= 3.0, "after a clipped run the noise is %.1f dB, clean %.1f", got, want);
    return 0;
}

int main(void) {
    if (test_input() || test_range() || test_mean() || test_tones() || test_idle() || test_clip())
        return 1;
    TEST_DONE();
}
