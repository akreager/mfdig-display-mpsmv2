# Short, acknowledged display-update carriers

## Superseding policy — fault-tolerant ordered packets (2026-10-12)

The user now explicitly requires request/resend of missing packets. Installed
motion6ba402 supports CRC-protected `P`/read-only`Z`, packet IDs, expected-ID NACKs,
exact duplicate receipts and tagged RAM-cursor recovery. **Do not apply the old
no-retry F-carrier policy below to this new duplicate-safe protocol.**
`FAULT_TOLERANT_PACKET_CARRIER.md` is authoritative. Actual Q2 bit64 proves support;
the uploader chooses ARQ when advertised. Ordinary printer controls, unsafe/faulted
ownership, image admission and reboot are not automatically replayed/restarted.

Real hardware passed2048 normal frames and2048 frames with all5 injected faults
recovered (4 packet retransmissions +1 ACK recovered without retransmission).
Full-image-sized/wrap qualification passed12000 frames/85047 logical packets,
including a genuine44-byte MCU loss recovered automatically. The user then
approved the guarded frozen display transfer; it is active, not yet committed
or boot-verified. Use newest `ACTIVE_IMPLEMENTATION_HANDOFF.md` status.

The installed read-only carrier diagnostic identified a concrete long-line
failure: intended hex length **186**, received **163**, rejected for odd length.
Guard remained zero; signed abort was acknowledged after 1680 image bytes.
`artifacts/display_mode_clear_carrier_diagnostic_transfer_20261011.json` retains
the evidence. This proves character loss before the decoder, not its precise
cause. The pinned STM32 core's native CDC receive queue is 192 bytes; increasing
pacing alone previously failed. No thermal protection was involved in this reject.

## Flow-controlled protocol

Guided motion builds now additionally accept:

`M995 F<seq>,<offset>,<total>,<uppercase-hex-of-up-to-16-bytes>`

- Every native command is below 64 bytes. The host waits for both a versioned
  `CARRIER_ACK` and the native command's `ok` before sending another fragment.
- Receipt payload `1,end,total` means **RAM fragment accepted**, not image bytes
  committed or written. Image progress still requires the actual ESP
  `UPDATE_ACK` with its exact expected image offset.
- One bounded 178-byte assembly buffer, no queued second image/frame. Offsets,
  sequence, total and size are checked. Completed original frame must pass its
  unchanged UI1 CRC, sequence binding and update-only verb checks before any UART
  forwarding. Non-update frames, gaps and corrupt packets never forward.
- Existing native-source proof, local ESP maintenance entry, thermal/owner/job/
  queue guards, absolute 15-minute lease, emergency access and signed legacy UART
  update validation remain. No fragment timeout/short-write retry or lease renewal.
- Legacy `M995 D` hex transport remains available. Non-guided builds explicitly
  refuse `F`; no successful unsupported-feature claim.
- `M995 Q2` schema2 reports `2,rejections,firstCharacters,failure,modes`. Modes bit1
  = legacy hex, bit2 = acknowledged fragments. Old schema1 remains parsed as
  hex-only by the host. No payload/image/credential bytes are logged.
- Host `--fragment-carrier` requires `--carrier-diagnostics` and real capability
  proof before relay entry, plus cold preflight/guard diagnostics. Default long-line
  mode is not silently changed for old installed firmware.

This changes transport framing only. It does not add authentication requirements
to the user-approved Wi-Fi-only physical recovery AP or change printer controls.

## Qualification

Actual source relay tests cover no forwarding before completion, maximum frame
and command sizes, pending-frame mismatch, unsafe mid-assembly termination,
non-update/corrupt frame refusal, malformed/gapped fragments and old-build refusal.
18 host relay tests pass, including per-fragment receipt validation, no retry,
old-capability refusal and image progress remaining tied to ESP receipts.
Phase `20261011T231316Z-acknowledged-short-usb-carriers` passed9native/8bridge/3relay+
parser checks. Both MCU builds pass. Candidate guided image116072/RAM11512,
6808appflash headroom, hash
ba3c42ace68f9381ed3adf7393f098b9e369d9aa67306830b5be3c686286b7e3.

User explicitly authorized installing this support via SWD and continuing. The
SWD update preserves the identified current d07 image until approved app-page
erase, verifies the new body before vector commit, then boot/options/UID/exact app
and one RUN. `artifacts/motion_short_carrier_swd_install_20261011/report.json`
governs actual installation; do not claim it before successful verification.

Separate host MB1 programming/readback now uses32-byte payloads (48-byte framed
control packets) to avoid multi-packet EP0 transactions, while still aligning every
2KiB page for existing erase pacing. Five offline tests pass; this conservative
host change is not physically qualified and no bootloader code was modified.
