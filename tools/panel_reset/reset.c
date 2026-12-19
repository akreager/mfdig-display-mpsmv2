/* Loader-test branch: return method B. The Pi loads this into IRAM with
 * esptool load-ram while the panel sits in the ROM loader; it resets the chip by
 * the hardware watchdog, as the firmware does for method A. */
#include "../../app/mfdig/panel_hw_reset.h"

void __attribute__((noreturn)) mfdig_ram_reset(void) { mfdigHardReset('B'); }
