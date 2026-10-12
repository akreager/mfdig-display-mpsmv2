# Updater USB receive-path root fix

The latest fragmented display upload stopped after **53760 acknowledged bytes**,
with no commit and no acknowledged signed abort. This is retained in
`artifacts/display_mode_clear_acknowledged_carrier_transfer_20261011.json`.
No automatic image replay occurred. A subsequent newline resynchronization and
native `M995 B0` proved `RELAY_OFF`; Q0 remained zero and Q2 had no decoder rejects.
`after_fragment_timeout_native_cleanup_20261011.json` records cleanup. Running
motion remains ba3c; running display remains 1e494, not the pending2a149 image.

## Upstream mechanism found

Pinned STM32duino1.9 `USBD_CDC_Receive()` calls `USBD_CDC_ClearBuffer()` when its
192-byte receive queue cannot reserve another full USB packet. That helper arms
reception with a NULL buffer rather than leaving OUT unarmed. Retried data may
therefore be acknowledged and copied to address zero instead of being retained.

STM32duino fixed this upstream on **2026-08-25**, commit
`cd7b8c243dadc6c480294e8f11069e39d3daf724`, “stop arming OUT endpoint with a NULL
buffer”:
https://github.com/stm32duino/Arduino_Core_STM32/commit/cd7b8c243dadc6c480294e8f11069e39d3daf724

The fix simply leaves OUT unarmed/full (NAK), then `USBSerial::read()`'s existing
resume path re-arms it with valid space. This is a concrete source defect and a
strong match for byte loss, **not yet proof of the physical failures' sole cause**.
Do not claim it fixes Wi-Fi, ADC jitter, or the separate bootloader EP0 failures.

## Workspace-only backport

- `motion_patch/stm32_usb_rx_backport.py` requires exact original source SHA256
  cf4b4115b80ac79c74c9e019593d1065e130a5ec469e5b0f331843e050b670b4 and replaces
  only the NULL-arm branch, retaining complete original source/license.
- UI2 build middleware compiles a generated workspace-owned replacement of
  `usbd_cdc_if.c`. Shared `~/.platformio` package bytes are never edited.
- Build provenance records original/generated hashes and upstream commit.
  Motion audit requires the replacement, unchanged shared package and absence of
  linked `USBD_CDC_ClearBuffer`. No queue enlargement, extra heap, thermal changes,
  option writer or boot overlap is introduced.
- Actual-source tests reproduce the old NULL arm, verify patched full-queue
  NAK/drain/re-arm and preserve ordered bytes through10000 varied/odd/short wraps.
  They never actually dereference address zero or use a physical USB device.
- Candidate before adding read-only stress capability:116024bytes/RAM11512,
  6856appheadroom, hash762dc13142cbd8295497d6e2b4b21dce9212498e81b6aeffda14e4fdeece89b8.
  Both builds/audit passed. This earlier hash is **not the final candidate**.

## Qualification before another image attempt

Guided native `M995 Vseq,offset,total,hex` validates the same bounded16-byte
fragments and completed UI1 CRC/update-only frame **without entering a relay,
forwarding any UART byte, arming ESP, or writing flash**. It is refused during a
locked update or any non-idle guard. Q2 mode bit4 advertises actual validation
support (modes7); old schema/capabilities cannot be assumed to support it.
`tools/stress_carrier_validation.py` performs bounded synthetic receive/transmit
round trips and records real receipts, with no fragment replay or image progress.
This must pass a workload beyond the earlier failure before another display upload.

Final source/build verification includes the actual backport test, existing nine
native sanitizer suites, actual bridge/relay/parser variants and all updater and
host transport tests. Physical deployment/qualification remain pending; running
apps are kept intact while these tests run.

## Post-build and deployment evidence (2026-10-12)

The final app with V validation is **116152 bytes / RAM 11512**, SHA256
`6707aa53d535ad2744caee891740f4f5728452b1d4d70e4df553be9edec5a661`.
App-only SWD installation completed with erased-vector body proof, full final
readback and one acknowledged RUN; e74 boot/options/UID are unchanged.
`artifacts/motion_usb_nak_swd_install_20261012/report.json` and postboot settings
capture retain the evidence. Physical transport qualification failed as detailed
below; this first candidate is not a qualified upload transport.

`tools/stress_native_usb_echo.py` adds a complementary native burst check:
one inert M118 alphanumeric echo at a time, packet/queue boundary lengths through
383 bytes, with exact echo and native ok required. No pacing workaround or target
reset is used. Five host-tool tests check partial responses, dropped characters,
short writes and unexpected lines. Expanded actual CDC source tests retain every
byte through 200000 mixed callback/drain scheduling boundaries and zero packets,
including repeated full queues. This is not MCU instruction-level concurrency proof.

## Second root-path finding: PMA double-buffer ownership

The installed NULL-arm-only fix passed nine exact native echo bursts through
192 bytes, then timed out at **193 bytes**. There was no image or UART activity.
Newline-only resynchronization recovered a native echo containing only the first
**70 of 187 expected payload bytes** (117 missing), then native ok. Fresh Q0 is
zero; Q2 modes7 has no decoder rejections. Reports:
`motion_usb_nak_exact_echo_stress_20261012.json` and
`motion_usb_nak_after_echo_timeout_20261012.json` under `artifacts/`.

The pinned core configures CDC OUT as **PCD_DBL_BUF**. Its actual non-control
HAL RX handler calls `PCD_FreeUserBuffer()` **before** the CDC queue callback.
Thus callback refusal to reserve RAM does not control that returned PMA bank.
An additional accepted packet uses the old transfer's advancing pointer and
accumulating count. The original host test mocked endpoint arming, not this HAL
bank ownership, so it could not exercise this failure path.

New actual-HAL-branch tests reproduce queue collapse with the patched callback
but double-buffer OUT: a third packet is accepted without a new RAM reservation,
an accumulated128-byte count is committed and unread queue data disappears.
Single-buffer OUT NAKs instead and preserves all193 bytes after consumer drain.
Hardware bank ownership is modeled; the actual callback/queue/HAL RX branch is
compiled from the pinned source. This is not proof of every physical failure's
sole cause. Separate simulated IRQ arrivals between consumer volatile snapshots
also passed (6151 arrivals across200000 iterations).

The second workspace candidate changes exactly one endpoint-table row to
`{CDC_OUT_EP, PMA_CDC_OUT_BASE, PCD_SNG_BUF}`. EP0/IN descriptors and PMA addresses
stay unchanged; the unused second OUT bank is retained, not repurposed. Original
endpoint source SHA256 is pinned to
`192d6126c4194cfa0c076cc20fe6d2656e97316f6632e6c8b41bf325f9522f58`.
Both builds pass, and the audit checks the **entire linked five-row endpoint
table**, not just generated-source provenance. Candidate SHA256:
`d7982971bb12246a3665f9b106f55cf4298ef49b83663225b2c8464ccf10b395`,
116152 bytes/RAM11512; app-only SWD installation is verified complete in
`artifacts/motion_usb_single_bank_swd_install_20261012/`, including final
boot/options/UID preservation and one RUN. Native postboot M115/settings respond;
exact-byte echo qualification passed448 bursts/84096 bytes, including193–383-byte
bursts. The guard stayed clear. However, read-only fragment qualification still
failed:22 completed frames,146 RAM receipts/native ok, then timeout on48-byte
command at sequence23/offset64/total93. Newline-only resynchronization exposed
`M99`, not the complete command;45 bytes were not visible. The prior transcript
cannot distinguish dropped bytes from embedded NUL/corrupt bytes without actual
RX/dequeue/parser counts and hashes. No relay,
UART, ESP entry, image, flash, reset or actuators were involved. Guard remains clear.
Reports `motion_usb_single_bank_exact_echo_stress_20261012.json`,
`motion_usb_single_bank_validation_stress_20261012.json` and
`motion_usb_single_bank_after_validation_timeout_20261012.json` are in `artifacts/`.

**Do not deploy the display or claim the updater is repaired.** The installed
single-bank correction addresses a demonstrable bank/backpressure defect, but
remaining short-packet loss needs actual HAL/queue/parser evidence. No hardware
operation remains active. Do not mask the failure with pacing/longer timeouts.
The current upstream core also supports
explicit single-buffer CDC OUT; this does not require a wholesale core upgrade.

No display transfer is allowed until the corrected candidate passes the exact
native burst test and the bounded read-only fragment workload. Bootloader remains
e74 and ADC/actuator restrictions remain unchanged.

## Bootloader authorization

User now explicitly permits updating the motion bootloader if necessary, because
SWD recovery is available, **but all boot code must fit the existing8KiB block**.
Application placement0x08002000 and option bytes remain protected. Keep e74 and
fresh full backups as the recovery baseline; qualify any loader replacement
separately before changing baseline hashes. No bootloader replacement was made
for the application USB-core backport.
