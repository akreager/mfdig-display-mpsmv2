# STM32F070CBT6 USB + SD update decision

2026-10-07 — independent, offline research only. **No device access, target/network
changes, bootloader writes, application edits, or bootloader image generation.**
The motion working copy/build belongs to the other agent. This document is not
permission to flash a bootloader.

## Decision

- **Now:** retain the stock 8 KiB SD bootloader. Deploy only the separately
  authorized application at **0x08002000**, using the user-confirmed SD recipe:
  `firmware.bin`, `update.bin`, and `fcupdate.flg` are **identical application
  images**, not an empty flag and not full-chip/bootloader images. Remove the
  trigger afterward. Follow [SD_UPDATE.md](../motion_patch/SD_UPDATE.md).
- **USB is technically feasible on this exact chip.** Contrary to a blanket
  “F070 has no ROM DFU” claim, **AN2606 explicitly documents F070xB ROM USB DFU,
  conditional on HSE**. An application-assisted ROM-entry path, or physical
  BOOT0 entry, merits investigation **before replacing the stock SD loader**.
  Neither entry method is qualified on this printer yet.
- A **custom resident USB DFU + SPI-SD loader within 8192 bytes** is plausible
  engineering, **not an independently validated available M200 replacement**.
  A DFU-only 8 KiB implementation exists; adding SD/FAT, validation, recovery
  entry and watchdog handling has not been demonstrated to fit here.
- Direct application self-reprogramming (IAP) is possible but riskier than
  transferring a verified image to SD and letting the existing loader install
  it. **SPI_Net/stock ESP upload is not a verified bootloader route** for the
  installed firmware. Do not restore a legacy transfer protocol by assumption.
- Any future bootloader replacement requires **separate explicit authorization,
  full SWD backup and proven physical recovery first**. Never replace the
  bootstrap from a normal application without recovery.

## Installed evidence versus chip capability

[Captured M115](../acquisition/live_motion_settings_hostready.json) identifies
`Marlin bugfix-2.1.x (Sep 19 2023 15:29:38)` and reports
`Cap:CUSTOM_FIRMWARE_UPLOAD:0`, `Cap:BINARY_FILE_TRANSFER:0`, `Cap:SD_WRITE:1`.
Parent reports native USB **0483:5740**; that is application CDC, **not evidence
of an enumerated DFU loader**. Capability flags describe Marlin's application
features, not which interfaces ST burned into ROM. User identifies silicon as
**STM32F070CBT6**, not F070RB, F072, F103 or an MM32 clone.

Memory boundaries:

| Region | Address / size | Rule |
|---|---|---|
| Physical main flash | `[0x08000000,0x08020000)`, 128 KiB | Back up all 131072 bytes, including unused/persistent tail |
| Existing SD bootstrap | `[0x08000000,0x08002000)`, 8 KiB | Preserve unchanged for current deployment |
| Application budget | `[0x08002000,0x08020000)`, 120 KiB | Actual persistence reservations, if any, must also be preserved |
| Physical SRAM | `[0x20000000,0x20004000)`, 16 KiB | Do not use RB memory assumptions |
| ST system-memory loader | Starts `0x1FFFC800`, 12 KiB (AN2606) | Separate ROM region; not the stock 8 KiB main-flash loader |

## Exact ROM interfaces — AN2606, not F072 extrapolation

Primary evidence read: **AN2606 Rev 61 (January 2024), section 12,
Tables 23–24, pp. 66–69**, and Table 2 (activation patterns).
[ST current document](https://www.st.com/resource/en/application_note/an2606-stm32-bootloader.pdf);
[readable Rev 61 mirror](https://kolegite.com/EE_library/application_notes/MCU/STM32/STM32%20microcontroller%20system%20memory%20boot%20mode.pdf).
ST's current download timed out in this research; the detailed statements below
were checked against the actual Rev 61 PDF, not a search snippet.

| F070xB ROM interface | Pins / condition |
|---|---|
| USART1 | TX PA9, RX PA10; autobaud `0x7F`, 8 data bits/even parity/1 stop bit |
| USART2 | TX PA14, RX PA15; same USART protocol; PA14 conflicts with SWCLK |
| I2C1 | SCL PB6, SDA PB7; slave address 0x3B (wire bytes 0x76/0x77), up to 400 kHz |
| USB FS DFU | D− PA11, D+ PA12, internal pull-up; **requires detected supported HSE** |

No SPI or CAN interface is listed for this ROM loader. Activation is **Pattern 2:
BOOT0 pin=1 and nBOOT1 option bit=1** at reset. Inspect option bytes; do not
blindly change them. Physical BOOT0 accessibility/wiring is not verified here.
USART1 may share the LCD/ESP connection: board routing must be checked and
competing drivers isolated before any future ROM-UART use.

Supported HSE values are **24, 18, 16, 12, 8, 6, 4 MHz**; ROM generates 48 MHz
using PLL. With no HSE, only USART1/USART2/I2C1 are functional. Keep HSE present:
CSS failure/removal resets the system. **F070xB is not F072's HSI48+CRS case.**
ROM uses 6 KiB SRAM at 0x20000000. Table 24 lists V10.2 and V10.3: V10.2 has an
HSITRIM/crystal-measurement limitation; V10.3 fixes clock configuration to HSI
8 MHz, while the table still recommends the smallest supported crystal (4 MHz)
for best results and notes PA13 alternate-push-pull behavior. Therefore the
board's 8 MHz HSE is supported on paper, **not a proof that this specimen will
enumerate reliably**. Confirm actual ROM revision before relying on it.
The summary table locates bootloader ID at **0x1FFFF6A6** (V10.3 ID 0xA3).

[AN3155 USART protocol](https://www.st.com/resource/en/application_note/cd00264342-usart-protocol-used-in-the-stm32-bootloader-stmicroelectronics.pdf)
and [AN3156 USB DFU protocol](https://www.st.com/resource/en/application_note/cd00264379-usb-dfu-protocol-used-in-the-stm32-bootloader-stmicroelectronics.pdf)
describe transports; **AN2606 decides applicability**. ROM DFU can expose main
flash beyond the application: it does not inherently preserve the SD bootstrap.
Mass erase, option-byte/unprotect operations, or a download at 0x08000000 can
destroy it. A future app-only host workflow must constrain every erase/write,
verify readback, and reset through the preserved SD loader; ROM “Go” must not
be assumed to solve Cortex-M0 application-vector relocation.

## Candidate provenance, licensing and limits

| Candidate / pinned source | What is evidenced | Status for this target |
|---|---|---|
| [IntergatedCircuits/DfuBootloader](https://github.com/IntergatedCircuits/DfuBootloader/tree/b7089a0ccfc9c1f106990fac103152947b860524), `b7089a0ccfc9c1f106990fac103152947b860524` | Benedek Kupper; Apache-2.0; README claims 8 KiB with `-Os`; Cortex-M0 linker limits flash to 8 KiB; F0 BSP has HSE/PLL branch when HSI48 is absent | **DFU-only porting reference, not Malyan SD loader. Not built/tested here.** CI's F0 example is F072, not proof of F070CB. No SD implementation in inspected tree |
| [DAlexis/stm32-usb-bootloader](https://github.com/DAlexis/stm32-usb-bootloader/tree/598ab833d6b29d506dea98731bafd2c7c13a2a7a), `598ab833d6b29d506dea98731bafd2c7c13a2a7a` | BSD-2-Clause; README says tested only STM32F103RET6, SDIO + FAT32 and USB card-reader image staging | **Not F070CB / M200 / SPI-SD / 8 KiB validation.** Do not flash bundled binary |
| [goran-mahovlic/stm32Board](https://github.com/goran-mahovlic/stm32Board) | Malyan M100 reverse engineering; author reports using original loader on Blue Pill and offers loader by email | F103/M100 anecdote, not a publicly validated F070CB USB+SD source; reuse/license/build provenance not established |
| [EverlastEngineering/Malyan-M200 factory-source collection](https://github.com/EverlastEngineering/Malyan-M200/tree/ff8a44d915e5ec3aa29254ca037a5372db273761) | Includes F070 factory application and generic ST USB DFU library/template files | Presence of DFU templates is **not proof they are linked/enabled, nor source for the installed 8 KiB loader**; no verified combined replacement identified |

DfuBootloader's dependencies are pinned gitlinks:
`STM32_XPD` **27049199de0eec130b281a29c35f9aba781fcb6a** and
`USBDevice` **7b35804bae349db08ceb893c0540179a2f84d13a**. Before reuse, retain
Apache notices and audit each dependency/CMSIS/ST file's license. Its shared DFU
RAM begins **0x200000C0**, which collides with ordinary RAM in the current Marlin
linker layout: the advertised application-shared DFU interface **cannot simply
be enabled unchanged**. Its default boot stack is 0x20001000 (4 KiB budget),
not this application's 0x20004000. No sources were vendored and **no .bin/.hex/.elf
bootloader artifact was produced**; README/CI size claims are not local build
evidence. Searches did not establish a ready-to-install, licensed, reproducible
Malyan F070CB USB+SD loader fitting the existing 8 KiB.

## Routes and implementation risks

1. **Preserve SD loader + ROM DFU entry (preferred future investigation).**
   Physical BOOT0 entry needs no replacement loader. An app maintenance command
   could enter ROM without writing the bootstrap, but requires a qualified
   reset-equivalent handoff: heaters/motors safe, USB disconnected/deinitialized,
   interrupts/SysTick/peripheral state cleared, clock and system-memory remap
   correct, ROM MSP/reset vectors loaded, and inherited watchdog serviced.
   ROM clobbers low SRAM. Do not ship a generic F072/F103 jump snippet. A small
   SD-loader wrapper delegating USB to ROM is another design, not a validated
   artifact, and still requires replacing the stock loader.
2. **Custom 8 KiB resident DFU + SD.** Must compile for `STM32F070xB`/Cortex-M0,
   use **HSE 8 MHz ×6 PLL = 48 MHz**, correct USB clock, actual SPI-SD pins/card
   behavior, application-only erase bounds, and explicit invalid-image recovery.
   Cortex-M0 lacks VTOR: preserve the application contract copying **48 vectors
   / 0xC0 bytes** to SRAM at 0x20000000 and SYSCFG SRAM remap. Quiesce all loader
   peripherals and pending interrupts before handoff. Audit linker/map/load
   span ≤8192 including constants and .data initializers, not just `.text`.
   Qualify cold/warm reset and SD-only recovery independently of USB.
3. **Application IAP / USB-to-SD staging.** USB-to-SD plus stock reset-install
   avoids self-erasure, but binary-safe receiver, verified whole-file completion
   and controlled trigger creation are new app features, currently unsupported.
   Direct IAP of a ~114 KiB app has no room for a second internal copy in 128 KiB
   flash/16 KiB RAM; single-bank flash stalls also affect USB/interrupt/watchdog
   timing. RAM flash routines, full prevalidation, readback and power-loss
   recovery need separate engineering. Do not equate SD_WRITE with safe binary
   firmware staging, and never use ordinary text M28 for an arbitrary .bin.
4. **SPI_Net / stock ESP upload.** The actual ESP evidence is UART forwarding,
   not an established SPI updater on the installed motion firmware.
   [Stock updater dossier](../../../docs/update_protocol.md), web `/upload`
   callback **0x40202efc**, sends `{U:0}` then file-transfer chunks; `/update`
   updates the **ESP**, not motion. [UART boundaries](../../../docs/uart_protocol.md)
   explicitly say U transfer need not be firmware updating. Current M115's two
   upload capabilities are zero. A historical/factory route cannot be treated
   as a bootloader command or safe installation path without exact receiver
   source, matching binary and physical validation.

**Watchdog is a deployment gate for every route.** Once IWDG runs, software
cannot simply turn it off. Determine stock loader/option-byte behavior, timeout,
window and reset sources. The current application deliberately accommodates an
inherited IWDG; a new loader that never starts it could silently remove protection
when application watchdog initialization is disabled. Conversely, entering ROM
or pausing to erase without refresh can create resets. Preserve independent
thermal/main-loop watchdog ownership; never hide faults with USB/UI ISR feeding.

## Parent/operator gates — future authorization only

1. Make the physical printer safe and identify the exact MCU/board/oscillator.
   Establish **ST-Link/SWD** recovery using PA13 SWDIO, PA14 SWCLK, GND,
   correct 3.3 V reference and preferably NRST. Check wiring/voltage/back-power
   hazards and isolation; no device probing was done by this track.
2. Read main flash **0x08000000, length 0x20000** twice; compare hashes/bytes.
   Keep an untouched full 128 KiB backup plus separately hashed first 8 KiB,
   option-byte/RDP/WRP/boot configuration, silicon/ROM IDs and relevant settings.
   **If RDP prevents reads, stop: do not unprotect/unlock**, which can mass erase.
3. Prove connect-under-reset/recovery and a restore procedure on a spare or
   controlled recovery qualification before replacing anything on the printer.
   A backup alone is not proven recovery. Retain a compatible SD/card and known
   app-only image; do not sacrifice the only known-good bootstrap to test entry.
4. Separately authorize ROM-entry tests or resident-loader development; validate
   exact-CB build/layout, safe-output polarity/fan behavior, vectors/clock/IWDG,
   app-only host bounds, unplug/timeout/bad-image/power-loss behavior, and SD
   recovery. Standard DFU provides neither firmware authenticity nor A/B rollback.
5. **Only after those gates**, obtain new explicit authorization for a specific
   hashed bootloader and address range. This document supplies **no bootloader
   write command** and does not authorize current parent bootstrap replacement.

Current authorized target path remains **application-only SD deployment**;
successful USB enumeration, backup/recovery, bootloader modification and any
physical qualification are **not claimed**.
