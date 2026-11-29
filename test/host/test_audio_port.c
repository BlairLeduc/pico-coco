/* test_audio_port.c — the port's audio path, heard (design.md §10),
 * from pico-oric's.
 *
 * pico-logo's lesson: a test of what the guest asked for is not a test of
 * what the speaker plays. This compiles src/port/audio.c itself on the
 * host, against sdk_sim/'s stand-ins for the SDK, whose DMA reads the
 * ring as the hardware does and hands every word to a sink. A square
 * wave, a level stepped every 7,102 ticks as the DAC is, makes a tone
 * through the core's pcm; the field loop's audio_push queues it,
 * blocking while the queue is full; and the sink must then hold those
 * samples, each over two PWM periods, in order, at the square's pitch.
 * The periods are noise-shaped (pwmshape.h, which test_pwmshape holds
 * on its own), so a frame is not one word: its two periods must average
 * to the sample's code within 2 codes, each within 4, and silence is
 * within 4 codes of the mid-point (shaped and dithered, it wanders
 * there, mostly within one).
 *
 * Then the paths that only fail on the device: the queue running dry
 * (underrun samples, silence, and on again with nothing replayed), the
 * IRQ held off past a refill's deadline (late refills, then playback
 * carrying on), mute, which must keep consuming, and the volume.
 *
 * Planted in audio.c one at a time (2026-11-28), each failed: a frame's
 * second period a copy of its first, unshaped; the mute ignored; the
 * volume ignored.
 */

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "audio.h"
#include "pcm.h"
#include "pwmshape.h"
#include "sdk_sim.h"
#include "test_util.h"

#define MID      ((COCO_PWM_TOP + 1u) / 2u)
#define SILENCE  (MID | (MID << 16))
#define SINK_MAX 400000u

static uint32_t sink[SINK_MAX];
static pcm_t    out;
static uint64_t now;

/* The square: half a period in ticks, 14,318,180 / 14,204 = 1,008.039 Hz. */
#define TONE_HALF 7102u
#define TONE_HZ   (14318180.0 / (2.0 * TONE_HALF))
static uint64_t next_edge;
static uint32_t tone_level;

/* An ear's code about the mid-point in a compare word. */
static int ear(uint32_t w, int right) {
    return (int)((right ? w >> 16 : w) & 0xFFFFu) - (int)MID;
}

/* Within 4 codes of the mid-point in both ears. */
static bool near_silent(uint32_t w) {
    return abs(ear(w, 0)) <= 4 && abs(ear(w, 1)) <= 4;
}

/* Whether the frame at sink[at], sink[at + 1] plays sample s at the
 * volume: ±32,768 at full volume is ±1,024 codes, the same for both
 * ears (audio.h). */
static bool frame_is(size_t at, int16_t s, unsigned volume) {
    double want = pwmshape_in(s, volume) / 32.0;
    if (want > (double)(MID - 1u)) want = MID - 1u;
    for (int r = 0; r < 2; r++) {
        int a = ear(sink[at], r), b = ear(sink[at + 1u], r);
        if (fabs((a + b) / 2.0 - want) > 2.0 || fabs(a - want) > 4.0 || fabs(b - want) > 4.0)
            return false;
    }
    return true;
}

/* Whether the sink's last `w` frames are some `w` pushed samples in a
 * row: the frames are found by their alignment, on either slot. */
static bool tail_is_pushed(const int16_t *p, size_t np, unsigned volume) {
    const size_t w = 64u;
    for (size_t slot = 2u; slot <= 3u; slot++) {
        size_t end = g_sim.sink_len - slot;   /* the last frame's first slot */
        for (size_t j = w; j <= np; j++) {
            bool all = true;
            for (size_t f = 0; f < w && all; f++)
                all = frame_is(end - 2u * f, p[j - 1u - f], volume);
            if (all) return true;
        }
    }
    return false;
}

/* One NTSC field of the square's samples, 238,944 ticks, pushed as core
 * 0 pushes them. */
static int16_t pcm[COCO_AUDIO_BUF_LEN];
static int16_t pushed[SINK_MAX / 2];
static size_t n_pushed;

static void field(void) {
    now += 238944u;
    for (; next_edge <= now; next_edge += TONE_HALF) {
        tone_level ^= 1u;
        pcm_set_level(&out, (uint32_t)next_edge, tone_level);
    }
    pcm_advance(&out, (uint32_t)now);
    size_t n = pcm_drain(&out, pcm, COCO_AUDIO_BUF_LEN);
    memcpy(pushed + n_pushed, pcm, n * sizeof pcm[0]);
    n_pushed += n;
    audio_push(pcm, n);
}

/* Rising crossings of the mid-point in the left channel's words. */
static double sink_hz(size_t from, size_t to) {
    double rate = 150000000.0 / ((COCO_PWM_TOP + 1u) * COCO_PWM_OVERSAMPLE);
    long first = -1, last = -1;
    unsigned n = 0;
    for (size_t i = from + 2u; i < to; i += 2u) {
        bool lo = (sink[i - 2] & 0xFFFFu) < MID, hi = (sink[i] & 0xFFFFu) >= MID;
        if (lo && hi) {
            if (first < 0) first = (long)i;
            last = (long)i;
            n++;
        }
    }
    if (n < 2) return 0;
    /* Two slots a frame. */
    return (n - 1) / ((double)(last - first) / 2.0) * rate;
}

int main(void) {
    g_sim.sink = sink;
    g_sim.sink_max = SINK_MAX;
    /* A wait for room lasts until the next refill (audio.h). */
    g_sim.wfi_words = COCO_DMA_SLOTS_PER_HALF;

    audio_init();
    uint32_t rate_num, rate_den;
    audio_rate(&rate_num, &rate_den);
    CHECK(rate_num == 150000000u && rate_den == 4096u, "the rate is %u/%u", rate_num, rate_den);

    /* Before anything is queued the ring plays silence, and nothing is
     * an underrun: playback has not started. */
    sim_play(4u * COCO_DMA_SLOTS_PER_HALF);
    audio_stats_t st;
    audio_stats(&st, true);
    bool quiet = true;
    for (size_t i = 0; i < g_sim.sink_len; i++) quiet &= near_silent(sink[i]);
    CHECK(quiet, "the ring before playback is not silence");
    CHECK(!st.started && st.underrun_samples == 0, "an underrun before playback started");
    size_t lead = g_sim.sink_len;

    /* ---- a tone, through the queue and the ring ----------------------- */
    pcm_init(&out, 0, 1, COCO_TICK_HZ, rate_num, rate_den);
    next_edge = TONE_HALF;
    for (int f = 0; f < 100; f++) field();
    audio_stats(&st, false);
    CHECK(st.started, "playback never started");
    CHECK(st.underrun_samples == 0 && st.late_refills == 0,
          "a steady producer underran %u, late %u", st.underrun_samples, st.late_refills);
    CHECK(st.level >= COCO_PCM_QUEUE_LEN - COCO_DMA_FRAMES_PER_HALF,
          "pacing on the queue keeps it full: %u", st.level);

    /* After the lead-in silence, every frame is the next pushed sample,
     * both ears alike, none skipped or repeated. The first loud sample
     * and the first loud word line the two up, to within a few: the
     * pair whose next 200 frames all agree. */
    size_t at0 = lead;
    while (at0 < g_sim.sink_len && abs(ear(sink[at0], 0)) <= 8) at0++;
    size_t k0 = 0;
    while (k0 < n_pushed && abs(pwmshape_in(pushed[k0], 256)) <= 8 * 32) k0++;
    size_t at = 0, k = 0;
    bool lined = false;
    for (int da = -8; da <= 8 && !lined; da++) {
        for (int dk = -4; dk <= 4 && !lined; dk++) {
            if ((long)at0 + da < (long)lead || (long)k0 + dk < 0) continue;
            at = at0 + (size_t)(long)da;
            k = k0 + (size_t)(long)dk;
            lined = true;
            for (size_t f = 0; f < 200u && lined; f++) lined = frame_is(at + 2u * f, pushed[k + f], 256);
        }
    }
    CHECK(lined, "the first pushed samples are nowhere in the ring");
    size_t played = 0, wrong = 0;
    for (; at + 1u < g_sim.sink_len && k < n_pushed; at += 2u, k++, played++)
        if (!frame_is(at, pushed[k], 256)) wrong++;
    printf("tone: %zu samples played as pushed, %zu wrong, queue %u\n", played, wrong, st.level);
    CHECK(played > 50000u && wrong == 0, "%zu of %zu frames are not the samples pushed", wrong,
          played);
    /* The control: one sample out of step, and the comparison sees it. */
    {
        size_t a = at - 2u * played, off = 0;
        for (size_t j = 0; j + 1u < played; j++)
            if (!frame_is(a + 2u * j, pushed[k - played + j + 1u], 256)) off++;
        CHECK(off > played / 10u, "a sample out of step matched %zu of %zu", played - off, played);
    }
    double hz = sink_hz(lead, g_sim.sink_len);
    printf("tone: %.3f Hz in the ring, %.3f computed\n", hz, TONE_HZ);
    CHECK(fabs(hz / TONE_HZ - 1) < 2e-4, "the ring's pitch is %.3f Hz", hz);

    /* The periods are shaped one at a time: the error, averaged over
     * 256 periods (a low-pass, its first null at 286 Hz), is a third of
     * rounding's at most, the shaped error's sum telescoping where
     * rounding's only averages. The control is rounding itself, from
     * the same samples: both slots of a frame alike fail (planted). */
    {
        size_t a = at - 2u * played, base = k - played;
        double shaped = 0, rounded = 0;
        unsigned n = 0;
        for (size_t f = 0; f + 128u <= played; f += 128u, n++) {
            double es = 0, er = 0;
            for (size_t j = 0; j < 128u; j++) {
                double want = pwmshape_in(pushed[base + f + j], 256) / 32.0;
                double r = floor(want + 0.5);
                es += ear(sink[a + 2u * (f + j)], 0) + ear(sink[a + 2u * (f + j) + 1u], 0) - 2 * want;
                er += 2 * (r - want);
            }
            shaped += fabs(es) / 256.0;
            rounded += fabs(er) / 256.0;
        }
        printf("shaping: the error over 256 periods %.4f codes shaped, %.4f rounded\n", shaped / n,
               rounded / n);
        CHECK(shaped < rounded / 3.0, "the ring's error is not shaped: %.4f against rounding's %.4f",
              shaped / n, rounded / n);
    }

    /* ---- the queue runs dry ----------------------------------------- */
    {
        audio_stats(&st, false);
        uint32_t under0 = st.underrun_samples, consumed0 = st.consumed;
        size_t from = g_sim.sink_len;
        /* What is queued plays out, then the ring pads with silence. */
        sim_play(2u * (COCO_PCM_QUEUE_LEN + 4u * COCO_DMA_FRAMES_PER_HALF));
        audio_stats(&st, false);
        uint32_t under = st.underrun_samples - under0;
        CHECK(under >= 3u * COCO_DMA_FRAMES_PER_HALF, "a dry queue counted %u underrun samples",
              under);
        CHECK(st.consumed - consumed0 == (g_sim.sink_len - from) / 2u,
              "consumed %u, played %zu: an underrun still consumes", st.consumed - consumed0,
              (g_sim.sink_len - from) / 2u);
        CHECK(near_silent(sink[g_sim.sink_len - 1]), "a dry queue does not play silence");
        /* Then on again: the new samples, not the old ones replayed. */
        n_pushed = 0;
        for (int f = 0; f < 10; f++) field();
        CHECK(tail_is_pushed(pushed, n_pushed, 256),
              "after an underrun the ring does not play the new samples");
    }

    /* ---- the IRQ held off past a refill's deadline (EL §6.4) ---------- */
    {
        for (int f = 0; f < 10; f++) field();
        audio_stats(&st, false);
        uint32_t late0 = st.late_refills, under0 = st.underrun_samples;
        uint32_t irqs0 = g_sim.irqs;
        g_sim.irq_masked = true;
        /* Two halves and a bit: both channels finish before the IRQ. */
        sim_play(2u * COCO_DMA_SLOTS_PER_HALF + 10u);
        sim_unmask();
        for (int f = 0; f < 20; f++) field();
        audio_stats(&st, false);
        uint32_t late = st.late_refills - late0;
        /* A refill a half, and no more: the twenty fields' own. */
        uint32_t halves = (uint32_t)(20u * 611u / COCO_DMA_FRAMES_PER_HALF) + 2u;
        printf("late: %u late refills, %u IRQs, %u underrun samples after one held IRQ\n", late,
               g_sim.irqs - irqs0, st.underrun_samples - under0);
        CHECK(late >= 1u && late <= 4u, "a held IRQ counted %u late refills", late);
        CHECK(g_sim.irqs - irqs0 <= halves + 4u, "the IRQ stormed: %u for %u halves",
              g_sim.irqs - irqs0, halves);
        /* Playback carries on: the last frames are the pushed ones. */
        CHECK(tail_is_pushed(pushed, n_pushed, 256),
              "after a late refill the ring does not play the pushed samples");
    }

    /* ---- mute keeps consuming; the volume scales ---------------------- */
    {
        audio_set_muted(true);
        audio_stats(&st, false);
        uint32_t consumed0 = st.consumed, under0 = st.underrun_samples;
        size_t from = g_sim.sink_len;
        for (int f = 0; f < 20; f++) field();
        audio_stats(&st, false);
        bool silent = true;
        /* After what was queued and in the ring before the mute, which
         * was converted when it was pushed. */
        size_t after = from + 2u * COCO_PCM_QUEUE_LEN + COCO_DMA_RING_SLOTS;
        for (size_t i = after; i < g_sim.sink_len; i++) silent &= near_silent(sink[i]);
        CHECK(silent, "muted, the ring is not silent");
        CHECK(st.consumed - consumed0 > 10000u && st.underrun_samples == under0,
              "muted, %u consumed and %u underrun", st.consumed - consumed0,
              st.underrun_samples - under0);
        audio_set_muted(false);

        audio_set_volume(128);
        n_pushed = 0;
        for (int f = 0; f < 20; f++) field();
        CHECK(tail_is_pushed(pushed, n_pushed, 128),
              "at half volume the ring does not hold the scaled samples");
        /* The control: the same samples are not what full volume plays. */
        CHECK(!tail_is_pushed(pushed, n_pushed, 256), "half volume played as full");
    }

    TEST_DONE();
}
