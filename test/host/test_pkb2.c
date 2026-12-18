/* Exercise the board's keyboard poller with register replies from a fake
 * southbridge. The same ring and guest matrix run on the Pico. */
#include <stdio.h>
#include <string.h>

#include "kbd.h"
#include "southbridge.h"

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%d: %s\n", __LINE__, #condition); \
        return 1; \
    } \
} while (0)

static uint8_t fifo[4][2];
static unsigned next_event, event_count;
static unsigned signature_reads, matrix_reads;
static bool valid_signature = true, matrix_available = true;
static unsigned fifo_fails;        /* reads of the FIFO to fail */
static uint8_t arrows = 0xFF, modifiers;
#define LEFT_DOWN 0xF7u            /* the arrows' byte, active low */
static keymatrix_t keys;
static coco_t machine;

sb_status_t sb_read(uint8_t reg, uint8_t reply[2]) {
    if (reg != SB_REG_FIF) return SB_REFUSED;
    if (fifo_fails) {
        fifo_fails--;
        return SB_TIMEOUT;
    }
    if (next_event < event_count) memcpy(reply, fifo[next_event++], 2);
    else memset(reply, 0, 2);
    return SB_OK;
}

sb_status_t sb_read_bytes(uint8_t reg, uint8_t *reply, size_t len) {
    if (reg == SB_REG_SIG && len == 4) {
        signature_reads++;
        memcpy(reply, valid_signature ? "PKB2" : "PKB1", len);
        return SB_OK;
    }
    if (reg == SB_REG_MTX && len == SB_MTX_LEN) {
        matrix_reads++;
        if (!matrix_available) return SB_TIMEOUT;
        memset(reply, 0xFF, len);
        reply[0] = SB_REG_MTX;
        reply[9] = arrows;
        reply[10] = modifiers;
        return SB_OK;
    }
    return SB_REFUSED;
}

static void queue_one(uint8_t state, uint8_t code) {
    fifo[0][0] = state;
    fifo[0][1] = code;
    next_event = 0;
    event_count = 1;
}

static void queue_more(uint8_t state, uint8_t code) {
    fifo[event_count][0] = state;
    fifo[event_count++][1] = code;
}

static void apply(void) {
    kbd_feed_guest(&keys);
    for (unsigned i = 0; i < 2 * (COCO_KEY_MIN_FIELDS + COCO_KEY_GAP_FIELDS + 1); i++)
        keymatrix_field(&keys, &machine);
}

int main(void) {
    const uint8_t left = 1u << 3;  /* CoCo Left is row 3, column 5. */
    const uint8_t shift = 1u << CK_ROW_SHIFT;
    uint8_t state, code;

    CHECK(!kbd_probe_pkb2(0x00));
    CHECK(signature_reads == 0);
    valid_signature = false;
    CHECK(!kbd_probe_pkb2(0x20));
    CHECK(signature_reads == 1);
    queue_one(KEY_EV_PRESSED, PICOCALC_KEY_PAGE_UP);
    CHECK(kbd_poll_guest() == 1 && matrix_reads == 0);
    CHECK(kbd_pop(&state, &code) && state == KEY_EV_PRESSED && code == PICOCALC_KEY_PAGE_UP);
    CHECK(!kbd_pop(&state, &code));

    queue_one(KEY_EV_RELEASED, PICOCALC_KEY_PAGE_UP);
    CHECK(kbd_poll_guest() == 1 && kbd_pop(&state, &code));

    valid_signature = true;
    CHECK(kbd_probe_pkb2(0x20) && signature_reads == 2 && kbd_has_pkb2());
    keymatrix_init(&keys);

    /* Nothing down and nothing lost: the bitmap is never read. */
    for (unsigned i = 0; i < 100; i++) CHECK(kbd_poll_guest() == 0);
    CHECK(matrix_reads == 0);

    /* Shift with Left, which the stock firmware swallows, is SHIFT+LEFT
     * from the FIFO alone. */
    queue_one(KEY_EV_PRESSED, PICOCALC_KEY_SHIFT_L);
    queue_more(KEY_EV_PRESSED, PICOCALC_KEY_SHIFT_R);
    queue_more(KEY_EV_PRESSED, PICOCALC_KEY_LEFT);
    modifiers = 3;
    arrows = LEFT_DOWN;
    CHECK(kbd_poll_guest() == 3 && matrix_reads == 0);
    apply();
    CHECK(keys.shift == 3 && keys.n == 1);
    CHECK((machine.keys[5] & left) && (machine.keys[CK_COL_SHIFT] & shift));

    /* While they are down the bitmap is read now and then, not each poll,
     * and changes nothing that agrees with it. */
    for (unsigned i = 0; i < 60; i++) CHECK(kbd_poll_guest() == 0);
    CHECK(matrix_reads >= 3 && matrix_reads <= 5);
    apply();
    CHECK(keys.shift == 3 && keys.n == 1);

    /* Their releases never arrive: the bitmap lets go of them, and is
     * left alone again after. */
    arrows = 0xFF;
    modifiers = 0;
    for (unsigned i = 0; i < 20; i++) CHECK(kbd_poll_guest() == 0);
    apply();
    CHECK(keys.shift == 0 && keys.n == 0);
    CHECK(!(machine.keys[5] & left) && !(machine.keys[CK_COL_SHIFT] & shift));
    unsigned before = matrix_reads;
    for (unsigned i = 0; i < 100; i++) CHECK(kbd_poll_guest() == 0);
    CHECK(matrix_reads == before);

    /* A FIFO read that fails may have taken a press with it: the next
     * empty poll reads the bitmap at once and finds it. */
    fifo_fails = 1;
    arrows = LEFT_DOWN;
    CHECK(kbd_poll_guest() == 0 && matrix_reads == before);
    CHECK(kbd_poll_guest() == 0 && matrix_reads == before + 1);
    apply();
    CHECK(keys.n == 1 && (machine.keys[5] & left));

    /* The press the FIFO still held is harmless; so is its release. */
    queue_one(KEY_EV_PRESSED, PICOCALC_KEY_LEFT);
    queue_more(KEY_EV_RELEASED, PICOCALC_KEY_LEFT);
    arrows = 0xFF;
    CHECK(kbd_poll_guest() == 2);
    apply();
    CHECK(keys.n == 0 && !(machine.keys[5] & left));

    /* In the guest Page Up is Up, with Shift a switch of its own, and a
     * tap inside one poll arrives whole. Menus keep Page Up. */
    queue_one(KEY_EV_PRESSED, PICOCALC_KEY_PAGE_UP);
    queue_more(KEY_EV_RELEASED, PICOCALC_KEY_PAGE_UP);
    CHECK(kbd_poll_guest() == 2);
    kbd_feed_guest(&keys);
    CHECK(keys.q_len == 2 && keys.queue[keys.q_head].code == PICOCALC_KEY_UP);
    keymatrix_init(&keys);
    queue_one(KEY_EV_PRESSED, PICOCALC_KEY_PAGE_UP);
    before = matrix_reads;
    CHECK(kbd_poll() == 1 && matrix_reads == before);
    CHECK(kbd_pop(&state, &code) && state == KEY_EV_PRESSED && code == PICOCALC_KEY_PAGE_UP);
    queue_one(KEY_EV_RELEASED, PICOCALC_KEY_PAGE_UP);
    CHECK(kbd_poll() == 1 && kbd_pop(&state, &code));

    /* An event lost with more still queued: the sample waits until a poll
     * finds nothing in the FIFO, or an old event would undo it, and the
     * poll would run past a field. */
    fifo_fails = 1;
    CHECK(kbd_poll_guest() == 0);
    queue_one(KEY_EV_PRESSED, 'a');
    queue_more(KEY_EV_RELEASED, 'a');
    queue_more(KEY_EV_PRESSED, 'b');
    queue_more(KEY_EV_RELEASED, 'b');
    CHECK(kbd_poll_guest() == 3 && matrix_reads == before && next_event == 3);
    CHECK(kbd_poll_guest() == 1 && matrix_reads == before);
    CHECK(kbd_poll_guest() == 0 && matrix_reads == before + 1);
    apply();
    CHECK(keys.n == 0);

    /* With a direction down and an event in every poll, the bitmap falls
     * due and waits; the first quiet poll reads it. */
    arrows = LEFT_DOWN;
    queue_one(KEY_EV_PRESSED, PICOCALC_KEY_LEFT);
    CHECK(kbd_poll_guest() == 1);
    before = matrix_reads;
    for (unsigned i = 0; i < 40; i++) {
        queue_one(KEY_EV_HELD, PICOCALC_KEY_LEFT);
        CHECK(kbd_poll_guest() == 1 && matrix_reads == before);
        kbd_feed_guest(&keys);
    }
    CHECK(kbd_poll_guest() == 0 && matrix_reads == before + 1);
    arrows = 0xFF;
    queue_one(KEY_EV_RELEASED, PICOCALC_KEY_LEFT);
    CHECK(kbd_poll_guest() == 1);
    apply();
    CHECK(keys.n == 0);

    /* A bitmap that cannot be read is asked for again, and the FIFO is
     * delivered meanwhile. */
    matrix_available = false;
    fifo_fails = 1;
    CHECK(kbd_poll_guest() == 0);
    queue_one(KEY_EV_PRESSED, 'c');
    before = matrix_reads;
    CHECK(kbd_poll_guest() == 1 && matrix_reads == before);
    CHECK(kbd_poll_guest() == 0 && matrix_reads == before + 1);
    apply();
    CHECK(keys.n == 1);
    matrix_available = true;
    CHECK(kbd_poll_guest() == 0 && matrix_reads == before + 2);

    /* The first sample a guest session sees presses nothing that was held
     * as it took the keyboard from the menu. */
    keymatrix_init(&keys);
    kbd_feed_guest(&keys);
    keymatrix_init(&keys);
    arrows = LEFT_DOWN;
    fifo_fails = 1;
    CHECK(kbd_poll_guest() == 0);
    CHECK(kbd_poll_guest() == 0);
    apply();
    CHECK(keys.n == 0 && !(machine.keys[5] & left));
    return 0;
}
