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
static uint8_t arrows = 0xFF, modifiers;
static keymatrix_t keys;
static coco_t machine;

sb_status_t sb_read(uint8_t reg, uint8_t reply[2]) {
    if (reg != SB_REG_FIF) return SB_REFUSED;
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

    valid_signature = true;
    CHECK(kbd_probe_pkb2(0x20) && signature_reads == 2);
    keymatrix_init(&keys);
    CHECK(kbd_poll_guest() == 0 && matrix_reads == 1);
    apply();  /* released baseline */

    arrows = 0xF7;  /* active-low Left */
    modifiers = 3;  /* both Shifts */
    CHECK(kbd_poll_guest() == 0);
    apply();
    CHECK(keys.shift == 3 && keys.n == 1);
    CHECK((machine.keys[5] & left) && (machine.keys[CK_COL_SHIFT] & shift));

    /* A delayed FIFO press for a key the bitmap already opened is harmless. */
    queue_one(KEY_EV_PRESSED, PICOCALC_KEY_LEFT);
    modifiers = 2;
    CHECK(kbd_poll_guest() == 1);
    apply();
    CHECK(keys.shift == 2 && keys.n == 1);
    CHECK((machine.keys[5] & left) && (machine.keys[CK_COL_SHIFT] & shift));

    /* The snapshot releases both without their FIFO releases. */
    arrows = 0xFF;
    modifiers = 0;
    CHECK(kbd_poll_guest() == 0);
    apply();
    CHECK(keys.shift == 0 && keys.n == 0);
    CHECK(!(machine.keys[5] & left) && !(machine.keys[CK_COL_SHIFT] & shift));

    /* A short tap can fit entirely between snapshots. Menus keep PgUp. */
    queue_one(KEY_EV_PRESSED, PICOCALC_KEY_PAGE_UP);
    fifo[1][0] = KEY_EV_RELEASED;
    fifo[1][1] = PICOCALC_KEY_PAGE_UP;
    event_count = 2;
    CHECK(kbd_poll_guest() == 2);
    kbd_feed_guest(&keys);
    CHECK(keys.q_len == 2 && keys.queue[keys.q_head].code == PICOCALC_KEY_UP);
    keymatrix_init(&keys);
    queue_one(KEY_EV_PRESSED, PICOCALC_KEY_PAGE_UP);
    unsigned before = matrix_reads;
    CHECK(kbd_poll() == 1 && matrix_reads == before);
    CHECK(kbd_pop(&state, &code) && state == KEY_EV_PRESSED && code == PICOCALC_KEY_PAGE_UP);

    /* Defer the snapshot when a bounded FIFO poll sees no empty reply. */
    queue_one(KEY_EV_PRESSED, 'a');
    fifo[1][0] = KEY_EV_RELEASED;
    fifo[1][1] = 'a';
    fifo[2][0] = KEY_EV_PRESSED;
    fifo[2][1] = 'b';
    fifo[3][0] = KEY_EV_RELEASED;
    fifo[3][1] = 'b';
    event_count = 4;
    CHECK(kbd_poll_guest() == 3 && matrix_reads == before && next_event == 3);
    CHECK(kbd_poll_guest() == 1 && matrix_reads == before + 1);
    apply();
    CHECK(keys.n == 0);

    /* A bitmap failure still delivers the FIFO; a fresh snapshot won't
     * replay arrows held as the guest takes the keyboard from the menu. */
    keymatrix_init(&keys);
    matrix_available = false;
    queue_one(KEY_EV_PRESSED, 'c');
    CHECK(kbd_poll_guest() == 1);
    apply();
    CHECK(keys.n == 1);
    matrix_available = true;
    keymatrix_init(&keys);
    arrows = 0xF7;
    CHECK(kbd_poll_guest() == 0);
    apply();
    CHECK(keys.n == 0 && !(machine.keys[5] & left));
    return 0;
}
