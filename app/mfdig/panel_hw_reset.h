/* Loader-test branch: a true ESP8266 chip reset by the hardware watchdog.
 *
 * Shared by the panel firmware (return method A) and the RAM reset program the
 * Pi loads with esptool load-ram (method B). A watchdog reset resets the whole
 * chip and re-reads the boot straps, so with the knob released the panel boots
 * its application. A jump to the ROM reset vector does not reset the chip.
 *
 * Plain C, register access only: no ROM calls, no strings and no data, so the
 * same code runs from IRAM in the firmware and as a bare RAM program.
 */
#ifndef MFDIG_PANEL_HW_RESET_H
#define MFDIG_PANEL_HW_RESET_H

#include <stdint.h>

#define MFDIG_REG(addr) (*(volatile uint32_t*)(addr))
#define MFDIG_UART0_FIFO MFDIG_REG(0x60000000)
#define MFDIG_UART0_STATUS MFDIG_REG(0x6000001C) /* bits 16..23: TX FIFO count */
#define MFDIG_HW_WDT_CTL MFDIG_REG(0x60000900)  /* bit 0: enable; the SDK set the rest at boot */
#define MFDIG_HW_WDT_FEED MFDIG_REG(0x60000914)
#define MFDIG_HW_WDT_FEED_KEY 0x73u
#define MFDIG_ROM_RESET_VECTOR 0x40000080u
#define MFDIG_WDT_WAIT_CYCLES 960000000u /* about 12 s at 80 MHz; the watchdog fires near 8 s */

static inline __attribute__((always_inline)) void mfdigUartPut(char c) {
    while (((MFDIG_UART0_STATUS >> 16) & 0xFF) >= 120) {
    }
    MFDIG_UART0_FIFO = (uint8_t)c;
}

/* "\r\nMFDIG RST <method> <stage>\r\n" built from immediates: IRAM allows only
 * 32-bit loads, so no string tables. */
static inline __attribute__((always_inline)) void mfdigUartTag(char method, char stage) {
    mfdigUartPut('\r'); mfdigUartPut('\n');
    mfdigUartPut('M'); mfdigUartPut('F'); mfdigUartPut('D'); mfdigUartPut('I'); mfdigUartPut('G');
    mfdigUartPut(' '); mfdigUartPut('R'); mfdigUartPut('S'); mfdigUartPut('T'); mfdigUartPut(' ');
    mfdigUartPut(method); mfdigUartPut(' '); mfdigUartPut(stage);
    mfdigUartPut('\r'); mfdigUartPut('\n');
}

static inline __attribute__((always_inline)) uint32_t mfdigCycles(void) {
    uint32_t c;
    __asm__ volatile("rsr.ccount %0" : "=r"(c));
    return c;
}

/* Stage W: interrupts masked, watchdog fed once and enabled, then never fed, so
 * its first stage cannot be serviced and the second resets the chip. Stage T:
 * the watchdog did not fire in about 12 s, so report it and fall back to the
 * ROM reset vector (the soft path that hung on t1), leaving the panel to EN. */
static inline __attribute__((always_inline, noreturn)) void mfdigHardReset(char method) {
    uint32_t ps, start;
    __asm__ volatile("rsil %0, 15" : "=r"(ps));
    (void)ps;
    mfdigUartTag(method, 'W');
    MFDIG_HW_WDT_FEED = MFDIG_HW_WDT_FEED_KEY;
    MFDIG_HW_WDT_CTL |= 1u;
    start = mfdigCycles();
    while (mfdigCycles() - start < MFDIG_WDT_WAIT_CYCLES) {
    }
    mfdigUartTag(method, 'T');
    ((void (*)(void))MFDIG_ROM_RESET_VECTOR)();
    for (;;) {
    }
}

#endif
