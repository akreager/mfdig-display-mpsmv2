# Remaining transport loss: packet → queue → parser evidence

The installed single-bank/null-arm fix (`d798...`) passed448 exact USB echo
bursts through383 bytes, but failed read-only fragment validation at sequence23,
offset64,48 native bytes. Newline resync recovered only visible`M99`; this alone
does not distinguish dropped bytes from embedded NUL/corruption. No image or UART
was involved. Do not infer reliability from the burst test alone.

## Guided-only Q3 snapshot

The next diagnostic candidate retains both existing corrections and adds **68
bytes fixed RAM**, no heap/packet log or raw credential storage. It observes:

- Actual CDC receive callback: initialization count, packets/bytes, last packet
  size/queue-relative address/hash, queue positions before commit, bounded-pointer
  and reservation violations, rolling received-byte FNV-1a hash.
- Actual pinned queue dequeue: byte count and rolling FNV-1a hash of returned bytes.
- Actual Marlin serial parser input: byte count/hash and completed-line count.

No queue growth, reset, fault clearing, automatic retransmission or successful
receipt fabrication. Invalid buffers are not read even for diagnostics; violations
are counted without changing the original receive behavior. The receive snapshot
masks IRQs for one52-byte copy plus queue fields, then restores the original
PRIMASK exactly. Hashing adds bounded ISR work and may affect timing: this candidate
is diagnostic, not an asserted repair of the remaining loss.

Native `M995 Q3` returns three CRC-protected seq0 frames followed by native ok:

- `USB_RX`: `1,initializations,packets,received_bytes,dequeued_bytes,violations,received_hash,dequeued_hash`
- `USB_RX_LAST`: `1,last_size,last_offset,before_read,before_write,before_length,queue_read,queue_write,queue_length,pending,last_hash`
- `USB_PARSE`: `1,bytes,hash,lines,current_size,input_state`

Hashes are8-digit uppercase hex, remaining fields decimal. Pointer is an offset
inside the192-byte queue, or65535 for invalid; no raw MCU address or packet bytes
are exposed. Q2 mode bit8 advertises **actual** Q3 support (modes15). Installed
d798 has modes7 and cannot provide Q3. Ordinary non-guided builds remain unchanged.

## Controlled synthetic-only capture

`tools/stress_carrier_validation.py --usb-evidence` requires actual modes15 and
Q0 clear, captures Q3 before sending synthetic V fragments, and updates host-side
expected counts/hashes for every completely accepted native write. After success
it captures Q3 before any other query and compares all three boundaries against
host bytes. On failure it records response metadata, sends exactly one newline
to terminate the **synthetic V-only** native line, drains a bounded response and
captures Q3/Q0/Q2. No replay/reset/relay/ESP/image/actuator operations occur.

The end Q3 query itself is included in the expected window (8 bytes). The failure
newline adds1. Evidence supports distinguishing:

1. RX byte/hash mismatch vs host: loss/corruption before or at CDC callback.
2. RX matches, dequeued does not: queue ownership/consumption problem.
3. Dequeue matches, parser does not: consumer/parser handoff problem.
4. All match but receipt missing: investigate reply/dispatch path, not RX pacing.

A repeated initialization invalidates the window; detect it rather than subtracting
it away. FNV is diagnostic, not authentication or collision-resistant integrity.

## Source/build verification

All three shared-framework source files are hash-pinned and replaced only under
the workspace build directory. The endpoint ELF table is audited. Actual-source
tests retain the old NULL-arm and double-bank regressions and add byte/hash and
IRQ-mask-restoration tests for the observation hooks. Relay mocks include Q3 at
maximum counter widths, no UART forwarding/lease mutation, and ordinary/guided
capability separation. Host tests reject missing/unversioned/bad evidence and
detect both dropped bytes and same-count corruption.

Candidate initial audit:116840 bytes/RAM11580,6040 app headroom, SHA256
`87bfc99aa42c3817b190c033d9a353648e63c5d21da1101470577eb57d697e12`.
Full phase20261012T003713Z passed; frozen image
`artifacts/motion_usb_pipeline_trace_87bfc99aa42c.bin` is installed app-only,
report `artifacts/motion_usb_pipeline_trace_swd_install_20261012/` verifies final
app/boot/options/UID preservation and one RUN. Native postboot settings match.
Bounded synthetic Q3 capture failed after951 frames/6009 receipts. Actual RX,
dequeued and parser window counts all equal289970 versus host290009, with all
three actual hashes identical, no init change or reservation violations. Thus39
bytes are already absent at/before CDC callback. The prior visible-prefix ambiguity
is resolved for this failure, but host submission vs HAL/PMA still needs correlation.
User approved privileged printer-only USBmon metadata capture. The bounded helper
reads no target serial port and retains no packet data or other-device records;
its V child drops to normal UID/groups. Desktop Polkit authentication was used
because passwordless sudo was unavailable. Capture completed:1439 bulk OUT
completions were successful/full length; the failed48-byte command was acknowledged
by the host controller as48 bytes but absent from MCU counters. Correlated proof:
`artifacts/usb_host_mcu_rx_correlation_20261012.json`. No hardware capture remains
active. The local volatile-PMA correction passed both builds/audits and full host
phase, with an ARM-compiler stale-counter reproduction. Candidatecb557281... is
116896 bytes/RAM11580, no additional RAM vs tracing baseline; now deploying
app-only in `artifacts/motion_usb_pma_volatile_swd_install_20261012/` with full
app/boot/options/UID preservation and one RUN verified. Native settings match;
synthetic2048-frame physical qualification is now running, not yet passed. Do not
claim repaired transport yet. See newest handoff.
Additional partial-response decoder and fake-serial success/failure
capture tests pass. No
bootloader change is needed for this observation. Boot remains e74; any later
boot change is separately constrained to8KiB. Heating/movement remain blocked.
