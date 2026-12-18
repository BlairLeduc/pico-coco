/* kbd.c — southbridge key events to core 0 (design.md §11.1). */

#include "kbd.h"

#include <string.h>

#include "hardware/sync.h"

#include "config.h"
#include "southbridge.h"

#define SB_FIFO_DEPTH 31u   /* hardware-notes.md §6.1 */
#define PKB2_FIFO_READS 3u  /* a poll a field: no more than 15 ms of it    */
#define PKB2_SYNC_POLLS 15u /* with a direction down, the bitmap at 4 Hz   */
#define KBD_SNAPSHOT 0x80u /* Ring tag outside the FIFO's states 1..3. */

/* Power of two, so the indices can run free and wrap by mask. */
#define RING COCO_KEY_RING
_Static_assert(RING >= COCO_KEY_EVENT_QUEUE && (RING & (RING - 1u)) == 0,
               "the ring must hold a full queue and be a power of two");

static uint16_t          s_ring[RING];
static volatile uint32_t s_head;       /* written by core 1 only */
static volatile uint32_t s_tail;       /* written by core 0 only */
static volatile uint32_t s_overflows;
/* Core 1 only. The directions (direction_bit) whose press has been read
 * and whose release has not; the polls until the bitmap is read while one
 * is; and an event known to be lost. */
static bool     s_pkb2;
static uint8_t  s_down;
static unsigned s_sync_in;
static bool     s_lost;

bool kbd_probe_pkb2(uint8_t version) {
    uint8_t sig[4];
    /* Stock images can terminate an unknown reply after just two bytes. */
    s_pkb2 = version == 0x20 &&
             sb_read_bytes(SB_REG_SIG, sig, sizeof sig) == SB_OK &&
             memcmp(sig, "PKB2", sizeof sig) == 0;
    return s_pkb2;
}

bool kbd_has_pkb2(void) { return s_pkb2; }

/* The bit of keymatrix_sync_directions's sample a key is, or 0. */
static uint8_t direction_bit(uint8_t code) {
    switch (code) {
    case PICOCALC_KEY_SHIFT_L:   return 0x01u;
    case PICOCALC_KEY_SHIFT_R:   return 0x02u;
    case PICOCALC_KEY_RIGHT:     return 0x04u;
    case PICOCALC_KEY_PAGE_UP:
    case PICOCALC_KEY_UP:        return 0x08u;
    case PICOCALC_KEY_PAGE_DOWN:
    case PICOCALC_KEY_DOWN:      return 0x10u;
    case PICOCALC_KEY_LEFT:      return 0x20u;
    default:                     return 0;
    }
}

static bool push(uint8_t state, uint8_t code) {
    uint32_t head = s_head;
    if (head - s_tail >= RING) return false;
    s_ring[head % RING] = (uint16_t)(state << 8 | code);
    __dmb();                    /* the entry lands before the index moves */
    s_head = head + 1u;
    return true;
}

static unsigned poll_fifo(unsigned limit, bool physical, bool *empty) {
    unsigned n = 0;
    *empty = false;
    for (; n < limit; n++) {
        uint8_t r[2];
        if (sb_read(SB_REG_FIF, r) != SB_OK) {
            /* Selecting the register took the event off the FIFO, so a
             * read that fails may have lost one (hardware-notes.md §6.4). */
            s_lost = true;
            break;
        }
        if (r[0] == 0 && r[1] == 0) {
            *empty = true;
            break;
        }
        if (r[0] < KEY_EV_PRESSED || r[0] > KEY_EV_RELEASED) continue;
        /* In the guest, Shift is its own switch. Preserve the cooked codes
         * in menus, where Page Up/Down are separate commands. */
        if (physical && r[1] == PICOCALC_KEY_PAGE_UP) r[1] = PICOCALC_KEY_UP;
        if (physical && r[1] == PICOCALC_KEY_PAGE_DOWN) r[1] = PICOCALC_KEY_DOWN;
        uint8_t bit = direction_bit(r[1]);
        if (r[0] == KEY_EV_RELEASED) s_down &= (uint8_t)~bit;
        else                         s_down |= bit;
        if (!push(r[0], r[1])) {
            s_overflows++;
            s_lost = true;
        }
    }
    return n;
}

unsigned kbd_poll(void) {
    bool empty;
    return poll_fifo(SB_FIFO_DEPTH, false, &empty);
}

unsigned kbd_poll_guest(void) {
    if (!s_pkb2) return kbd_poll();

    bool empty;
    unsigned n = poll_fifo(PKB2_FIFO_READS, true, &empty);
    /* The FIFO delivers every key, Shift with an arrow included, and an
     * empty read of it is under 5 ms of the bus; the bitmap is 13 ms more.
     * So the bitmap is read only to put right an event that was lost: at
     * once if one is known to be, and now and then while a direction is
     * down, which a lost release would hold for ever. */
    if (s_sync_in) s_sync_in--;
    if (!s_down) s_sync_in = PKB2_SYNC_POLLS;
    /* Only when the FIFO had nothing: an older event still in it would undo
     * the sample, and events and the bitmap in one poll are up to 28 ms,
     * past a field. One that is due waits for the next quiet poll. */
    if (empty && n == 0 && (s_lost || s_sync_in == 0)) {
        uint8_t r[SB_MTX_LEN];
        if (sb_read_bytes(SB_REG_MTX, r, sizeof r) == SB_OK && r[0] == SB_REG_MTX) {
            uint8_t arrows = (uint8_t)(r[9] ^ 0xFFu);
            uint8_t down = (uint8_t)(((arrows & 0x0Fu) << 2) | (r[10] & 0x03u));
            if (push(KBD_SNAPSHOT, down)) {
                s_down = down;
                s_lost = false;
            }
        }
        s_sync_in = PKB2_SYNC_POLLS;
    }
    return n;
}

static bool pop(uint8_t *state, uint8_t *code) {
    uint32_t tail = s_tail;
    if (tail == s_head) return false;
    __dmb();                    /* read the entry after seeing the index */
    uint16_t e = s_ring[tail % RING];
    __dmb();                    /* and finish reading before freeing it */
    s_tail = tail + 1u;
    *state = (uint8_t)(e >> 8);
    *code  = (uint8_t)e;
    return true;
}

bool kbd_pop(uint8_t *state, uint8_t *code) {
    while (pop(state, code)) {
        if (*state != KBD_SNAPSHOT) return true;
    }
    return false;
}

void kbd_feed_guest(keymatrix_t *keys) {
    uint8_t state, code;
    while (pop(&state, &code)) {
        if (state == KBD_SNAPSHOT) keymatrix_sync_directions(keys, code);
        else keymatrix_event(keys, state, code);
    }
}

static uint16_t          s_uring[RING];
static volatile uint32_t s_uhead;      /* written by core 0 only */
static volatile uint32_t s_utail;      /* written by core 1 only */

void kbd_push_uart(uint8_t state, uint8_t code) {
    uint32_t head = s_uhead;
    if (head - s_utail >= RING) return;
    s_uring[head % RING] = (uint16_t)(state << 8 | code);
    __dmb();
    s_uhead = head + 1u;
}

bool kbd_pop_uart(uint8_t *state, uint8_t *code) {
    uint32_t tail = s_utail;
    if (tail == s_uhead) return false;
    __dmb();
    uint16_t e = s_uring[tail % RING];
    __dmb();
    s_utail = tail + 1u;
    *state = (uint8_t)(e >> 8);
    *code  = (uint8_t)e;
    return true;
}

uint32_t kbd_overflows(void) {
    return s_overflows;
}
