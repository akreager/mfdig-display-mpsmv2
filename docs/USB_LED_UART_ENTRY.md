# Computer-led ESP UART maintenance

The user explicitly authorized a native USB command for computer-led display
updates. This supersedes the old physical-wheel-only entry restriction for **UART
updates over the proven printer USB**, not LAN web controls or recovery AP entry.

New motion command: **`M995 U1`**. It requires the existing exact native USB source,
one command/no injections, fresh cold/idle/heat-off/job/fault guards, no active relay.
It grants exclusive relay ownership with the unchanged15-minute absolute lease,
then sends CRC-protected UART `UPDATE_ENTER` sequence65534, payload`1,USB_UART`.
Native ACK`RELAY_ON_USB_ENTRY` proves only the motion-side grant/request was sent.

The new ESP checks the exact UART-entry payload, fresh maintenance-safe motion
state, no pending action/exclusive update and0..35C temperatures. It stops normal
network activity (RAM records retained), begins UART maintenance and returns
**`UPDATE_ENTER_ACK` payload`1,MPSMV2,1,UART`**. Format/busy/unsafe/setup failures
are real errors. No AP activation, actuator request, flash write or reboot is
performed by entry. Image authentication/layout/SHA/readback remain unchanged.

`motion_relay_update.py --computer-led` requires actual motion capability bit128
(modes223 with ARQ), cold/guard/carrier diagnostics and an explicit operator.
It sends U1 and verifies the actual matching ESP acknowledgment before BEGIN or
image bytes. An old display that ignores the new request fails closed; the script
does not silently claim success or enable network entry. Existing physically
armed UART remains supported through`--local-uart-enabled`.

Both firmwares must support this route. The first Net40 display upgrade used
the previously-installed ARQ motion and the user’s local UART entry;
the new motion application was deployed afterward. Qualification used
`--computer-led --handshake-only`: actual entry + authenticated BEGIN/ABORT, no DATA
chunks/flash writes/reboot. Normal LAN auth and physical Wi-Fi-only AP policy are
unchanged. Thermal/mechanical tests remain blocked.

## Physical qualification — PASSED 2026-10-12

Installed motion SHA256:
`94aa2390291e88fd452aef1e67c88d9459b4cd8b09d6795c528db5cbe301e6f1`
(119104 bytes/RAM11620), paired with installed Net40 display df5f2628b94b.
App-only SWD preserved boot/options/UID and all bytes outside its intended erase
range; four vector halfwords committed only after body proof, then one RUN.
An outer host timeout was resolved by waiting for the original writer to finish,
not replaying the body. Proof:
`artifacts/motion_usb_uart_entry_swd_20261012/continuation-report.json`.

Native boot/settings proof:
`artifacts/usb_uart_entry_postdeploy_native_20261012.json`:
M115 Oct12 01:28:34, M503 unchanged, expected capabilities223 (USB entry+ARQ,
paused HAL ownership experiment absent), guard0 and cold/heater-off.

Actual **computer-led** entry from ordinary display operation passed:
`artifacts/usb_uart_entry_hardware_handshake_20261012.json`.
- Motion grant AND actual matching ESP `UPDATE_ENTER_ACK` validated.
- ESP HELLO identity and authenticated BEGIN/ABORT acknowledged.
-17 logical ARQ packets; **zero image bytes/DATA**, no commit or ESP flash write.
- Actual native RELAY_OFF ACK and completion proved ownership release.
- No wheel maintenance entry, fault-service override, AP activation, ESP reboot,
  heating or motion request.

Follow-up native idle/cold/guard0 and job/planner queries passed:
`artifacts/usb_uart_entry_postqualification_native_20261012.json`.
No hardware operation remains active. Entry plus authenticated handshake is
qualified; a full image transfer through this entry was not performed here.
All final host checks passed:
`artifacts/implementation-phases/20261012T054845Z-usb-uart-entry-release-and-held-stage-proof/report.json`.

## Host use and completion proof

From `work/mpsm_v2_firmware`, with the printer idle and cold, run the existing
updater with `--computer-led --cold-preflight --guard-diagnostics
--carrier-diagnostics --fragment-carrier --carrier-arq`. Specify the exact printer
by-id port, authorized operator, `--idle-heaters-zero`, intended image and current
private credentials. `--handshake-only` qualifies entry and authenticated
BEGIN/ABORT without transmitting DATA or writing ESP flash. Do not manually
enter UART on the wheel before this qualification: it must prove entry from
ordinary display operation.

The actual entry reply is sequence65534, verb`UPDATE_ENTER_ACK`, payload
`1,MPSMV2,1,UART`, with a valid UI1 CRC. A motion grant, ordinary native `ok`, old
capability mask or guessed ESP state is insufficient. No U1 replay on failure.
Host tests cover split replies, missing/bad-CRC/wrong-sequence replies and actual
ESP refusal. Release now requires a CRC-valid native sequence0 ACK`RELAY_OFF`
and subsequent native `ok`; missing release proof fails rather than claiming
ownership cleared. Cleanup failure is recorded without masking an earlier error.
No passwords, signing keys or authentication packet bodies enter these reports.

Wi-Fi diagnosis is deferred at the user's request. Printer station MAC matches
`5c:cf:7f:fd:30:6a`; supplied AP logs show repeated authentication without a
recorded association/WPA completion. User also reports a deep partial scratch in
the antenna geometry, a possible RF impairment, not a proven root cause. No AP
configuration or station-driver changes are part of this work.
