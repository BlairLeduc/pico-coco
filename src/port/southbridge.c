/* southbridge.c — the PicoCalc's keyboard/power MCU on i2c1 (hardware-notes.md §6).
 *
 * Reply layout checked against the MCU firmware's receiveEvent dispatch,
 * Code/picocalc_keyboard/picocalc_keyboard.ino at clockworkpi/PicoCalc
 * f91519806d4b2e0a62c4638a9f695cd5162c5479.
 */

#include "southbridge.h"

#include "hardware/gpio.h"
#include "hardware/i2c.h"
#include "pico/stdlib.h"

#define SB_I2C      i2c1
#define SB_PIN_SDA  6
#define SB_PIN_SCL  7
#define SB_ADDR     0x1Fu
#define SB_HZ       10000u

/* A byte and its ACK are 0.9 ms at 10 kHz. Allow 20 ms per phase,
 * including the address, for the longest reply used here (11 bytes). */
#define SB_TIMEOUT_US 20000u

static volatile bool s_busy;
/* Written here on core 1, read by core 0's heartbeat. One writer and an
 * aligned 32-bit word, so volatile is enough: it forces each read to go to
 * memory rather than trusting a copy, as for main.c's g_c1. */
static volatile uint32_t s_errors;

/* Guard the bus with a flag, so a foreground read and a background poll
 * cannot interleave (hardware-notes.md §6.1). It is a same-core guard:
 * the southbridge belongs to core 1 alone (design.md §6). */
static bool sb_acquire(void) {
    if (s_busy) return false;
    s_busy = true;
    return true;
}

static void sb_release(void) {
    s_busy = false;
}

static sb_status_t sb_status(int rc, int want) {
    if (rc == want) return SB_OK;
    s_errors++;
    return (rc == PICO_ERROR_TIMEOUT) ? SB_TIMEOUT : SB_NACK;
}

static sb_status_t sb_transact(const uint8_t *out, size_t n, uint8_t *reply, size_t len) {
    if (!sb_acquire()) return SB_BUSY;

    sb_status_t st = sb_status(
        i2c_write_timeout_us(SB_I2C, SB_ADDR, out, n, false, SB_TIMEOUT_US), (int)n);
    if (st == SB_OK) {
        st = sb_status(
            i2c_read_timeout_us(SB_I2C, SB_ADDR, reply, len, false, SB_TIMEOUT_US), (int)len);
    }

    sb_release();
    return st;
}

uint32_t sb_init(void) {
    uint32_t hz = i2c_init(SB_I2C, SB_HZ);
    gpio_set_function(SB_PIN_SDA, GPIO_FUNC_I2C);
    gpio_set_function(SB_PIN_SCL, GPIO_FUNC_I2C);
    gpio_pull_up(SB_PIN_SDA);
    gpio_pull_up(SB_PIN_SCL);
    return hz;
}

sb_status_t sb_read(uint8_t reg, uint8_t reply[2]) {
    uint8_t scratch[2];
    return sb_read_bytes(reg, reply ? reply : scratch, 2);
}

sb_status_t sb_read_bytes(uint8_t reg, uint8_t *reply, size_t len) {
    /* A read of RST resets the MCU after one second (§6). Nothing in this
     * emulator wants that, and it is one typo away from SB_REG_FIF. */
    if ((reg & ~SB_WRITE) == SB_REG_RST || !reply || len == 0 || len > SB_MTX_LEN)
        return SB_REFUSED;
    return sb_transact(&reg, 1, reply, len);
}

sb_status_t sb_write(uint8_t reg, uint8_t value, uint8_t reply[2]) {
    uint8_t out[2] = { (uint8_t)(reg | SB_WRITE), value };
    uint8_t scratch[2];
    return sb_transact(out, 2, reply ? reply : scratch, 2);
}

uint32_t sb_error_count(void) {
    return s_errors;
}
