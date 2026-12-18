/* kbd.h — southbridge key events, from core 1 to core 0 (design.md §11.1).
 *
 * Core 1 owns the I2C bus; core 0 owns coco_t and feeds events and
 * PKB2 snapshots to keymatrix. Between them is a single-producer,
 * single-consumer ring, so neither core ever waits on the other.
 */
#ifndef PICO_COCO_KBD_H
#define PICO_COCO_KBD_H

#include <stdbool.h>
#include <stdint.h>

#include "keymatrix.h"

/* Core 1: probe the extension after reading the legacy version register. */
bool kbd_probe_pkb2(uint8_t version);
bool kbd_has_pkb2(void);

/* Core 1, from its loop at 30 Hz (design.md §11.1; hardware-notes.md §6.1): drain the whole FIFO, up to its
 * 31 entries, into the ring. Returns the events read. */
unsigned kbd_poll(void);

/* Core 1, while the guest runs: once a field with PKB2, at most three
 * events, and the bitmap when one may have been lost; else kbd_poll. */
unsigned kbd_poll_guest(void);

/* UI input: take one FIFO event, skipping any queued guest snapshots. */
bool kbd_pop(uint8_t *state, uint8_t *code);

/* Core 0: deliver guest input in wire order. */
void kbd_feed_guest(keymatrix_t *keys);

/* The UART's keys while the menu or pause has the keyboard (park.h):
 * core 0 pushes, core 1 pops, a ring of its own so that each ring keeps
 * one producer. Dropped when full. */
void kbd_push_uart(uint8_t state, uint8_t code);
bool kbd_pop_uart(uint8_t *state, uint8_t *code);

/* Events the ring had no room for. The ring holds more than the MCU's
 * FIFO, so this is zero unless core 0 stops draining. */
uint32_t kbd_overflows(void);

#endif /* PICO_COCO_KBD_H */
