# New motion bootloader — implications for the approved UI

Reviewed 2026-10-10 against source and the newest supplied physical evidence.
Older acquisition handoff files and SD recipe notes are historical, not the
current update contract. No live device was accessed during this review.

## Evidence and actual changes

Authoritative latest records:

- `motion_bootloader/README.md`
- `motion_bootloader/src/main.c`, `src/sd_fat.c`, `src/update.c`
- `motion_bootloader/debug/QUALIFICATION_E74.md`
- `docs/LIVE_DEPLOYMENT.md`, newest section only
- `motion_bootloader/debug/usb_paced_20261010T064030Z.json`
- `motion_bootloader/debug/post_usb_marlin_verified_20261010T064518Z.json`

The installed **e74fad4e0c7b** loader occupies the original **8KiB** region
(`0x08000000..0x08001FFF`, 8164 bytes used). Application start remains
**`0x08002000`**, maximum **122880 bytes**, physical pages **2048 bytes**.
No app relocation, default-calibration replacement, boot-sector update, option-
byte change or new Marlin M997 implementation is required to use the new loader.
The artifact manifest's offline/not-installed creation label is superseded by
the later installation/readback/qualification ledger, not silently rewritten.

Boot initialization fixes are real and relevant: IWDG starts before its PR/RLR
update wait; CMD0 no longer waits for a card's FF readiness before entering SPI
mode. SRAM preflight alone had missed the cold watchdog path. Keep these repairs
and the 8KiB budget; do not revert to archived failed candidates.

### SD now has one active trigger

- **Root `UPDATE.BIN`**, 8.3 short name, case-insensitive, is the sole image input.
  `FIRMWARE.BIN`, `FCUPDATE.FLG`, `USBBOOT.FLG` and other old flag recipes are ignored.
- FAT16/FAT32, 512-byte sectors, bounded complete root namespace scans. This is not
  a generic filesystem writer, arbitrary path selector, folder listing or LFN API.
- Complete validation pass, a fresh streaming pass, receive CRC/full flash
  readback, deferred SP/reset vector commit, then **`UPDATE.BIN` → `UPDATE.CUR`**.
- A previous `UPDATE.CUR` (even a conflicting directory) refuses the next SD
  update **before flash mutation**. Remove/archive it deliberately on the host
  before preparing another update. Do not silently overwrite it.
- Archive verification failure holds USB recovery after the application may have
  committed. There is no rollback/atomic-directory-write guarantee.

**Critical UI design correction:** a file named root `UPDATE.BIN` is *active on
next boot*, not inert staging. Remote uploads must initially use a non-trigger
staging namespace. Validation, archive-collision checks and explicit local
approval must precede activation into root `UPDATE.BIN`. A loss of power/reset
after activation can start the update without another UI action. Display this
distinction clearly; the browser demo's generic “staged” label is not that contract.

`tools/motion_update_contract.py` now codifies filename/activation/vector/length
bounds without device APIs. `motion_patch/package_candidate.py` emits only
**`UPDATE.BIN`**, under a new hash-named `sd_update_e74_<sha>/` directory. Old
three-image packages, captures and restore files are preserved as legacy evidence.
PlatformIO may keep its internal `firmware.bin` build basename; the delivered SD
image is `UPDATE.BIN`. Do not rename ESP display images to this motion trigger.
Temporary dumper/Supervisor generators also use this shared contract and new
e74-specific output directories; archived stock-loader/restore packages are not
overwritten. This task does not install or run either temporary service image.

### USB app update is not the existing display relay

- The loader offers **5000ms USB first refusal before SD**. Exact-UID HELLO owns
  indefinite maintenance and skips SD. No flag is needed.
- Marlin `M997` already calls `flashFirmware` → `hal.reboot()` → SYSRESETREQ.
  Existing physical M997 entry passed. Begin exact-UID host discovery before reset.
  Do not raw-jump to the reset vector or infer a USB target from VID/PID alone.
- Optional SRAM mailbox at `0x20003FF0/4` forces indefinite USB entry, but existing
  M997 does not set it. Do not introduce it without checking/reserving top-of-SRAM
  stack/linker ownership and safely preparing the machine. It is unnecessary for
  the already verified five-second flow and is **not implemented by this milestone**.
- MB1 uses vendor **EP0 control**, not a serial tty, CDC, ST ROM DFU or ArduinoOTA.
  The host selects the exact 24-hex chip UID; lab `1209:0001` is not a distribution
  identity. ESP8266 is not a USB host; a web upload cannot magically forward the
  USB bootloader protocol through the UI1 UART.
- USB BEGIN/DATA/END writes only the app; no boot write, RDP regression, mass erase
  or options operation. CRC/readback is integrity, **not cryptographic auth**.
- Existing `M995` opaque native-USB → ESP UPDATE relay remains the **display**
  signed updater transport. It does not flash the STM32 application. A reset into
  the loader changes USB interfaces and loses normal Marlin/UI1 telemetry. Suspend
  controls and require a fresh handshake after returning to the application.
- Keep qualified host pacing: 80ms page-start DATA, 10ms other DATA, 150ms END.
  Failed/uncertain transactions are not automatically restarted. RUN is explicit
  after verified full readback; its ACK is not post-boot printer qualification.

The latest saved report confirms a full **114760-byte** USB application update/
readback, boot/options preservation and return to Marlin 2.1.2.8. M503 retains
X100/Y100/Z400/E411, E feed limit25mm/s, hotend PID13.09/.73/58.39, bed
PID60.07/10.57/227.47. M105 targets/output zero and M27 no active SD print. EEPROM,
probe/leveling and custom firmware upload capabilities remain disabled. New
bootloader support does **not** add missing UI1 upload/delete/PID/flow primitives.

Remaining: physical power-cycle/power-loss behavior and general motion/heater/
fan/printing qualification. Do not upgrade those pending claims to “safe” from
cross-compilation or same-version USB success. No hardware flash was performed
by this source-implementation task.
