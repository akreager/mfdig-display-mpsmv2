# Motion MCU USB backup — 2026-10-08

**Completed through the temporary read-only USB dumper. No SWD/J-Link/CH341 access, flash write, erase or option-byte change occurred during acquisition.** Operator confirmed the dumper installed and printer cold/idle.

## Captured files

Directory: `../../../inputs/flash_dumps/mpsm_motion_f070_20261008_capture1/`.

- `read1.bin` and `read2.bin`: **131072 bytes each**, identical byte-for-byte.
- `bootloader_8k.bin`: **8192 bytes**, exactly the first 8192 bytes of both reads.
- `option_bytes_16.bin`: raw option-byte snapshot, **16 bytes**.
- `capture_report.json`: before/after device/protection metadata and acquisition result.
- `SHA256SUMS`: checksum manifest for all captured files.

Full main-flash SHA-256:

`af9063514e22e7ee6fa18fb3e5c732cee5abd1e0fa500cd6d59a102d4e4da11c`

Bootloader SHA-256:

`67f5d0310fcd069a0af6d571f5ac34308135f722d45d080b7afa4fb0ba6cf442`

The captures contain the temporary dumper at 0x08002000, whose bytes match the validated installed image. They are **not an untouched backup of the displaced Marlin application**; the known-working Marlin restore package remains separately preserved at `../motion_dumper/artifacts/restore_motion_sd/`.

## Device / bootloader evidence

- Silicon IDCODE: `0x20016448`; flash-size register: **128 KiB**.
- Bootloader initial SP: **0x20001848**.
- Bootloader reset vector: **0x080009F9** (Thumb; executable entry 0x080009F8, inside the first 8 KiB).
- Acquisition completed 11:42:52–11:43:02 UTC; before/after UID/protection metadata remained stable.
- IWDG snapshot: PR `0x06`, RLR `0x0530`, SR `0x00`. Dumper reloaded the inherited watchdog from its main loop and did not reconfigure it.

## Protection finding — important for recovery

Raw RDP/complement bytes are **BB 44**, matching the STM32F0 HAL's **RDP Level 1** encoding. FLASH_OBR is `0xFFFFFF02`. FLASH_WRPR is `0xFFFFFFFF`, so no page write-protection bits are asserted in that register snapshot. Other option-byte slots report FF. This is read-only evidence, not authorization to change protection.

Application-executed reads successfully recovered the bootloader despite RDP1. An external debugger/ROM read path may be restricted. **Never approve automatic readout-unprotect/unlock:** regressing RDP1 to RDP0 can mass-erase the main flash, including the SD loader. Having a J-Link is therefore not by itself a nondestructive restore guarantee. Preserve these captures and confirm the exact restore/unlock consequences before any future debugger connection or bootloader-write decision.

The absence of page WRP supports investigating software range restrictions in the SD loader. Its exact erase/write limits, SD trigger/file-selection policy and self-protection behavior remain to be established from the extracted code. No writer or replacement loader has been implemented, installed or authorized by this backup.

Other ROM/SRAM/OTP regions are not included in the main-flash dump; the fixed metadata list is described in the dumper README. Keep UID and other specimen data private.
