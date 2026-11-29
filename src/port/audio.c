/* audio.c — PWM slice, chained DMA, and the PCM queue (design.md §10;
 * EL §6.2), pico-oric's, renamed.
 *
 * Straight from hardware-notes.md §5.3-5.4: two DMA channels chained to
 * each other ping-pong a two-half ring, paced by the slice's wrap DREQ,
 * each writing the 32-bit left | right << 16 compare word. The ring is
 * power-of-two sized and aligned with the hardware read wrap, so a
 * refill held off by a flash erase replays the ring rather than playing
 * whatever follows it in SRAM (hardware-notes.md §7.2).
 *
 * The queue holds samples, not compare words: the refill turns each
 * frame into its two PWM periods through the noise shaper (pwmshape.h,
 * hardware-notes.md §5.12), which needs the periods written apart.
 */

#include "audio.h"

#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/gpio.h"
#include "hardware/irq.h"
#include "hardware/pwm.h"
#include "hardware/sync.h"
#include "hardware/timer.h"

#include "config.h"
#include "pwmshape.h"

#define AUDIO_PIN_L 26u   /* PWM5 A, hardware-notes.md §1.1 */
#define AUDIO_PIN_R 27u   /* PWM5 B */

/* The carrier is clk_sys / (PWM_DIV * (TOP + 1)): the divider follows the
 * host clock, so were the host at 300 MHz (deferred, design.md §20)
 * the carrier, the sample rate and the DMA's cadence would be 150 MHz's
 * exactly (design.md §10). */
#define PWM_DIV_HZ  150000000u
#define PWM_MID     ((COCO_PWM_TOP + 1u) / 2u)

#define RING_BYTES  (COCO_DMA_RING_SLOTS * sizeof(uint32_t))
#define RING_BITS   11u
_Static_assert(RING_BYTES == (1u << RING_BITS), "the ring must be 2^RING_BITS bytes");

/* Power of two, so the indices can run free and wrap by mask. */
_Static_assert((COCO_PCM_QUEUE_LEN & (COCO_PCM_QUEUE_LEN - 1u)) == 0,
               "the PCM queue must be a power of two");

/* Aligned to its own size: channel_config_set_ring wraps the low
 * RING_BITS of the read address, so anything less and the wrap lands
 * outside the buffer. */
static uint32_t s_ring[COCO_DMA_RING_SLOTS] __attribute__((aligned(RING_BYTES)));

/* Samples, volume applied, as pwmshape_pack makes them; 0 is silence.
 * Written by thread context, read by the IRQ, both on core 0. */
static uint32_t s_queue[COCO_PCM_QUEUE_LEN];
static volatile uint32_t s_head;          /* thread only */
static volatile uint32_t s_tail;          /* IRQ only    */
static volatile bool     s_started;

static volatile uint32_t s_underruns, s_late, s_consumed, s_low_water;

/* The gap's report (audio.h). */
static volatile uint32_t s_at, s_at_since, s_pushed_us;
static bool s_in_gap;
static audio_gap_t s_gap;
static volatile bool s_gap_ready;
static audio_gap_t s_gap_done;

static int s_ch[2];
static uint32_t s_rate_num, s_rate_den;
static unsigned s_volume = 256u;
static bool s_muted;
static pwmshape_t s_shape;   /* the IRQ's only */

/* A compare word at the mid-point, for the ring before the IRQ runs. */
#define SILENCE (PWM_MID | (PWM_MID << 16))

/* One half, from the queue. After an underrun the queue simply carries
 * on from wherever the producer has got to — the missing samples are
 * counted, not replayed (EL §6.3). */
static void __not_in_flash_func(fill_half)(uint32_t *dst) {
    uint32_t tail = s_tail;
    uint32_t head = s_head;
    uint32_t under = 0;
    for (unsigned i = 0; i < COCO_DMA_FRAMES_PER_HALF; i++) {
        uint32_t w = 0;
        if (s_started) {
            if (tail != head) w = s_queue[tail++ & (COCO_PCM_QUEUE_LEN - 1u)];
            else under++;
        }
        /* Oversample 2: each frame occupies two slots (EL §6.2), shaped
         * one at a time (pwmshape.h). */
        dst[2u * i] = pwmshape_word(&s_shape, w);
        dst[2u * i + 1u] = pwmshape_word(&s_shape, w);
    }
    __compiler_memory_barrier();
    s_tail = tail;
    if (s_started) {
        s_consumed += COCO_DMA_FRAMES_PER_HALF;
        s_underruns += under;
        uint32_t now = time_us_32();
        if (under) {
            if (!s_in_gap) {
                s_in_gap = true;
                s_gap.start_us = now;
                s_gap.samples = 0;
                s_gap.at = s_at;
                s_gap.at_us = now - s_at_since;
                s_gap.push_us = now - s_pushed_us;
            }
            s_gap.samples += under;
        } else if (s_in_gap) {
            s_in_gap = false;
            s_gap_done = s_gap;
            s_gap_ready = true;
        }
        uint32_t level = head - tail;
        if (level < s_low_water) s_low_water = level;
    }
}

static void __not_in_flash_func(refill)(unsigned which) {
    int ch = s_ch[which], other = s_ch[which ^ 1u];
    uint32_t *half = &s_ring[which * COCO_DMA_SLOTS_PER_HALF];

    /* This channel finished and chained to the other. If it is running
     * again already, the other half has drained too and chained back
     * here before this IRQ was serviced: the deadline was missed. The
     * channel is live — un-re-armed, it is replaying the other half, and
     * the ring wrap keeps it inside the buffer — so it is left alone
     * until its next completion re-arms it. Nothing is taken off the
     * queue either: that completion refills this half, so samples put
     * here now would be overwritten before they played. Left queued,
     * they are only late.
     *
     * Missed by both completions, the other channel can be the one
     * replaying, through the wrap, inside this half: writing it would
     * tear what it is playing. So this half is written only when no
     * running channel's read address is in it. An address at the half's
     * very start counts as in it, which is conservative: skipping only
     * ever costs a replay. In time, the other channel is in its own
     * half, and this never trips. */
    uintptr_t off = (uintptr_t)dma_hw->ch[other].read_addr - (uintptr_t)half;
    if (dma_channel_is_busy(ch) ||
        (dma_channel_is_busy(other) && off < COCO_DMA_SLOTS_PER_HALF * sizeof(uint32_t))) {
        s_late++;
        return;
    }
    fill_half(half);
    /* A trigger carries the read address on from where the last run
     * ended, so it must be set back to this half; the count reloads from
     * the last value written, set here too (hardware-notes.md §5.3). */
    dma_channel_set_read_addr(ch, half, false);
    dma_channel_set_trans_count(ch, COCO_DMA_SLOTS_PER_HALF, false);
}

static void __not_in_flash_func(audio_irq)(void) {
    for (unsigned which = 0; which < 2u; which++) {
        uint32_t bit = 1u << s_ch[which];
        if (dma_hw->ints0 & bit) {
            dma_hw->ints0 = bit;
            refill(which);
        }
    }
}

void audio_init(void) {
    gpio_set_function(AUDIO_PIN_L, GPIO_FUNC_PWM);
    gpio_set_function(AUDIO_PIN_R, GPIO_FUNC_PWM);
    /* Both pins are one slice — ask, do not hard-code
     * (hardware-notes.md §5.1). */
    unsigned slice = pwm_gpio_to_slice_num(AUDIO_PIN_L);

    uint32_t div = clock_get_hz(clk_sys) / PWM_DIV_HZ;
    if (div < 1u) div = 1u;
    pwm_config pc = pwm_get_default_config();
    pwm_config_set_clkdiv_int(&pc, div);
    pwm_config_set_wrap(&pc, COCO_PWM_TOP);
    pwm_init(slice, &pc, false);
    pwm_set_both_levels(slice, PWM_MID, PWM_MID);

    /* The cadence as a fraction, never the truncated 36,621 (design.md §10). */
    s_rate_num = clock_get_hz(clk_sys);
    s_rate_den = div * (COCO_PWM_TOP + 1u) * COCO_PWM_OVERSAMPLE;

    for (unsigned i = 0; i < COCO_DMA_RING_SLOTS; i++) s_ring[i] = SILENCE;
    s_head = s_tail = 0;
    s_started = false;
    s_low_water = COCO_PCM_QUEUE_LEN;

    s_ch[0] = dma_claim_unused_channel(true);
    s_ch[1] = dma_claim_unused_channel(true);
    for (unsigned which = 0; which < 2u; which++) {
        dma_channel_config c = dma_channel_get_default_config(s_ch[which]);
        channel_config_set_transfer_data_size(&c, DMA_SIZE_32);
        channel_config_set_read_increment(&c, true);
        channel_config_set_write_increment(&c, false);
        channel_config_set_dreq(&c, pwm_get_dreq(slice));
        channel_config_set_ring(&c, false, RING_BITS);
        channel_config_set_chain_to(&c, s_ch[which ^ 1u]);
        dma_channel_configure(s_ch[which], &c,
                              &pwm_hw->slice[slice].cc,
                              &s_ring[which * COCO_DMA_SLOTS_PER_HALF],
                              COCO_DMA_SLOTS_PER_HALF, false);
        dma_channel_set_irq0_enabled(s_ch[which], true);
    }

    /* Above the default 0x80, so a refill preempts a 4-5 ms southbridge
     * transaction or anything else at default priority
     * (hardware-notes.md §5.4). */
    irq_set_exclusive_handler(DMA_IRQ_0, audio_irq);
    irq_set_priority(DMA_IRQ_0, 0x40);
    irq_set_enabled(DMA_IRQ_0, true);

    pwm_set_enabled(slice, true);
    dma_channel_start(s_ch[0]);
}

void audio_rate(uint32_t *rate_num, uint32_t *rate_den) {
    *rate_num = s_rate_num;
    *rate_den = s_rate_den;
}

void audio_set_volume(unsigned volume) {
    s_volume = volume > 256u ? 256u : volume;
}

void audio_set_muted(bool muted) {
    s_muted = muted;
}

/* A mono sample as the queue holds it: ±32,768 at full volume is
 * ±1,024 codes about the mid-point, in 1/32 codes (pwmshape.h),
 * duplicated to both ears (hardware-notes.md §5.1). */
static inline uint32_t queued_word(int16_t s) {
    if (s_muted) return 0;
    int32_t v = pwmshape_in(s, s_volume);
    return pwmshape_pack(v, v);
}

/* Left on GP26, channel A, the low half; right on GP27, B, the high. */
static inline uint32_t queued_pair(int16_t l, int16_t r) {
    if (s_muted) return 0;
    return pwmshape_pack(pwmshape_in(l, s_volume), pwmshape_in(r, s_volume));
}

void audio_push(const int16_t *pcm, size_t n) {
    uint32_t head = s_head;
    for (size_t i = 0; i < n; i++) {
        /* Full: wait for the next refill. This is the throttle (EL §6.3).
         * The DMA IRQ is on this core, so it is also what wakes us. */
        while (head - s_tail >= COCO_PCM_QUEUE_LEN) __wfi();
        s_queue[head & (COCO_PCM_QUEUE_LEN - 1u)] = queued_word(pcm[i]);
        __compiler_memory_barrier();
        s_head = ++head;
        if (!s_started && head - s_tail >= COCO_PCM_QUEUE_START) s_started = true;
    }
    s_pushed_us = time_us_32();
}

void audio_push_stereo(const int16_t *lr, size_t n) {
    uint32_t head = s_head;
    for (size_t i = 0; i < n; i++) {
        /* Full: wait for the next refill. This is the throttle (EL §6.3).
         * The DMA IRQ is on this core, so it is also what wakes us. */
        while (head - s_tail >= COCO_PCM_QUEUE_LEN) __wfi();
        s_queue[head & (COCO_PCM_QUEUE_LEN - 1u)] = queued_pair(lr[2 * i], lr[2 * i + 1]);
        __compiler_memory_barrier();
        s_head = ++head;
        if (!s_started && head - s_tail >= COCO_PCM_QUEUE_START) s_started = true;
    }
    s_pushed_us = time_us_32();
}

void audio_at(uint32_t at) {
    s_at_since = time_us_32();
    s_at = at;
}

bool audio_gap(audio_gap_t *g) {
    if (!s_gap_ready) return false;
    uint32_t irq = save_and_disable_interrupts();
    *g = s_gap_done;
    s_gap_ready = false;
    restore_interrupts(irq);
    return true;
}

size_t audio_room(void) {
    return COCO_PCM_QUEUE_LEN - (size_t)(s_head - s_tail);
}

void audio_stats(audio_stats_t *st, bool reset_low_water) {
    /* The refill IRQ writes all of these; masked for these few loads, a
     * minimum it records cannot fall between the read and the reset. */
    uint32_t irq = save_and_disable_interrupts();
    st->underrun_samples = s_underruns;
    st->late_refills = s_late;
    st->consumed = s_consumed;
    st->level = s_head - s_tail;
    st->low_water = s_low_water;
    st->started = s_started;
    if (reset_low_water) s_low_water = st->level;
    restore_interrupts(irq);
}
