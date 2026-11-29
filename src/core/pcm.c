/* pcm.c — a level in ticks to PCM (scope in pcm.h). */

#include "pcm.h"

#include <string.h>

#include "hot.h"

/* The network's design is the same sums on every machine, so that the
 * host's samples and the board's agree (design.md §15.5): no fused
 * multiply-adds. Clang fuses by default; the RP2350's doubles are
 * libgcc's, which never do. */
#if defined(__clang__)
#pragma STDC FP_CONTRACT OFF
#endif

/* The DC blocker's pole, Q15: 0.995, a corner near 29 Hz at 36.6 kHz,
 * below anything the PicoCalc's speaker reproduces (EL §6.1). */
#define PCM_HP_R 32604

/* The scale's fraction bits (pcm_set_rate). */
#define PCM_SCALE_BITS 48u

static void net_design(pcm_t *p);

static uint64_t gcd64(uint64_t a, uint64_t b) {
    while (b) {
        uint64_t t = a % b;
        a = b;
        b = t;
    }
    return a;
}

void pcm_init(pcm_t *p, uint32_t now, uint32_t level_max, uint32_t tick_hz,
              uint32_t rate_num, uint32_t rate_den) {
    memset(p, 0, sizeof(*p));
    p->dc_block = true;
    p->net_on = true;
    drivesnd_init(&p->drive);
    pcm_set_rate(p, now, level_max, tick_hz, rate_num, rate_den);
}

void pcm_set_rate(pcm_t *p, uint32_t now, uint32_t level_max, uint32_t tick_hz,
                  uint32_t rate_num, uint32_t rate_den) {
    if (rate_num == 0 || rate_den == 0 || tick_hz == 0) {
        rate_num = COCO_AUDIO_RATE_NUM;
        rate_den = COCO_AUDIO_RATE_DEN;
        tick_hz  = COCO_TICK_HZ;
    }
    if (level_max == 0) level_max = 1;

    /* Ticks per sample = tick_hz / (rate_num / rate_den), reduced. At
     * 14,318,180 Hz and 150 MHz / 4,096 that is 91,636,352/234,375
     * exactly (design.md §10). */
    uint64_t num = (uint64_t)tick_hz * rate_den;
    uint64_t den = rate_num;
    uint64_t g = gcd64(num, den);
    num /= g;
    den /= g;
    /* A clock with no common factor could leave the fraction too wide
     * for the 32-bit units below; coarsen it rather than overflow. No
     * clk_sys this build uses gets here. */
    while (num > 0x7FFFFFFFu || den > 0x7FFFFFFFu) {
        num >>= 1;
        den >>= 1;
    }
    if (den == 0) den = 1;
    if (num == 0) num = 1;

    p->num = (uint32_t)num;
    p->den = (uint32_t)den;
    p->q   = (uint32_t)(num / den);
    p->r   = (uint32_t)(num % den);
    p->level_max = level_max;
    /* In Q48, not pico-oric's Q32: a sample here is ~391 ticks of
     * 234,375 units each, so `whole` is ~2^42 and a Q32 scale would be
     * ~26, its rounding a gain error of tens of LSBs. acc never exceeds
     * whole, so acc x scale stays under FULL_SCALE x 2^48 < 2^63. */
    uint64_t whole = num * level_max;
    p->scale = (((uint64_t)PCM_FULL_SCALE << PCM_SCALE_BITS) + whole / 2u) / whole;
    p->tick_hz = tick_hz;
    if (p->net_set) net_design(p);
    pcm_restart(p, now);
}

/* The bilinear transform of n1 s / (d2 s^2 + d1 s + d0) at fs, s = K (1 - z^-1) / (1 + z^-1), K = 2 fs,
 * without prewarping: the network's corners, under 1 kHz, sit far below
 * the sample rate. Scaled by d1 / n1 to a peak gain of 1. */
static void net_design(pcm_t *p) {
    double fs = (double)p->tick_hz * (double)p->den / (double)p->num;
    double k = 2.0 * fs;
    double a0 = p->net_d2 * k * k + p->net_d1 * k + p->net_d0;
    double b0 = p->net_d1 * k / a0;   /* n1 K / a0, times d1 / n1 */
    double a1 = (2.0 * p->net_d0 - 2.0 * p->net_d2 * k * k) / a0;
    double a2 = (p->net_d2 * k * k - p->net_d1 * k + p->net_d0) / a0;
    double q = (double)(1u << 30);
    p->net_b0 = (int32_t)(b0 * q + (b0 < 0 ? -0.5 : 0.5));
    p->net_a1 = (int32_t)(a1 * q + (a1 < 0 ? -0.5 : 0.5));
    p->net_a2 = (int32_t)(a2 * q + (a2 < 0 ? -0.5 : 0.5));
}

void pcm_set_net(pcm_t *p, double n1, double d2, double d1, double d0) {
    (void)n1;   /* the peak's gain, n1 / d1, is scaled out */
    p->net_n1 = n1;
    p->net_d2 = d2;
    p->net_d1 = d1;
    p->net_d0 = d0;
    p->net_set = true;
    net_design(p);
}

void pcm_restart(pcm_t *p, uint32_t now) {
    p->start = now;
    p->start_frac = 0;
    p->pos = 0;
    p->acc = 0;
    p->side_acc = 0;
    p->beside_acc = 0;
    /* The network's memory belongs to the time before: its slowest pole,
     * near 70 Hz, would ring the last song out after a power-on or a
     * restored state. Nor is it zeroed: the DACs keep their latches
     * through RESET, so from zero it would see a step to their level.
     * The next sample starts it at rest on its own input instead, which,
     * the network passing no DC, is silence. The DC blocker keeps its
     * state, so the change makes no step there (pcm.h). */
    p->net_prime = true;
}

static inline int16_t clamp16(int32_t y) {
    return (int16_t)(y > INT16_MAX ? INT16_MAX : y < INT16_MIN ? INT16_MIN : y);
}

/* The DC blocker: y[n] = x[n] - x[n-1] + R y[n-1], with y carried in Q8
 * so the truncation does not leave a standing offset. */
static inline int32_t block(int32_t x, int32_t *hx, int32_t *hy) {
    *hy = (x - *hx) * 256 + (int32_t)(((int64_t)*hy * PCM_HP_R) >> 15);
    *hx = x;
    return *hy / 256;
}

/* An ear, the mono's units and the side's together, as a sample:
 * rounded once at the scale. acc x scale reaches 2^63 at full scale and
 * |side_acc x scale| 2^62, so each is halved before the sum, a bit of
 * the scale's 48 lost, and the sum, signed, stays inside int64. */
static inline int32_t ear(const pcm_t *p, uint64_t acc, int64_t side_acc) {
    int64_t v = (int64_t)((acc * p->scale) >> 1) + ((side_acc * (int64_t)p->scale) >> 1);
    return (int32_t)((v + (1ll << (PCM_SCALE_BITS - 2u))) >> (PCM_SCALE_BITS - 1u));
}

/* One sample through a copy of the network: DF1, b1 = 0 and b2 = -b0,
 * the output carried in Q8 so its truncation leaves no standing offset,
 * as the DC blocker's. Returns the sample. */
static inline int32_t net(const pcm_t *p, int32_t x, int32_t *x1, int32_t *x2, int32_t *y1,
                          int32_t *y2) {
    int64_t v = (int64_t)p->net_b0 * ((int64_t)(x - *x2) * 256) - (int64_t)p->net_a1 * *y1 -
                (int64_t)p->net_a2 * *y2;
    int32_t y = (int32_t)((v + (1ll << 29)) >> 30);
    *x2 = *x1;
    *x1 = x;
    *y2 = *y1;
    *y1 = y;
    return (y + 128) >> 8;
}

/* A signed level's units over a sample, as a sample, rounded. */
static inline int32_t signed_sample(const pcm_t *p, int64_t a) {
    int64_t v = (a < 0 ? -(int64_t)((uint64_t)(-a) * p->scale) : (int64_t)((uint64_t)a * p->scale));
    return (int32_t)((v + (1ll << (PCM_SCALE_BITS - 1u))) >> PCM_SCALE_BITS);
}

static void COCO_HOT1(emit)(pcm_t *p, uint64_t acc, int64_t side_acc, uint64_t beside_acc) {
    int32_t x = (int32_t)((acc * p->scale + (1ull << (PCM_SCALE_BITS - 1u))) >> PCM_SCALE_BITS);
    /* The cartridge's sound through its jacks' network (pcm.h): the
     * filtered beside in place of the beside, and in each ear the
     * filtered side in place of the side. */
    int32_t dm = 0, ds = 0;
    if (p->beside_on && p->net_on && p->net_set) {
        int32_t b = signed_sample(p, (int64_t)beside_acc);
        int32_t sd = p->side_on ? signed_sample(p, side_acc) : 0;
        if (p->net_prime) {
            p->nb_x1 = p->nb_x2 = b;
            p->ns_x1 = p->ns_x2 = sd;
            p->nb_y1 = p->nb_y2 = p->ns_y1 = p->ns_y2 = 0;
            p->net_prime = false;
        }
        dm = net(p, b, &p->nb_x1, &p->nb_x2, &p->nb_y1, &p->nb_y2) - b;
        if (p->side_on) {
            ds = net(p, sd, &p->ns_x1, &p->ns_x2, &p->ns_y1, &p->ns_y2) - sd;
        }
        x += dm;
    } else {
        /* Off, or nothing beside the bus yet: when it runs again it
         * starts at rest, as after a restart. */
        p->net_prime = true;
    }
    int32_t y = p->dc_block ? block(x, &p->hp_x, &p->hp_y) : x;
    int32_t drive = drivesnd_sounding(&p->drive) ? drivesnd_next(&p->drive, p->start) : 0;
    int32_t l = y + drive, r = l;
    if (p->side_on) {
        int32_t xl = ear(p, acc, side_acc) + dm + ds, xr = ear(p, acc, -side_acc) + dm - ds;
        if (p->dc_block) {
            xl = block(xl, &p->hl_x, &p->hl_y);
            xr = block(xr, &p->hr_x, &p->hr_y);
        }
        l = xl + drive;
        r = xr + drive;
    }
    if (p->count < COCO_AUDIO_BUF_LEN) {
        p->buf[p->count] = clamp16(y + drive);
        p->left[p->count] = clamp16(l);
        p->right[p->count++] = clamp16(r);
    } else {
        p->overflow++;
    }
}

void COCO_HOT1(pcm_advance)(pcm_t *p, uint32_t now) {
    /* num is zero only before pcm_init, which would never leave the loop
     * below. The difference is taken in 32 bits so that the tick
     * counter's wrap cancels; a caller that goes backwards gets nothing. */
    int32_t ahead = (int32_t)(now - p->start);
    if (p->num == 0 || ahead <= 0) return;

    /* Units from the start of the current sample to `now`. */
    uint64_t t = (uint64_t)(uint32_t)ahead * p->den;
    if (t < p->start_frac) return;
    t -= p->start_frac;

    while (t >= p->num) {
        emit(p, p->acc + (uint64_t)p->level * (p->num - p->pos),
             p->side_acc + (int64_t)p->side * (p->num - p->pos),
             p->beside_acc + (uint64_t)(uint32_t)p->beside * (p->num - p->pos));

        t -= p->num;
        p->start += p->q;
        p->start_frac += p->r;
        if (p->start_frac >= p->den) {
            p->start_frac -= p->den;
            p->start++;
        }
        p->pos = 0;
        p->acc = 0;
        p->side_acc = 0;
        p->beside_acc = 0;
    }

    if (t > p->pos) {
        p->acc += (uint64_t)p->level * ((uint32_t)t - p->pos);
        p->side_acc += (int64_t)p->side * ((uint32_t)t - p->pos);
        p->beside_acc += (uint64_t)(uint32_t)p->beside * ((uint32_t)t - p->pos);
        p->pos = (uint32_t)t;
    }
}

/* n samples gone from the front of both buffers. */
static void drop(pcm_t *p, size_t n) {
    p->count -= (uint32_t)n;
    if (!p->count) return;
    memmove(p->buf, p->buf + n, p->count * sizeof(p->buf[0]));
    memmove(p->left, p->left + n, p->count * sizeof(p->left[0]));
    memmove(p->right, p->right + n, p->count * sizeof(p->right[0]));
}

size_t pcm_drain(pcm_t *p, int16_t *dst, size_t max) {
    size_t n = p->count < max ? p->count : max;
    memcpy(dst, p->buf, n * sizeof(p->buf[0]));
    drop(p, n);
    return n;
}

size_t pcm_drain_stereo(pcm_t *p, int16_t *dst, size_t max) {
    size_t n = p->count < max ? p->count : max;
    for (size_t i = 0; i < n; i++) {
        dst[2 * i] = p->left[i];
        dst[2 * i + 1] = p->right[i];
    }
    drop(p, n);
    return n;
}
