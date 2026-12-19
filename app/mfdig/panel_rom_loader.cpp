// Loader-test branch: the panel's own entry to the ESP8266 ROM serial loader.
//
// The core's ESP.rebootIntoUartDownloadMode() jumps into the ROM loader without a
// chip reset. When esptool then asks for "run user code", the core calls the ROM
// flash boot from that half-reset state and the panel hangs (bench, hw15p-ldr-t1).
// This copy keeps the core's entry steps unchanged and replaces only the exit:
//   - the ROM loader returns with no entry point ("run user code"): reset the
//     chip by the hardware watchdog, return method A;
//   - a RAM program or the esptool stub was loaded: run it. The RAM reset program
//     (method B) resets the chip itself; a stub that returns has been asked to go
//     back to the ROM loader, so loop.
#include <Arduino.h>
#include <esp8266_undocumented.h>
#include <user_interface.h>

#include "panel_hw_reset.h"

namespace {

// noinline: it must stay in IRAM, as the instruction cache goes off inside it.
[[noreturn]] __attribute__((noinline)) void IRAM_ATTR loaderLoop() {
    // As the core's esp8266UartDownloadMode(): SPI idle, cache off and the full
    // 64 KB IRAM mapped, ROM vectors, ROM stack.
    Wait_SPI_Idle(flashchip);
    Cache_Read_Disable();
    CLEAR_PERI_REG_MASK(PERIPHS_DPORT_ICACHE_ENABLE, ICACHE_ENABLE_FIRST_16K | ICACHE_ENABLE_SECOND_16K);
    asm volatile("wsr.intenable %0" ::"r"(0));
    asm volatile("wsr.litbase %0" ::"r"(0));
    asm volatile("rsync");
    asm volatile("wsr.vecbase %0" ::"r"(0x40000000));
    std::uint32_t ps;
    asm volatile("rsil %0, 1" : "=r"(ps));
    asm volatile("mov a1, %0" ::"r"(0x40000000));
    asm volatile("wsr.ps %0" ::"r"(0x20));
    asm volatile("rsync");

    uartAttach();
    Uart_Init(0);
    ets_install_uart_printf();
    rom_uart_div_modify(0, uart_baudrate_detect(0, 0));

    for (;;) {
        user_start_fptr = nullptr;
        UartDwnLdProc(reinterpret_cast<std::uint8_t*>(0x3fffa000), 0x2000, &user_start_fptr);
        if (!user_start_fptr) mfdigHardReset('A');
        user_start_fptr();
    }
}

}  // namespace

[[noreturn]] void panelRebootIntoLoader() {
    // As EspClass::rebootIntoUartDownloadMode() and esp8266RebootIntoUartDownloadMode().
    ESP.wdtDisable();
    CLEAR_PERI_REG_MASK(PERIPHS_HW_WDT, 0x1);
    if (system_func1(0x4) == -1) {
        clockgate_watchdog(0);
        SET_PERI_REG_MASK(PERIPHS_DPORT_18, 0xffff00ff);
        pm_open_rf();
    }
    user_uart_wait_tx_fifo_empty(0, 0x7a120);
    user_uart_wait_tx_fifo_empty(1, 0x7a120);
    ets_intr_lock();
    SET_PERI_REG_MASK(PERIPHS_DPORT_18, 0x7500);
    CLEAR_PERI_REG_MASK(PERIPHS_DPORT_18, 0x7500);
    SET_PERI_REG_MASK(PERIPHS_I2C_48, 0x2);
    CLEAR_PERI_REG_MASK(PERIPHS_I2C_48, 0x2);
    loaderLoop();
}
