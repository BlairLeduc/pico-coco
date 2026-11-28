/* pwmshape.h — a sample to the PWM slice's 11-bit compare value,
 * noise-shaped (design.md §10; hardware-notes.md §5.12).
 *
 * The port's refill (audio.c) is the only user; it lives here, pure
 * arithmetic with no SDK, so that the host can test it (test_pwmshape).
 *
 * A sample comes in as a signed level in 1/32 of a PWM code, the
 * volume already applied (pwmshape_in), and leaves as a compare value
 * about the slice's mid-point. Rounding it to the code alone leaves an
 * error of up to half a code that follows the signal, which the
 * Orchestra-90's smooth 8-bit output made audible as static
 * (2026-11-28). Here the error is fed back through (1 - z^-1)^2, a
 * second-order shaper run at the carrier, each sample's two PWM periods
 * written differently: the error leaves the audible band for the
 * 20-36 kHz the RC filter takes out. A rectangular dither of half a
 * code before the rounding keeps the loop from settling into an idle
 * tone once the input stops moving. The error fed back is clamped, so
 * that a clipped run cannot wind the loop up.
 */
#ifndef PICO_COCO_PWMSHAPE_H
#define PICO_COCO_PWMSHAPE_H

#include <stdint.h>

#include "config.h"

#define PWMSHAPE_FRAC   5                         /* bits below a code   */
#define PWMSHAPE_HALF   ((int32_t)(COCO_PWM_TOP + 1u) / 2)   /* the mid-point */
#define PWMSHAPE_E_MAX  64                        /* |error| fed back, in 1/32 codes */

_Static_assert(COCO_PWM_TOP == 2047u, "a sample's 16 bits are 11 bits of code and 5 below");

#if defined(__GNUC__)
#define PWMSHAPE_INLINE static inline __attribute__((always_inline))
#else
#define PWMSHAPE_INLINE static inline
#endif

typedef struct {
    int32_t e1, e2;      /* the last two errors, in 1/32 codes          */
} pwmshape_ear_t;

typedef struct {
    pwmshape_ear_t l, r;
    uint32_t       seed; /* the dither's generator                      */
} pwmshape_t;

/* A signed 16-bit sample at volume 0..256 as the shaper's input: the
 * floor of s x volume / 256, so ±32,768 at full volume is ±1,024 codes.
 * Written without a right shift of a negative number. */
PWMSHAPE_INLINE int32_t pwmshape_in(int32_t s, uint32_t volume) {
    return ((s * (int32_t)volume + (1 << 23)) >> 8) - (1 << 15);
}

/* One PWM period of one ear: the code about the mid-point, -1,024 to
 * 1,023, for input x and dither d (-16 to 15). */
PWMSHAPE_INLINE int32_t pwmshape_step(pwmshape_ear_t *e, int32_t x, int32_t d) {
    int32_t t = x - 2 * e->e1 + e->e2;
    /* Rounded to the nearest code; the offset keeps the shift's operand
     * positive (|t| stays under 2^16). */
    int32_t q = ((t + d + (1 << (PWMSHAPE_FRAC - 1)) + (1 << 17)) >> PWMSHAPE_FRAC) -
                (1 << (17 - PWMSHAPE_FRAC));
    if (q < -PWMSHAPE_HALF) q = -PWMSHAPE_HALF;
    else if (q > PWMSHAPE_HALF - 1) q = PWMSHAPE_HALF - 1;
    int32_t err = q * (1 << PWMSHAPE_FRAC) - t;
    if (err > PWMSHAPE_E_MAX) err = PWMSHAPE_E_MAX;
    else if (err < -PWMSHAPE_E_MAX) err = -PWMSHAPE_E_MAX;
    e->e2 = e->e1;
    e->e1 = err;
    return q;
}

/* One PWM period of both ears from a queued word, left in the low half
 * and right in the high, each an input as pwmshape_in gives: the
 * compare word, left | right << 16 (hardware-notes.md §5.1). */
PWMSHAPE_INLINE uint32_t pwmshape_word(pwmshape_t *s, uint32_t in) {
    s->seed = s->seed * 1664525u + 1013904223u;
    int32_t dl = (int32_t)(s->seed >> 27) - 16;
    int32_t dr = (int32_t)((s->seed >> 22) & 31u) - 16;
    int32_t l = pwmshape_step(&s->l, (int16_t)(in & 0xFFFFu), dl);
    int32_t r = pwmshape_step(&s->r, (int16_t)(in >> 16), dr);
    return (uint32_t)(PWMSHAPE_HALF + l) | (uint32_t)(PWMSHAPE_HALF + r) << 16;
}

/* An input pair as the queue holds it. */
PWMSHAPE_INLINE uint32_t pwmshape_pack(int32_t l, int32_t r) {
    return ((uint32_t)l & 0xFFFFu) | ((uint32_t)r & 0xFFFFu) << 16;
}

#endif /* PICO_COCO_PWMSHAPE_H */
