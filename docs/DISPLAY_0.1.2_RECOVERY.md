# Display 0.1.2 — offline recovery preparation

The operator stopped live OTA/UART retries and chose off-board Winbond recovery. **Prompt before every CH341 access**, including identification/probe and read-only operations. No programmer access is authorized by building or inspecting local files. Ask separately before writing; do not infer write permission from approval to read.

## Changes in the full UI

- Existing Gray-code encoder ISR, 10 MHz display SPI and nested, incremental menus retained.
- UART-ready and OTA-listening modes no longer expire merely while waiting. Long press exits locally. Live safety gates still refuse known heating, motion, print/fault or missing required telemetry.
- UART active-transfer inactivity (30 s) and total-transfer (15 min) deadlines begin at authenticated BEGIN, not maintenance entry. OTA deadlines begin at transfer start. Incomplete/stalled images are aborted, never committed.
- A UART HELLO can select UART from **locally armed**, inactive OTA maintenance. It cannot enter maintenance remotely from normal operation, switch an active update, bypass HMAC, or trigger reboot.
- Maintenance rendering paints at most one dirty row per call. Unchanged rows do not redraw; progress display updates are throttled. Normal UART pumping is protected against reentrant decoder calls.
- Vendored ArduinoOTA has bounded disconnect/no-progress/zero-write/error handling, exact-completion checks and preserved SDK error codes. Wi-Fi sleep is disabled during OTA. No unsigned OTA fallback.
- Progress distinguishes OTA from UART, and errors remain visible after an aborted update. Reboot still requires an explicit encoder click after verified commit.
- Chassis label corrected to PB3 controller fan, with no UI control exposed. This is **not a motion firmware PB3-output-policy change**.

These are compiled/offline-tested fixes, not proof of end-to-end hardware qualification. The previous BEGIN acknowledgment failure has no established root cause; do not describe it as fixed solely by timeout changes.

## Offline image preparation

`tools/compose_winbond_image.py` accepts two identical fresh 4 MiB chip reads and their expected hash, plus the validated **raw combined** display application. It performs no device access.

It overlays eboot/application at offset 0 and preserves every byte after the new raw application, including LCD resources and SDK/RF/config sectors from 0x100000 through 0x3fffff. It refuses mismatched reads, wrong sizes/hashes, wrong image/layout and existing output files. Outputs are private (mode 0600); firmware contains embedded update credentials.

Do not program the 362 KiB raw application as if it were a full-chip preservation image. Do not use a signed OTA package for the overlay. A final 4 MiB programmer image must be composed from the newly approved acquisition, followed by explicit write approval and whole-chip verification. Retain the original stock backup and the fresh pre-write reads unchanged.

No CH341 operation, firmware write, heater command or movement is part of this offline preparation.
